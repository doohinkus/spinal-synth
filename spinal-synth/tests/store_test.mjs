// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
//
// R8 slice 4: the store/maker pages' logic, headless and against the Python oracles.
//   - web/store/spn.js against tools/track.py (the .spn record format, text grammar, cover packing)
//   - web/store/crate.js against tools/crate.py (the SysEx wire format and Client)
//   - the JS crate Client against the real host simulator's crate service (`spinal-synth_host --serve`)
//
//   node spinal-synth/tests/store_test.mjs
// Needs the host simulator built first:
//   tools/build.py spinal-synth --host

import { spawn, spawnSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import * as spn from "../../web/store/spn.js";
import * as crate from "../../web/store/crate.js";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const HOST = path.join(ROOT, "spinal-synth", "build", "host", "spinal-synth_host");
const SAMPLE = path.join(ROOT, "spinal-synth", "tracks", "01-the-riff.txt");
const TWO_BARS = path.join(ROOT, "spinal-synth", "tests", "records", "two-bars.txt");

let checks = 0, fails = 0;
const check = (ok, what, got) => {
  checks++;
  if (!ok) {
    fails++;
    console.log(`  FAIL ${what}${got === undefined ? "" : `: ${JSON.stringify(got)}`}`);
  }
};
const raises = (fn, what, needle = "") => {
  try {
    fn();
  } catch (e) {
    check(needle === "" || String(e.message).includes(needle), `${what} (message: ${e.message})`);
    return e;
  }
  check(false, `${what} (no error raised)`);
  return null;
};
const hex = (b) => Buffer.from(b).toString("hex");
const py = (code, args = []) => {
  const r = spawnSync("python3", ["-c", code, ...args], { cwd: ROOT, encoding: "utf8" });
  if (r.status !== 0) throw new Error(`python failed: ${r.stderr}`);
  return r.stdout;
};
const temp = fs.mkdtempSync(path.join(os.tmpdir(), "spinal-store-"));
const cleanup = () => fs.rmSync(temp, { recursive: true, force: true });

function oracleBuild(textPath, outPath, coverPath = null) {
  const args = ["tools/track.py", "build", textPath, "-o", outPath];
  if (coverPath) args.push("--cover", coverPath);
  const r = spawnSync("python3", args, { cwd: ROOT, encoding: "utf8" });
  if (r.status !== 0) throw new Error(`track.py failed: ${r.stderr}`);
  return fs.readFileSync(outPath);
}

function checkerBits(w, h) {
  const bits = new Uint8Array(Math.ceil((w * h) / 8));
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++)
      if (((x >> 3) + (y >> 3)) & 1) {
        const i = y * w + x;
        bits[i >> 3] |= 0x80 >> (i & 7);
      }
  return bits;
}

