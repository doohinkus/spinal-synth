// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
//
// R8 The Bootleg Crate: the crate exchange in the browser, a mirror of tools/crate.py
// (spinal-synth/docs/RECORDS.md, "The crate exchange").
//   request  F0 + pack7(7D 53 43 <op> <args...>) + F7
//   answer   F0 + pack7(7D 53 43 <op> <status> <payload...>) + F7
// Pure protocol/client code here (no DOM), so headless tests can drive it against the simulator.

import { check, TrackError } from "./spn.js";

export const SC = [0x7D, 0x53, 0x43];
export const OP_INFO = 1, OP_LIST = 2, OP_READ = 3, OP_BEGIN = 4, OP_DATA = 5;
export const OP_COMMIT = 6, OP_ABORT = 7, OP_BURY = 8, OP_CLEAR = 9;
export const OP_NAME = {
  [OP_INFO]: "info", [OP_LIST]: "list", [OP_READ]: "read", [OP_BEGIN]: "begin",
  [OP_DATA]: "data", [OP_COMMIT]: "commit", [OP_ABORT]: "abort", [OP_BURY]: "bury", [OP_CLEAR]: "clear",
};
export const STATUS = ["ok", "bad frame", "bad slot", "bad length", "bad record", "crate full",
  "flash error", "out of order", "no transfer"];
export const STATES = ["empty", "live", "buried"];
export const CHUNK = 512;

export class CrateError extends Error {
  constructor(code, message) {
    super(message);
    this.name = "CrateError";
    this.code = code;
  }
}

export function pack7(data) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of data) {
    acc |= b << nb;
    nb += 8;
    while (nb >= 7) { out.push(acc & 0x7F); acc >>>= 7; nb -= 7; }
  }
  if (nb) out.push(acc & 0x7F);
  return out;
}

export function unpack7(s) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of s) {
    acc |= (b & 0x7F) << nb;
    nb += 7;
    while (nb >= 8) { out.push(acc & 0xFF); acc >>>= 8; nb -= 8; }
  }
  return out;
}

export function encode(op, payload = []) {
  const body = [...SC, op, ...payload];
  return Uint8Array.from([0xF0, ...pack7(body), 0xF7]);
}

export function decode(pkt) {
  if (!pkt || pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7)
    return null;
  const u = unpack7(pkt.slice(1, pkt.length - 1));
  if (u.length < 5 || u[0] !== SC[0] || u[1] !== SC[1] || u[2] !== SC[2])
    return null;
  return { op: u[3], status: u[4], payload: Uint8Array.from(u.slice(5)) };
}

const u16 = (a, o) => a[o] | (a[o + 1] << 8);
const u32 = (a, o) => (a[o] | (a[o + 1] << 8) | (a[o + 2] << 16) | (a[o + 3] << 24)) >>> 0;
const p16 = (v) => [v & 0xFF, (v >> 8) & 0xFF];
const statusText = (st) => (st < STATUS.length ? STATUS[st] : `status ${st}`);
const ascii = (b) => {
  let s = "";
  for (const v of b) s += String.fromCharCode(v);
  return s;
};

export class Client {
  constructor(link, { timeout = 1000, tries = 3 } = {}) {
    this.link = link;
    this.timeout = timeout;
    this.tries = tries;
  }

  async request(op, payload = []) {
    for (let t = 0; t < this.tries; t++) {
      if (!this.link.send(encode(op, payload)))
        throw new CrateError(4, "the connection is lost");
      const end = Date.now() + this.timeout;
      for (;;) {
        const left = end - Date.now();
        if (left <= 0) break;
        const pkt = await this.link.read(left);
        if (pkt == null) break;
        const r = decode(pkt);
        if (r && r.op === op)
          return { status: r.status, payload: r.payload };
      }
    }
    throw new CrateError(4, `no answer to ${OP_NAME[op] || op}: no crate service, or it stopped answering`);
  }

  async _ok(op, payload = []) {
    const r = await this.request(op, payload);
    if (r.status !== 0)
      throw new CrateError(1, `${OP_NAME[op] || op}: ${statusText(r.status)}`);
    return r.payload;
  }

