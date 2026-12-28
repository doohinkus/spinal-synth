#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
"""R8 The Bootleg Crate: put records on an FM-1, list them, take them off, bury them.

    python3 tools/crate.py [--port NAME] info
    python3 tools/crate.py [--port NAME] list
    python3 tools/crate.py [--port NAME] put FILE [FILE ...]      (.spn, or a track text: built here)
    python3 tools/crate.py [--port NAME] get SLOT [OUT]          (default OUT build/records/slot-NN.spn)
    python3 tools/crate.py [--port NAME] bury SLOT
    python3 tools/crate.py [--port NAME] clear                   (erase the graveyard)

--serve-cmd "CMD" runs a host simulator (`spinal-synth_host --serve OUTDIR`) instead of an FM-1, the same
requests and the same answers (tests/crate_tool_test.py does exactly that).

The firmware's side is app_sysex in spinal-synth/app.c; the wire format and the op table are in
spinal-synth/docs/RECORDS.md ("The crate exchange") and mirrored here:

    request   F0 + pack7(7D 53 43 <op> <args...>) + F7
    answer    F0 + pack7(7D 53 43 <op> <status> <payload...>) + F7      (status 0 = ok)

Needs mido with python-rtmidi for an FM-1. Exit codes: 0 done, 1 failed, 2 bad arguments,
3 FM-1 not found, 4 no answer (no crate service, or the connection lost).
"""
import argparse
import os
import shlex
import struct
import sys
import time
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import fm1_install as INST          # noqa: E402  (pack7/unpack7, mido plumbing)
import fm1_companion as COMP       # noqa: E402  (ServeLink for --serve-cmd)
import track                       # noqa: E402  (the .spn oracle)

SC = bytes([0x7D, 0x53, 0x43])
OP_INFO, OP_LIST, OP_READ, OP_BEGIN, OP_DATA, OP_COMMIT, OP_ABORT, OP_BURY, OP_CLEAR = range(1, 10)
OP_NAME = {OP_INFO: "info", OP_LIST: "list", OP_READ: "read", OP_BEGIN: "begin", OP_DATA: "data",
            OP_COMMIT: "commit", OP_ABORT: "abort", OP_BURY: "bury", OP_CLEAR: "clear"}
STATUS = ["ok", "bad frame", "bad slot", "bad length", "bad record", "crate full", "flash error",
          "out of order", "no transfer"]
STATES = ["empty", "live", "buried"]
CHUNK = 512


class CrateError(Exception):
    def __init__(self, code, msg):
        super().__init__(msg)
        self.code = code


def encode(op, payload=b""):
    body = SC + bytes([op]) + bytes(payload)
    return b"\xF0" + INST.pack7(body) + b"\xF7"


def decode(pkt):
    """a frame -> (op, status, payload) or None"""
    if not pkt or pkt[0] != 0xF0 or pkt[-1] != 0xF7:
        return None
    u = INST.unpack7(pkt[1:-1])
    if len(u) < 5 or u[:3] != SC:
        return None
    return u[3], u[4], bytes(u[5:])


class MidoLink:
    """an FM-1 over USB-MIDI: send(pkt) -> bool, read(timeout) -> pkt or None, drain(), close()"""

    def __init__(self, port=None):
        import mido
        import fm1ports
        self.mido = mido
        self.inp, self.out, self.name = fm1ports.connect(port, mido=mido)

    def send(self, pkt):
        try:
            self.out.send(self.mido.Message("sysex", data=pkt[1:-1]))
            return True
        except Exception:
            return False

    def read(self, timeout):
        end = time.monotonic() + timeout
        while True:
            for m in self.inp.iter_pending():
                if m.type == "sysex":
                    return bytes([0xF0, *m.data, 0xF7])
            if time.monotonic() >= end:
                return None
            time.sleep(0.005)

    def drain(self):
        for _ in self.inp.iter_pending():
            pass

    def close(self):
        for p in (self.inp, self.out):
            try:
                p.close()
            except Exception:
                pass