try {
  // ------------------------------------------------------------------ 1. the step grammar
  {
    const good = [
      [".", 0, 0], ["1", 1, 0], ["7", 7, 0], ["5m", 5, spn.R_MUTE], ["3^", 3, spn.R_TIE],
      ["6>", 6, spn.R_ACC], ["1+", 1, spn.R_FIFTH], ["2r2", 2, 1 << 3], ["2r4", 2, 3 << 3],
      ["C4", 0x80 | 60, 0], ["C#4", 0x80 | 61, 0], ["Bb2", 0x80 | 46, 0], ["G9", 0x80 | 127, 0],
      ["A0", 0x80 | 21, 0], ["F#3r3m^>", 0x80 | 54, spn.R_MUTE | spn.R_TIE | spn.R_ACC | (2 << 3)],
      ["F#3r3m^>+", 0x80 | 54, spn.R_MUTE | spn.R_TIE | spn.R_ACC | spn.R_FIFTH | (2 << 3)],
    ];
    for (const [tok, pit, art] of good) {
      const got = spn.parseStepToken(tok);
      check(got[0] === pit && got[1] === art, `token ${tok}: pitch ${pit}, art ${art.toString(16)}`, got);
      check(spn.stepToken(got[0], got[1]) === spn.stepToken(...got), `token ${tok} formats canonically`);
    }
    for (const bad of ["..", ".m", ".>", "0", "8", "r5", "1r1", "1r5", "1r3r4", "mm", "1^^", "1++", ".+",
      "+1", "1+2", "H4", "C", "C#", "4C", "1x", "-3", "G#9", "c4", "1 "])
      raises(() => spn.parseStepToken(bad), `token ${JSON.stringify(bad)} is refused`);
    const any = spn.parseStepToken("5^m+>r2");
    check(spn.stepToken(any[0], any[1]) === "5r2m^>+", "flags come back canonical (5r2m^>+)");
    const busy = ["1", "1m", "1m", "1m", "1", "1", "1", "3^", "5r2", "5r2", "5r3", "5r3m", "5r4", "5", "C4+", "F#3r2"];
    const tokens = Array.from({ length: 64 }, (_, i) => busy[i % busy.length]);
    const parsed = spn.parseSteps(tokens);
    check(parsed.length === 64, "64 tokens parse");
    check(spn.formatSteps(parsed) === tokens.join(" "), "a busy 64-step grid formats back");
    const err = raises(() => spn.parseSteps(Array.from({ length: 64 }, () => "1x")), "a bad token names its step");
    check(err && err.message.includes("STEPS token"), "parseSteps error carries the step index", err && err.message);
    raises(() => spn.parseSteps(["1", "2", "3"]), "a short grid is refused", "3 tokens");
  }

  // ------------------------------------------------------- 2. text -> pack vs track.py oracle
  {
    const text = fs.readFileSync(SAMPLE, "utf8");
    const jsRec = spn.buildRecord(text);
    const jsBytes = spn.pack(jsRec);
    const oracle = oracleBuild(SAMPLE, path.join(temp, "sample-oracle.spn"));
    check(jsBytes.length === 228, "sample record is 228 B", jsBytes.length);
    check(hex(jsBytes) === hex(oracle), "sample .spn matches tools/track.py byte for byte");

    const two = fs.readFileSync(TWO_BARS, "utf8");
    const twoBytes = spn.pack(spn.buildRecord(two));
    const twoOracle = oracleBuild(TWO_BARS, path.join(temp, "two-oracle.spn"));
    check(hex(twoBytes) === hex(twoOracle), "two-bars .spn matches tools/track.py byte for byte");

    const cov = checkerBits(96, 96);
    const covBytes = spn.pack(spn.buildRecord(text, { cover: { width: 96, height: 96, bits: cov } }));
    const png = path.join(temp, "checker96.png");
    py(`import sys
from PIL import Image
w = h = 96
im = Image.new("L", (w, h), 0)
px = im.load()
for y in range(h):
    for x in range(w):
        if ((x // 8) + (y // 8)) & 1:
            px[x, y] = 255
im.save(sys.argv[1])`, [png]);
    const covOracle = oracleBuild(SAMPLE, path.join(temp, "cover-oracle.spn"), png);
    check(covBytes.length === 1380, "96x96 cover record is 1380 B", covBytes.length);
    check(hex(covBytes) === hex(covOracle), "96x96 cover .spn matches tools/track.py byte for byte");

    const rec = spn.unpack(oracle);
    check(rec.name === "THE RIFF" && rec.cover_w === 0 && rec.bpm === 155, "unpack reads the sample", rec.name);
    const canon = spawnSync("python3", ["tools/track.py", "unpack", path.join(temp, "sample-oracle.spn")],
      { cwd: ROOT, encoding: "utf8" });
    check(canon.status === 0 && spn.formatText(rec) === canon.stdout, "formatText matches tools/track.py unpack");
    const recC = spn.unpack(covOracle);
    check(recC.cover_w === 96 && recC.cover_h === 96 && hex(recC.cover) === hex(cov), "unpack keeps the cover bits");

    const badCrc = Uint8Array.from(oracle);
    badCrc[badCrc.length - 1] ^= 1;
    raises(() => spn.unpack(badCrc), "a bad CRC-32 is refused", "CRC-32 mismatch");
    const badMagic = Uint8Array.from(oracle);
    badMagic[0] = 0x58;
    raises(() => spn.unpack(badMagic), "a bad magic is refused", "bad magic");
    const short = oracle.subarray(0, 227);
    raises(() => spn.unpack(short), "a short file is refused", "shorter than");

    const rest64 = Array.from({ length: 64 }, () => ".").join(" ");
    raises(() => spn.parseText("STEPS " + rest64), "missing NAME", "missing NAME");
    raises(() => spn.parseText("NAME X"), "missing STEPS", "missing STEPS");
    raises(() => spn.parseText("NAME X\nTEMPO 999\nSTEPS " + rest64),
      "TEMPO out of range", "out of range 40..245");
    raises(() => spn.parseText("NAME X\nPAGE1 CRUNCH 1 REZO 2 SHRED 3\nSTEPS " + rest64),
      "a PAGE needs all four macros", "all four macros");

    const rgba = new Uint8ClampedArray([
      255, 255, 255, 255, 0, 0, 0, 255, 255, 255, 255, 0, 128, 128, 128, 255,
    ]);
    const bits = spn.coverBitsFromRGBA(rgba, 4, 1);
    check(bits[0] === 0b10010000, "coverBitsFromRGBA: bright is ink, transparent/black is not", bits[0].toString(2));
  }

  // ------------------------------------------------------------- 3. beating out the steps
  {
    const kicks = {
      GALLOP: [0, 3, 8, 11, 16, 19, 24, 27, 32, 35, 40, 43, 48],
      "D-BEAT": [0, 10, 16, 26, 32, 42, 48, 58],
      PUNK: [0, 8, 16, 24, 32, 40, 48, 56],
      BOOM: [0, 8, 16, 24, 32, 40, 48, 56, 62],
      HALF: [0, 6, 10, 16, 22, 26, 32, 38, 42, 48, 54, 58, 61],
    };
    for (const [name, pos] of Object.entries(kicks)) {
      const toks = spn.beatSteps(name);
      const got = toks.map((t, i) => t === "1" ? i : -1).filter((i) => i >= 0);
      check(toks.length === 64 && got.join() === pos.join(), `${name} beat is DRUM_L's kick lane`, got);
    }
    const seeded = spn.seedBeat(fs.readFileSync(SAMPLE, "utf8"), "D-BEAT");
    const seededRec = spn.buildRecord(seeded);
    check(seededRec.pat === 3 && seededRec.steps.filter(([p]) => p).length === 8,
      "seedBeat sets DRUMS and STEPS (D-BEAT: 8 hits)", seededRec.steps.filter(([p]) => p).length);
    check(seeded.includes("NAME    THE RIFF") && seeded.includes("TEMPO   155"), "seedBeat keeps the rest of the text");
    raises(() => spn.beatSteps("SKA"), "an unknown beat is refused", "unknown beat");
  }

  // ------------------------------------------- 4. crate.js wire format vs tools/crate.py
  {
    const reqCases = [[1, []], [2, [3]], [3, [1, 2, 3, 4, 5]], [4, [228, 0]],
      [5, [0, 0, 4, 0, 1, 2, 3]], [6, []], [7, []], [8, [31]], [9, []]];
    const ansCases = [[1, 0, [1, 32, 2, 1, 4, 29, 0, 2]], [3, 0, [0, 0, 4, 0, 1, 2, 3, 4]],
      [8, 2, []], [5, 5, []]];
    const pyOut = py(`import sys, json
sys.path.insert(0, "tools")
import crate
reqs = [(1, b""), (2, bytes([3])), (3, bytes([1, 2, 3, 4, 5])), (4, bytes([228, 0])),
        (5, bytes([0, 0, 4, 0, 1, 2, 3])), (6, b""), (7, b""), (8, bytes([31])), (9, b"")]
ans = [(1, 0, bytes([1, 32, 2, 1, 4, 29, 0, 2])), (3, 0, bytes([0, 0, 4, 0, 1, 2, 3, 4])),
       (8, 2, b""), (5, 5, b"")]
print(json.dumps({
    "req": [[op, crate.encode(op, pay).hex()] for op, pay in reqs],
    "ans": [[op, st, crate.encode(op, bytes([st]) + pay).hex(),
                    crate.decode(crate.encode(op, bytes([st]) + pay))[0],
                    crate.decode(crate.encode(op, bytes([st]) + pay))[1],
                    crate.decode(crate.encode(op, bytes([st]) + pay))[2].hex()]
            for op, st, pay in ans],
}))`);
    const oracle = JSON.parse(pyOut);
    for (const [op, payload] of reqCases) {
      const js = crate.encode(op, payload);
      const o = oracle.req.find((x) => x[0] === op);
      check(hex(js) === o[1], `encode op ${op} matches tools/crate.py`, hex(js));
    }
    for (const [op, st, payload] of ansCases) {
      const frame = crate.encode(op, [st, ...payload]);
      const o = oracle.ans.find((x) => x[0] === op);
      check(hex(frame) === o[2], `answer frame op ${op} matches tools/crate.py`, hex(frame));
      const dec = crate.decode(frame);
      check(dec && dec.op === o[3] && dec.status === o[4] && hex(dec.payload) === o[5],
        `decode op ${op} matches tools/crate.py`, dec);
    }
    check(crate.decode([0xF0, 0x7D, 0x53, 0x43, 0x01, 0xF7]) === null, "decode rejects a body with no status byte");
  }

  // ------------------------------------- 5. the JS Client against spinal-synth_host --serve
  {
    check(fs.existsSync(HOST), `the host simulator is built at ${HOST}`);
    if (fs.existsSync(HOST)) {
      class ServeLink {
        constructor(dir) {
          this.p = spawn(HOST, ["--serve", dir], { stdio: ["pipe", "pipe", "pipe"] });
          this.q = [];
          this.buf = "";
          this.waiters = [];
          this.p.stdout.setEncoding("utf8");
          this.p.stdout.on("data", (chunk) => {
            this.buf += chunk;
            let i;
            while ((i = this.buf.indexOf("\n")) >= 0) {
              const line = this.buf.slice(0, i);
              this.buf = this.buf.slice(i + 1);
              if (line.startsWith("sx "))
                this.q.push(Uint8Array.from(Buffer.from(line.slice(3), "hex")));
              else if (this.waiters.length)
                this.waiters.shift()(line);
            }
          });
        }
        cmd(line) {
          return new Promise((resolve) => {
            const lines = [];
            const w = (s) => {
              lines.push(s);
              if (/^(ok|\s+ok|FAIL|fail)/.test(s)) resolve(lines);
              else this.waiters.push(w);
            };
            this.waiters.push(w);
            this.p.stdin.write(line + "\n");
          });
        }
        async run(ms) { await this.cmd(`run ${ms}`); }
        send(pkt) {
          this.p.stdin.write(`sx ${Buffer.from(pkt).toString("hex").toUpperCase()}\n`);
          return true;
        }
        async read(ms) {
          if (!this.q.length) await this.run(5);
          return this.q.length ? this.q.shift() : null;
        }
        drain() { this.q.length = 0; }
        close() {
          if (!this.p.killed) {
            this.p.stdin.write("quit\n");
            this.p.stdin.end();
            this.p.kill();
          }
        }
      }
      const dir = fs.mkdtempSync(path.join(temp, "serve-"));
      const link = new ServeLink(dir);
      try {
        await link.run(300);
        const client = new crate.Client(link, { timeout: 1000, tries: 3 });
        const fresh = await client.info();
        check(fresh.version === 1 && fresh.slots === 32 && fresh.live === 5 && fresh.buried === 0,
          "a fresh unit boots with the factory bootleg pack: 5 live, 0 buried", fresh);
        // R8 slice 5: empty the crate (bury the five factory records, clear the graveyard) so the
        // exchange below starts from nothing
        for (let s = 0; s < 5; s++) await client.bury(s);
        await client.clear();
        const info = await client.info();
        check(info.version === 1 && info.slots === 32 && info.live === 0 && info.buried === 0,
          "INFO: protocol 1, 32 slots, empty", info);
        check(info.max_record === 7428 && info.chunk === 512, "INFO: max 7428 B, 512 B chunks", info);
        const e0 = await client.slot(0);
        check(e0.state === "empty" && e0.len === 0 && e0.name === "", "slot 0 is empty", e0);

        const sample = spn.pack(spn.buildRecord(fs.readFileSync(SAMPLE, "utf8")));
        const coverRec = spn.pack(spn.buildRecord(fs.readFileSync(SAMPLE, "utf8"),
          { cover: { width: 96, height: 96, bits: checkerBits(96, 96) } }));
        const s0 = await client.put(sample);
        check(s0 === 0, "put the 228 B record -> slot 0", s0);
        const eLive = await client.slot(0);
        check(eLive.state === "live" && eLive.len === 228 && eLive.name === "THE RIFF",
          "list shows slot 0 live with its name", eLive);
        const back0 = await client.get(0);
        check(hex(back0) === hex(sample), "get returns the exact 228 B bytes");
        const s1 = await client.put(coverRec, (off, total) => { check(off <= total, "put progress stays in range"); });
        check(s1 === 1, "put the 1380 B cover record -> slot 1", s1);
        const back1 = await client.get(1);
        check(hex(back1) === hex(coverRec), "get returns the exact 1380 B cover record (3 chunks)");
        const eCov = await client.slot(1);
        check(eCov.cover_w === 96 && eCov.cover_h === 96 && eCov.len === 1380,
          "list shows the 96x96 cover", eCov);
        const all = await client.list();
        check(all.length === 32 && all[0].state === "live" && all[1].state === "live" && all[2].state === "empty",
          "list walks all 32 slots", all.length);

        const st1 = await client.request(crate.OP_DATA, [0, 0, 1, 0]);
        check(st1.status === 8, "DATA without BEGIN -> no transfer (8)", st1.status);
        const st2 = await client.request(crate.OP_LIST, [32]);
        check(st2.status === 2, "LIST slot 32 -> bad slot (2)", st2.status);
        const st3 = await client.request(crate.OP_BEGIN, [227, 0]);
        check(st3.status === 3, "BEGIN 227 -> bad length (3)", st3.status);

        await client.bury(0);
        const afterBury = await client.info();
        check(afterBury.live === 1 && afterBury.buried === 1, "bury slot 0: 1 live, 1 buried", afterBury);
        check((await client.slot(0)).state === "buried", "slot 0 is buried");
        let buryErr = null;
        try { await client.bury(20); } catch (e) { buryErr = e; }
        check(buryErr && buryErr instanceof crate.CrateError && buryErr.message.includes("bad slot"),
          "burying an empty slot is refused", buryErr && buryErr.message);
        await client.clear();
        const afterClear = await client.info();
        check(afterClear.live === 1 && afterClear.buried === 0, "clear the graveyard: 1 live, 0 buried", afterClear);
        check((await client.slot(0)).state === "empty", "the freed slot is empty");
        check((await client.put(sample)) === 0, "put now lands in the freed slot 0");
        let badRec = null;
        try { await client.put(Uint8Array.from({ length: 228 }, () => 0x55)); } catch (e) { badRec = e; }
        check(badRec && badRec instanceof crate.CrateError && badRec.message.includes("not a valid record"),
          "put refuses an invalid record before sending", badRec && badRec.message);
      } finally {
        link.close();
      }
    }
  }

  // ---------------------------------------------------- 6. pages are wired for the site build
  {
    const site = path.join(temp, "site");
    const r = spawnSync("python3", ["tools/make_site.py", "spinal-synth",
      path.join(ROOT, "spinal-synth", "build", "spinal-synth-1.1.fwsc"), "1.1", site],
      { cwd: ROOT, encoding: "utf8" });
    check(r.status === 0 && fs.existsSync(path.join(site, "store", "index.html")) &&
      fs.existsSync(path.join(site, "store", "make.html")) && fs.existsSync(path.join(site, "store", "spn.js")) &&
      fs.existsSync(path.join(site, "store", "crate.js")) && fs.existsSync(path.join(site, "store", "port.js")),
      "tools/make_site.py copies web/store/ into the site", r.stderr.trim().slice(0, 200));
    // the front page is site/landing.html with its placeholders filled and its art beside it
    const idx = fs.existsSync(path.join(site, "index.html")) ? fs.readFileSync(path.join(site, "index.html"), "utf8") : "";
    check(idx.includes("Version 1.1") && idx.includes("firmware/spinal-synth-1.1.fwsc") &&
      idx.includes('href="emu/"') && idx.includes('href="store/"') && idx.includes('href="manual/"') &&
      idx.includes("img/clown.png") && !idx.includes("{{"),
      "index.html is site/landing.html filled in (version, package, nav, art)", idx.slice(0, 120));
    check(["clown.png", "wordmark.png", "stones.png", "favicon.png"].every((f) => fs.existsSync(path.join(site, "img", f))),
      "the landing page's art is in site/img/");
    check(fs.existsSync(path.join(site, "manual", "index.html")),
      "the manual is still built beside the landing page");
    check(["theme.css", "site.js", "img/clown.png", "img/wordmark.png", "img/stones.png", "img/favicon.png"]
      .every((f) => fs.existsSync(path.join(site, f))),
      "the site's theme.css, site.js and art are in the built site");
    const read = (f) => fs.existsSync(path.join(site, f)) ? fs.readFileSync(path.join(site, f), "utf8") : "";
    check(read("manual/index.html").includes('href="../theme.css"') &&
      read("manual/index.html").includes('class="manual"'),
      "the manual links ../theme.css and wears the manual body class");
    check(["store/index.html", "store/make.html", "install/index.html", "companion/index.html", "emu/index.html"]
      .every((f) => read(f).includes("theme.css")),
      "every page links the site theme");
  }
} finally {
  cleanup();
}

console.log(`store: ${checks} checks, ${fails} failures`);
process.exit(fails ? 1 : 0);