  async info() {
    const b = await this._ok(OP_INFO);
    if (b.length < 8)
      throw new CrateError(4, "short info answer");
    return {
      version: b[0], slots: b[1], live: b[2], buried: b[3],
      max_record: u16(b, 4), chunk: u16(b, 6),
    };
  }

  async slot(slot) {
    const b = await this._ok(OP_LIST, [slot & 0xFF]);
    if (b.length < 21)
      throw new CrateError(4, "short list answer");
    let z = 5;
    while (z < 21 && b[z]) z++;
    return {
      slot,
      state: b[0] < STATES.length ? STATES[b[0]] : String(b[0]),
      len: u16(b, 1),
      cover_w: b[3],
      cover_h: b[4],
      name: ascii(b.slice(5, z)),
    };
  }

  async list() {
    const i = await this.info();
    const out = [];
    for (let s = 0; s < i.slots; s++) out.push(await this.slot(s));
    return out;
  }

  async get(slot) {
    const info = await this.info();
    const ent = await this.slot(slot);
    if (ent.state !== "live")
      throw new CrateError(1, `slot ${slot} is ${ent.state}`);
    const parts = [];
    let got = 0;
    while (got < ent.len) {
      const k = Math.min(info.chunk, ent.len - got);
      const b = await this._ok(OP_READ, [slot & 0xFF, ...p16(got), ...p16(k)]);
      if (b.length < 4)
        throw new CrateError(4, "short read answer");
      const off = u16(b, 0), n = u16(b, 2);
      if (off !== got || n === 0 || b.length < 4 + n)
        throw new CrateError(1, `read at ${got}: out of step`);
      parts.push(b.slice(4, 4 + n));
      got += n;
    }
    const data = new Uint8Array(got);
    let at = 0;
    for (const p of parts) { data.set(p, at); at += p.length; }
    try {
      check(data);
    } catch (e) {
      if (e instanceof TrackError)
        throw new CrateError(1, `the record read back is not valid: ${e.message}`);
      throw e;
    }
    return data;
  }

  async put(data, progress = null) {
    const bytes = data instanceof Uint8Array ? data : Uint8Array.from(data);
    let rec;
    try {
      rec = check(bytes);
    } catch (e) {
      if (e instanceof TrackError)
        throw new CrateError(1, `not a valid record: ${e.message}`);
      throw e;
    }
    const info = await this.info();
    if (bytes.length > info.max_record)
      throw new CrateError(1, `record is ${bytes.length} B, over the ${info.max_record}-byte limit`);
    const begin = await this.request(OP_BEGIN, p16(bytes.length));
    if (begin.status !== 0)
      throw new CrateError(1, `begin: ${statusText(begin.status)}`);
    const slot = begin.payload[0];
    let off = 0;
    try {
      while (off < bytes.length) {
        const part = bytes.slice(off, off + info.chunk);
        const r = await this.request(OP_DATA, [...p16(off), ...p16(part.length), ...part]);
        if (r.status !== 0)
          throw new CrateError(1, `data at ${off}: ${statusText(r.status)}`);
        off += part.length;
        if (progress) progress(off, bytes.length);
      }
      const r = await this.request(OP_COMMIT);
      if (r.status !== 0)
        throw new CrateError(1, `commit: ${statusText(r.status)}`);
    } catch (e) {
      try { await this.request(OP_ABORT); } catch (_) { /* the original error is the one to report */ }
      throw e;
    }
    const got = await this.slot(slot);
    if (got.state !== "live" || got.len !== bytes.length || got.name !== rec.name)
      throw new CrateError(1, `the record did not land as sent: ${JSON.stringify(got)}`);
    return slot;
  }

  async bury(slot) {
    await this._ok(OP_BURY, [slot & 0xFF]);
  }

  async clear() {
    await this._ok(OP_CLEAR);
  }
}

export const statusTextFor = statusText;
export const u16le = u16;
export const u32le = u32;