class Client:
    """the crate's requests over a link (send(pkt), read(timeout), drain(), close())"""

    def __init__(self, link, timeout=1.0, tries=3):
        self.link, self.timeout, self.tries = link, timeout, tries

    def request(self, op, payload=b""):
        """-> (status, payload)"""
        for _ in range(self.tries):
            if not self.link.send(encode(op, payload)):
                raise CrateError(4, "the connection is lost")
            end = time.monotonic() + self.timeout
            while (left := end - time.monotonic()) > 0:
                pkt = self.link.read(left)
                if pkt is None:
                    break
                r = decode(pkt)
                if r and r[0] == op:
                    return r[1], r[2]
        raise CrateError(4, f"no answer to {OP_NAME.get(op, op)}: no crate service, or it stopped answering")

    def _ok(self, op, payload=b""):
        st, pay = self.request(op, payload)
        if st != 0:
            raise CrateError(1, f"{OP_NAME.get(op, op)}: {STATUS[st] if st < len(STATUS) else f'status {st}'}")
        return pay

    def info(self):
        b = self._ok(OP_INFO)
        if len(b) < 8:
            raise CrateError(4, "short info answer")
        ver, slots, live, buried, max_rec, chunk = struct.unpack_from("<BBBBHH", b)
        return {"version": ver, "slots": slots, "live": live, "buried": buried,
                "max_record": max_rec, "chunk": chunk}

    def slot(self, slot):
        b = self._ok(OP_LIST, struct.pack("<B", slot))
        if len(b) < 21:
            raise CrateError(4, "short list answer")
        state, length, cw, ch, name = struct.unpack_from("<BHBB16s", b)
        return {"slot": slot, "state": STATES[state] if state < len(STATES) else str(state),
                "len": length, "cover_w": cw, "cover_h": ch, "name": name.split(b"\0", 1)[0].decode("ascii", "replace")}

    def list(self):
        n = self.info()["slots"]
        return [self.slot(i) for i in range(n)]

    def get(self, slot):
        info = self.info()
        ent = self.slot(slot)
        if ent["state"] != "live":
            raise CrateError(1, f"slot {slot} is {ent['state']}")
        data = bytearray()
        while len(data) < ent["len"]:
            k = min(info["chunk"], ent["len"] - len(data))
            b = self._ok(OP_READ, struct.pack("<BHH", slot, len(data), k))
            if len(b) < 4:
                raise CrateError(4, "short read answer")
            off, n = struct.unpack_from("<HH", b)
            if off != len(data) or n == 0 or len(b) < 4 + n:
                raise CrateError(1, f"read at {len(data)}: out of step")
            data += b[4:4 + n]
        try:
            track.check(bytes(data))
        except track.TrackError as e:
            raise CrateError(1, f"the record read back is not valid: {e}")
        return bytes(data)

    def put(self, data, progress=None):
        """a complete .spn -> the slot it landed in"""
        try:
            rec = track.check(bytes(data))
        except track.TrackError as e:
            raise CrateError(1, f"not a valid record: {e}")
        info = self.info()
        if len(data) > info["max_record"]:
            raise CrateError(1, f"record is {len(data)} B, over the {info['max_record']}-byte limit")
        st, pay = self.request(OP_BEGIN, struct.pack("<H", len(data)))
        if st != 0:
            raise CrateError(1, f"begin: {STATUS[st] if st < len(STATUS) else st}")
        slot = pay[0]
        off = 0
        try:
            while off < len(data):
                part = data[off:off + info["chunk"]]
                st, pay = self.request(OP_DATA, struct.pack("<HH", off, len(part)) + part)
                if st != 0:
                    raise CrateError(1, f"data at {off}: {STATUS[st] if st < len(STATUS) else st}")
                off += len(part)
                if progress:
                    progress(off, len(data))
            st, pay = self.request(OP_COMMIT)
            if st != 0:
                raise CrateError(1, f"commit: {STATUS[st] if st < len(STATUS) else st}")
        except Exception:
            try:
                self.request(OP_ABORT)
            except Exception:
                pass
            raise
        got = self.slot(slot)
        if got["state"] != "live" or got["len"] != len(data) or got["name"] != rec["name"]:
            raise CrateError(1, f"the record did not land as sent: {got}")
        return slot

    def bury(self, slot):
        self._ok(OP_BURY, struct.pack("<B", slot))

    def clear(self):
        self._ok(OP_CLEAR)


def find_link(port=None, serve_cmd=None):
    if serve_cmd:
        return COMP.ServeLink(serve_cmd)
    try:
        return MidoLink(port)
    except Exception as e:
        raise CrateError(3, f"no FM-1 found ({e})")


def record_bytes(path):
    """a .spn file, or a track text (NAME/STEPS ...) built here with tools/track.py"""
    raw = pathlib.Path(path).read_bytes()
    if raw[:4] == b"SPN8":
        return raw
    text = raw.decode("ascii")
    rec = track.build_record(text, base_dir=os.path.dirname(os.path.abspath(path)))
    return track.pack(rec)


def show_list(c, out):
    ents = c.list()
    for e in ents:
        if e["state"] == "empty":
            continue
        cover = f"{e['cover_w']}x{e['cover_h']}" if e["cover_w"] else "none"
        print(f"slot {e['slot']:2}  {e['state']:6}  {e['len']:5} B  cover {cover:7}  {e['name']}", file=out)
    live = sum(e["state"] == "live" for e in ents)
    buried = sum(e["state"] == "buried" for e in ents)
    print(f"crate: {live} live, {buried} buried, {len(ents)} slots", file=out)
    return 0


def main(argv=None, out=sys.stdout, err=sys.stderr):
    ap = argparse.ArgumentParser(prog="crate.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", default=None, help="part of the FM-1's MIDI port name")
    ap.add_argument("--serve-cmd", default=None, help="run a host simulator instead of an FM-1")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("info")
    sub.add_parser("list")
    p = sub.add_parser("put")
    p.add_argument("files", nargs="+")
    p = sub.add_parser("get")
    p.add_argument("slot", type=int)
    p.add_argument("out", nargs="?")
    p = sub.add_parser("bury")
    p.add_argument("slot", type=int)
    sub.add_parser("clear")
    args = ap.parse_args(argv)
    link = None
    try:
        link = find_link(args.port, args.serve_cmd)
        c = Client(link)
        if args.cmd == "info":
            i = c.info()
            print(f"crate protocol {i['version']}: {i['slots']} slots, {i['live']} live, {i['buried']} buried, "
                  f"records up to {i['max_record']} B, {i['chunk']} B chunks", file=out)
        elif args.cmd == "list":
            show_list(c, out)
        elif args.cmd == "put":
            for path in args.files:
                data = record_bytes(path)
                slot = c.put(data)
                rec = track.unpack(data)
                print(f"put {path}: '{rec['name']}' {len(data)} B -> slot {slot}", file=out)
        elif args.cmd == "get":
            data = c.get(args.slot)
            rec = track.unpack(data)
            dest = args.out or os.path.join("build", "records", f"slot-{args.slot:02d}.spn")
            os.makedirs(os.path.dirname(os.path.abspath(dest)), exist_ok=True)
            pathlib.Path(dest).write_bytes(data)
            print(f"got slot {args.slot}: '{rec['name']}' {len(data)} B -> {dest}", file=out)
        elif args.cmd == "bury":
            c.bury(args.slot)
            print(f"buried slot {args.slot}", file=out)
        elif args.cmd == "clear":
            c.clear()
            print("graveyard cleared", file=out)
        return 0
    except CrateError as e:
        print(f"crate.py: {e}", file=err)
        return e.code
    finally:
        if link is not None:
            link.close()


if __name__ == "__main__":
    sys.exit(main())
