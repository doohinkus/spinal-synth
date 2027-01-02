// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
//
// R8 The Bootleg Crate: the .spn record format in the browser, a mirror of tools/track.py
// (spinal-synth/docs/RECORDS.md). Text source -> record -> .spn bytes; unpack/format the other way.
// No DOM here, so the headless tests and the two store pages use the same code.

export const MAGIC = "SPN8";
export const VERSION = 1;
export const FIXED = 224;                    // bytes before the cover bits (228 with the trailing CRC-32)
export const NAME_LEN = 16;                  // NUL-padded, at most 15 characters
export const TAGLINE_LEN = 32;               // NUL-padded, at most 31 characters
export const RIFF_STEPS = 64;
export const R_MUTE = 1, R_TIE = 2, R_ACC = 4, R_FIFTH = 32;
export const COVER_MAX_W = 240, COVER_MAX_H = 240;
export const ENVELOPE_FILLER = 4096;
export const ENVELOPE_SLEEVE = 8192;

export const NPAGES = 5, PAGE_N = 4;
export const MAC_NAMES = [
  ["CRUNCH", "REZO", "SHRED", "VOLUME"],
  ["SHAPE", "DETUNE", "XMOD", "BIG BOTTOM"],
  ["RATE", "AMOUNT", "SHAPE", "DEST"],
  ["ATTACK", "DECAY", "SUSTAIN", "RELEASE"],
  ["TEMPO", "CHORUS", "DELAY", "REVERB"],
];
export const WAVE_NAMES = ["RIFF", "BOTTOM", "LEAD"];
export const FMODE_NAMES = ["LADDER", "BAND", "HIGH"];
export const KIT_NAMES = ["ANALOG", "PUNK", "BLAST", "DISCO", "666.8", "666.9", "666.6", "666.7"];
export const DRUMS_NAMES = ["NONE", "PUNK", "GALLOP", "D-BEAT", "BOOM", "HALF"];
export const MODE_NAMES = ["PENTA", "NAT MINOR", "PHRYG DOM", "HARM MIN", "DORIAN", "BLUES"];
export const LDEST_NAMES = ["FILTER", "PITCH", "AMP"];
export const KEY_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const KEY_PC = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
const MODE_ALIASES = {
  "PENTA": 0, "PENTATONIC": 0, "MINOR PENTATONIC": 0,
  "NAT MINOR": 1, "NATURAL MINOR": 1,
  "PHRYG DOM": 2, "PHRYGIAN DOM": 2, "PHRYGIAN DOMINANT": 2,
  "HARM MIN": 3, "HARMONIC MIN": 3, "HARMONIC MINOR": 3,
  "DORIAN": 4,
  "BLUES": 5,
};
const WAVE_ALIASES = { "RIFF": 0, "BOTTOM": 1, "BIG BOTTOM": 1, "LEAD": 2 };
export const DEFAULTS = {
  name: "",
  tagline: "",
  mp: [[9, 2, 3, 9], [2, 4, 3, 3], [1, 4, 0, 0], [0, 3, 9, 1], [5, 3, 2, 2]],
  wave: 0,
  fmode: 0,
  kit: 0,
  pat: 2,                                     // GALLOP
  locked: 1,
  tonic: 4,                                   // E
  mode: 0,                                    // PENTA
  octave: 0,
  bpm: 155,
  swing: 0,
  gate: 6,
  bars: 4,
  lfo_amt: [4, 0, 0],
  lfo_sel: 0,
};
export const REQUIRED = ["name", "steps"];

export class TrackError extends Error {
  constructor(message) {
    super(message);
    this.name = "TrackError";
  }
}

export function crc32(data) {
  let c = 0xFFFFFFFF;
  for (const b of data) {
    c ^= b;
    for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xEDB88320 : c >>> 1;
  }
  return (c ^ 0xFFFFFFFF) >>> 0;
}

export function defaultRecord() {
  const rec = structuredClone(DEFAULTS);
  rec.steps = Array.from({ length: RIFF_STEPS }, () => [0, 0]);
  rec.cover_w = 0;
  rec.cover_h = 0;
  rec.cover = new Uint8Array(0);
  return rec;
}

// ------------------------------------------------------------------- the step grammar (riff.h) ---

function parseNote(t) {
  if (!t || !(t[0] in KEY_PC))
    throw new TrackError(`'${t}': pitch must be '.', 1..7, or a note like C4 / F#3 / Bb2`);
  let pc = KEY_PC[t[0]];
  let i = 1;
  if (i < t.length && (t[i] === "#" || t[i] === "b")) {
    pc += t[i] === "#" ? 1 : -1;
    i++;
  }
  if (i >= t.length || !(t[i] >= "0" && t[i] <= "9"))
    throw new TrackError(`'${t}': a note needs its octave digit (C4, F#3, Bb2)`);
  const used = i + 1;
  const note = 12 * (Number(t[i]) + 1) + pc;
  if (note < 12 || note > 127)
    throw new TrackError(`'${t}': note outside C0..G9 (MIDI 12..127)`);
  return [note, used];
}

export function parseStepToken(tok) {
  if (!tok)
    throw new TrackError("empty step token");
  let pit = 0, art = 0;
  if (tok[0] === ".") {
    if (tok.length !== 1)
      throw new TrackError(`'${tok}': a rest carries no articulation`);
    return [0, 0];
  }
  let i = 1;
  if (tok[0] >= "1" && tok[0] <= "7") {
    pit = Number(tok[0]);
  } else {
    const [note, used] = parseNote(tok);
    if (note < 0 || note > 127)
      throw new TrackError(`'${tok}': note ${note} out of MIDI range 0..127`);
    pit = 0x80 | note;
    i = used;
  }
  while (i < tok.length) {
    const c = tok[i];
    if (c === "r") {
      if (i + 1 >= tok.length || !("234".includes(tok[i + 1])))
        throw new TrackError(`'${tok}': ratchet must be r2, r3 or r4`);
      if ((art >> 3) & 3)
        throw new TrackError(`'${tok}': a ratchet is written once`);
      art = (art & ~(3 << 3)) | ((Number(tok[i + 1]) - 1) << 3);
      i += 2;
    } else if ("m^>+".includes(c)) {
      const flag = { m: R_MUTE, "^": R_TIE, ">": R_ACC, "+": R_FIFTH }[c];
      if (art & flag)
        throw new TrackError(`'${tok}': flag '${c}' appears twice`);
      art |= flag;
      i++;
    } else {
      throw new TrackError(`'${tok}': unknown flag '${c}'`);
    }
  }
  return [pit, art];
}

export function stepToken(pit, art) {
  if (!pit)
    return ".";
  let tok;
  if (pit < 0x80) {
    tok = String(pit);
  } else {
    const note = pit & 0x7F;
    if (note < 12)
      throw new TrackError(`note ${note} is below C0 (MIDI 12)`);
    tok = KEY_NAMES[note % 12] + String(Math.floor(note / 12) - 1);
  }
  const rat = ((art >> 3) & 3) + 1;
  if (rat > 1) tok += `r${rat}`;
  if (art & R_MUTE) tok += "m";
  if (art & R_TIE) tok += "^";
  if (art & R_ACC) tok += ">";
  if (art & R_FIFTH) tok += "+";
  return tok;
}

export function formatSteps(steps) {
  return steps.map(([pit, art]) => stepToken(pit, art)).join(" ");
}

export function parseSteps(tokens) {
  if (tokens.length !== RIFF_STEPS)
    throw new TrackError(`STEPS has ${tokens.length} tokens, needs exactly ${RIFF_STEPS}`);
  return tokens.map((tok, i) => {
    try {
      return parseStepToken(tok);
    } catch (e) {
      if (e instanceof TrackError)
        throw new TrackError(`STEPS token ${i}: ${e.message}`);
      throw e;
    }
  });
}

// ----------------------------------------------------------------------------- the text source ---

function parseKey(tok) {
  const t = (tok || "").trim();
  if (!t || !(t[0].toUpperCase() in KEY_PC))
    throw new TrackError(`unknown key '${tok}' (C, C#, ..., B)`);
  let pc = KEY_PC[t[0].toUpperCase()];
  let rest = t.slice(1);
  if (rest.startsWith("#")) {
    pc++;
    rest = rest.slice(1);
  } else if (rest.startsWith("b")) {
    pc--;
    rest = rest.slice(1);
  }
  if (rest)
    throw new TrackError(`unknown key '${tok}' (C, C#, ..., B)`);
  return ((pc % 12) + 12) % 12;
}

function parseMode(tok) {
  const t = tok.toUpperCase().split(/\s+/).filter(Boolean).join(" ");
  if (!(t in MODE_ALIASES))
    throw new TrackError(`unknown scale mode '${tok}' (PENTA, NAT MINOR, PHRYG DOM, HARM MIN, DORIAN, BLUES)`);
  return MODE_ALIASES[t];
}

function parseInt10(text, lo, hi, what) {
  if (!/^[+-]?\d+$/.test(text))
    throw new TrackError(`${what}: '${text}' is not a number`);
  const v = Number.parseInt(text, 10);
  if (v < lo || v > hi)
    throw new TrackError(`${what}: ${v} out of range ${lo}..${hi}`);
  return v;
}

function checkText(s, maxLen, what) {
  if (s.length > maxLen)
    throw new TrackError(`${what} is ${s.length} characters, at most ${maxLen}`);
  for (const ch of s) {
    const c = ch.codePointAt(0);
    if (c < 0x20 || c > 0x7E)
      throw new TrackError(`${what} has a non-printable or non-ASCII character ${JSON.stringify(ch)}`);
  }
}

export function formatText(rec, coverPath = undefined) {
  const path = coverPath !== undefined ? coverPath : rec.cover_path;
  const out = [];
  const line = (key, val) => out.push(key.padEnd(8, " ") + val);
  line("NAME", rec.name);
  line("TAGLINE", rec.tagline || "");
  if (path) line("COVER", path);
  line("TEMPO", String(rec.bpm));
  line("SWING", String(rec.swing));
  line("GATE", String(rec.gate));
  line("LOCK", `${rec.locked ? "ON" : "OFF"} ${KEY_NAMES[rec.tonic]} ${MODE_NAMES[rec.mode]}`);
  line("OCTAVE", String(rec.octave));
  line("BARS", String(rec.bars));
  line("DRUMS", DRUMS_NAMES[rec.pat]);
  line("KIT", KIT_NAMES[rec.kit]);
  line("WAVE", WAVE_NAMES[rec.wave]);
  line("FILTER", FMODE_NAMES[rec.fmode]);
  for (let pg = 0; pg < NPAGES; pg++)
    line(`PAGE${pg + 1}`, Array.from({ length: PAGE_N }, (_, i) => `${MAC_NAMES[pg][i]} ${rec.mp[pg][i]}`).join(" "));
  line("LFO", rec.lfo_amt.join(","));
  out.push("LFO SEL " + LDEST_NAMES[rec.lfo_sel]);
  line("STEPS", formatSteps(rec.steps));
  return out.join("\n") + "\n";
}

export function parseText(text) {
  const rec = defaultRecord();
  delete rec.steps;
  rec.cover_path = null;
  const seen = new Set();
  let stepsTokens = null, stepsLine = 0;
  let coverPath = null;
  const lines = text.split(/\r\n|\n|\r/);
  for (let ln = 0; ln < lines.length; ln++) {
    const lineno = ln + 1;
    const lineText = lines[ln].trim();
    if (!lineText || lineText.startsWith("#"))
      continue;
    const m = /^(\S+)(?:\s+([\s\S]*))?$/.exec(lineText);
    const key = m[1].toUpperCase();
    const rest = (m[2] || "").trim();
    const seenOnce = (k = key) => {
      if (seen.has(k))
        throw new TrackError(`line ${lineno}: ${k} appears twice`);
      seen.add(k);
    };
    try {
      if (key === "NAME") {
        seenOnce();
        if (!rest) throw new TrackError("NAME needs a name");
        checkText(rest, 15, "NAME");
        rec.name = rest;
      } else if (key === "TAGLINE") {
        seenOnce();
        checkText(rest, 31, "TAGLINE");
        rec.tagline = rest;
      } else if (key === "COVER") {
        seenOnce();
        if (!rest) throw new TrackError("COVER needs an image path");
        coverPath = rest;
      } else if (key === "TEMPO") {
        seenOnce();
        rec.bpm = parseInt10(rest, 40, 245, "TEMPO");
      } else if (key === "SWING") {
        seenOnce();
        rec.swing = parseInt10(rest, 0, 11, "SWING");
      } else if (key === "GATE") {
        seenOnce();
        rec.gate = parseInt10(rest, 0, 11, "GATE");
      } else if (key === "OCTAVE") {
        seenOnce();
        rec.octave = parseInt10(rest, -2, 2, "OCTAVE");
      } else if (key === "BARS") {
        seenOnce();
        rec.bars = parseInt10(rest, 1, 4, "BARS");
      } else if (key === "DRUMS") {
        seenOnce();
        const v = rest.toUpperCase();
        if (!DRUMS_NAMES.includes(v))
          throw new TrackError(`unknown DRUMS '${rest}' (${DRUMS_NAMES.join(", ")})`);
        rec.pat = DRUMS_NAMES.indexOf(v);
      } else if (key === "KIT") {
        seenOnce();
        const v = rest.toUpperCase();
        if (!KIT_NAMES.includes(v))
          throw new TrackError(`unknown KIT '${rest}' (${KIT_NAMES.join(", ")})`);
        rec.kit = KIT_NAMES.indexOf(v);
      } else if (key === "WAVE") {
        seenOnce();
        const v = rest.toUpperCase().split(/\s+/).filter(Boolean).join(" ");
        if (!(v in WAVE_ALIASES))
          throw new TrackError(`unknown WAVE '${rest}' (RIFF, BOTTOM, LEAD)`);
        rec.wave = WAVE_ALIASES[v];
      } else if (key === "FILTER") {
        seenOnce();
        const v = rest.toUpperCase();
        if (!FMODE_NAMES.includes(v))
          throw new TrackError(`unknown FILTER '${rest}' (${FMODE_NAMES.join(", ")})`);
        rec.fmode = FMODE_NAMES.indexOf(v);
      } else if (key === "LOCK") {
        seenOnce();
        let toks = rest.split(/\s+/).filter(Boolean);
        if (!toks.length)
          throw new TrackError("LOCK needs 'ON KEY MODE', 'OFF', or 'OFF KEY MODE'");
        const first = toks[0].toUpperCase();
        if (first === "ON" || first === "OFF") {
          rec.locked = first === "ON" ? 1 : 0;
          toks = toks.slice(1);
        } else {
          rec.locked = 1;
        }
        if (!toks.length) {
          if (rec.locked)
            throw new TrackError("LOCK ON needs a key and a mode");
          rec.tonic = 4;
          rec.mode = 0;
        } else {
          if (toks.length < 2)
            throw new TrackError("LOCK needs a key and a mode (e.g. LOCK ON E NAT MINOR)");
          rec.tonic = parseKey(toks[0]);
          rec.mode = parseMode(toks.slice(1).join(" "));
        }
      } else if (/^PAGE\d+$/.test(key) && Number(key.slice(4)) >= 1 && Number(key.slice(4)) <= NPAGES) {
        seenOnce();
        const pg = Number(key.slice(4)) - 1;
        const toks = rest.split(/\s+/).filter(Boolean);
        const row = Array.from({ length: PAGE_N }, () => null);
        let i = 0;
        while (i < toks.length) {
          let nm = null;
          if (i + 2 < toks.length && MAC_NAMES[pg].includes((toks[i] + " " + toks[i + 1]).toUpperCase()))
            nm = (toks[i] + " " + toks[i + 1]).toUpperCase();
          else if (MAC_NAMES[pg].includes(toks[i].toUpperCase()))
            nm = toks[i].toUpperCase();
          if (nm === null)
            throw new TrackError(`unknown macro '${toks[i]}' on ${key} (expected ${MAC_NAMES[pg].join(", ")})`);
          const wide = nm.includes(" ");
          if (i + (wide ? 2 : 1) >= toks.length)
            throw new TrackError(`macro '${nm}' on ${key} needs a value 0..11`);
          const val = toks[i + (wide ? 2 : 1)];
          i += wide ? 3 : 2;
          const slot = MAC_NAMES[pg].indexOf(nm);
          if (row[slot] !== null)
            throw new TrackError(`macro '${nm}' appears twice on ${key}`);
          row[slot] = parseInt10(val, 0, 11, `${key} ${nm}`);
        }
        if (row.some((v) => v === null))
          throw new TrackError(`${key} needs all four macros (${MAC_NAMES[pg].join(", ")})`);
        rec.mp[pg] = row;
      } else if (key === "LFO") {
        const toks = rest.split(/\s+/).filter(Boolean);
        if (!toks.length)
          throw new TrackError("LFO needs three amounts (FILTER,PITCH,AMP) or 'LFO SEL FILTER|PITCH|AMP'");
        if (toks[0].toUpperCase() === "SEL") {
          const sel = toks.length > 1 ? toks[1] : "";
          rec.lfo_sel = LDEST_NAMES.includes(sel.toUpperCase())
            ? LDEST_NAMES.indexOf(sel.toUpperCase())
            : parseInt10(sel, 0, 2, "LFO SEL");
        } else {
          seenOnce("LFO");
          const nums = rest.replace(/,/g, " ").split(/\s+/).filter(Boolean);
          if (nums.length !== 3)
            throw new TrackError("LFO needs three amounts: FILTER,PITCH,AMP (e.g. LFO 4,0,0)");
          rec.lfo_amt = nums.map((n, i) => parseInt10(n, 0, 11, `LFO ${["FILTER", "PITCH", "AMP"][i]}`));
        }
      } else if (key === "STEPS") {
        seenOnce();
        stepsTokens = rest.split(/\s+/).filter(Boolean);
        stepsLine = lineno;
      } else {
        throw new TrackError(`unknown keyword '${m[1]}'`);
      }
    } catch (e) {
      if (e instanceof TrackError)
        throw new TrackError(`line ${lineno}: ${e.message}`);
      throw e;
    }
  }
  if (!seen.has("NAME")) throw new TrackError("missing NAME");
  if (!seen.has("STEPS")) throw new TrackError("missing STEPS");
  try {
    rec.steps = parseSteps(stepsTokens);
  } catch (e) {
    if (e instanceof TrackError)
      throw new TrackError(`line ${stepsLine}: ${e.message}`);
    throw e;
  }
  rec.cover_path = coverPath;
  return rec;
}

// ---------------------------------------------------------------------------------- the cover ---

export function coverBitsFromRGBA(rgba, w, h) {
  if (w < 1 || h < 1 || w > COVER_MAX_W || h > COVER_MAX_H)
    throw new TrackError(`cover ${w}x${h} outside 1..${COVER_MAX_W} x 1..${COVER_MAX_H}`);
  const bits = new Uint8Array(Math.ceil((w * h) / 8));
  for (let i = 0; i < w * h; i++) {
    const r = rgba[i * 4], g = rgba[i * 4 + 1], b = rgba[i * 4 + 2], a = rgba[i * 4 + 3];
    // composite over black like track.py's load_cover, then luma; ink is brighter than mid-grey
    const gray = Math.round((r * a / 255 * 299 + g * a / 255 * 587 + b * a / 255 * 114) / 1000);
    if (gray > 127) bits[i >> 3] |= 0x80 >> (i & 7);
  }
  return bits;
}

export function buildRecord(text, { cover = null } = {}) {
  const rec = parseText(text);
  if (cover) {
    if (!cover.bits || !(cover.width > 0) || !(cover.height > 0))
      throw new TrackError("cover: needs width, height and bits");
    rec.cover_w = cover.width;
    rec.cover_h = cover.height;
    rec.cover = cover.bits instanceof Uint8Array ? cover.bits : Uint8Array.from(cover.bits);
  } else if (rec.cover_path) {
    throw new TrackError(`COVER ${rec.cover_path}: choose the cover image in the page`);
  }
  return rec;
}

// ---------------------------------------------------------------------------- validating/packing ---

const isInt = (v) => typeof v === "number" && Number.isInteger(v);

export function validate(rec) {
  const intRange = (key, lo, hi) => {
    const v = rec[key];
    if (!isInt(v) || v < lo || v > hi)
      throw new TrackError(`${key}: ${JSON.stringify(v)} out of range ${lo}..${hi}`);
  };
  if (typeof rec.name !== "string" || !rec.name)
    throw new TrackError("name: must be a non-empty string");
  checkText(rec.name, 15, "name");
  if (typeof (rec.tagline ?? "") !== "string")
    throw new TrackError("tagline: must be a string");
  checkText(rec.tagline ?? "", 31, "tagline");
  const mp = rec.mp;
  if (!Array.isArray(mp) || mp.length !== NPAGES)
    throw new TrackError(`mp: needs ${NPAGES} rows of ${PAGE_N}`);
  mp.forEach((row, pg) => {
    if (!Array.isArray(row) || row.length !== PAGE_N)
      throw new TrackError(`mp[${pg}]: needs ${PAGE_N} values`);
    row.forEach((v, slot) => {
      if (!isInt(v) || v < 0 || v > 11)
        throw new TrackError(`mp[${pg}][${slot}]: ${JSON.stringify(v)} out of range 0..11`);
    });
  });
  for (const [key, limit] of [["wave", WAVE_NAMES.length], ["fmode", FMODE_NAMES.length],
    ["kit", KIT_NAMES.length], ["pat", DRUMS_NAMES.length], ["mode", MODE_NAMES.length],
    ["lfo_sel", LDEST_NAMES.length]])
    intRange(key, 0, limit - 1);
  intRange("locked", 0, 1);
  intRange("tonic", 0, 11);
  intRange("octave", -2, 2);
  intRange("bpm", 40, 245);
  intRange("swing", 0, 11);
  intRange("gate", 0, 11);
  intRange("bars", 1, 4);
  const amt = rec.lfo_amt;
  if (!Array.isArray(amt) || amt.length !== 3)
    throw new TrackError("lfo_amt: needs three values");
  amt.forEach((v, i) => {
    if (!isInt(v) || v < 0 || v > 11)
      throw new TrackError(`lfo_amt[${i}]: ${JSON.stringify(v)} out of range 0..11`);
  });
  const steps = rec.steps;
  if (!Array.isArray(steps) || steps.length !== RIFF_STEPS)
    throw new TrackError(`steps: needs ${RIFF_STEPS} steps`);
  steps.forEach((s, i) => {
    if (!Array.isArray(s) || s.length !== 2)
      throw new TrackError(`steps[${i}]: needs {pit, art}`);
    const [pit, art] = s;
    if (!isInt(pit) || !isInt(art))
      throw new TrackError(`steps[${i}]: pit and art must be ints`);
    if (!(pit === 0 || (pit >= 1 && pit <= 7) || (pit >= 0x80 && pit <= 0xFF)))
      throw new TrackError(`steps[${i}]: pit ${pit} is not a rest, a degree 1..7 or 0x80|midi`);
    if (pit >= 0x80 && pit < 0x80 + 12)
      throw new TrackError(`steps[${i}]: note ${pit & 0x7F} is below C0 (MIDI 12)`);
    if (art & ~0x3F)
      throw new TrackError(`steps[${i}]: art ${art.toString(16)} has bits outside R_* and the ratchet`);
    if (pit === 0 && art)
      throw new TrackError(`steps[${i}]: a rest carries no articulation`);
  });
  const cw = rec.cover_w ?? 0, ch = rec.cover_h ?? 0, bits = rec.cover ?? new Uint8Array(0);
  if (!isInt(cw) || !isInt(ch))
    throw new TrackError("cover_w/cover_h must be ints");
  if (cw < 0 || ch < 0 || cw > COVER_MAX_W || ch > COVER_MAX_H)
    throw new TrackError(`cover: ${cw}x${ch} outside 0..${COVER_MAX_W} x 0..${COVER_MAX_H}`);
  if ((cw === 0) !== (ch === 0))
    throw new TrackError(`cover: ${cw}x${ch} — width and height must both be 0 or both nonzero`);
  const want = Math.ceil((cw * ch) / 8);
  if (!(bits instanceof Uint8Array) || bits.length !== want)
    throw new TrackError(`cover: ${bits instanceof Uint8Array ? bits.length : typeof bits} bytes, ${cw}x${ch} needs ${want}`);
  const total = FIXED + want + 4;
  if (total > ENVELOPE_SLEEVE)
    throw new TrackError(`record is ${total} bytes, over the ${ENVELOPE_SLEEVE}-byte sleeve envelope`);
}

const asciiBytes = (s, len) => {
  const out = new Uint8Array(len);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
};
const u16le = (v) => [v & 0xFF, (v >> 8) & 0xFF];
const u32le = (v) => [v & 0xFF, (v >>> 8) & 0xFF, (v >>> 16) & 0xFF, (v >>> 24) & 0xFF];

export function pack(rec) {
  validate(rec);
  const out = [];
  for (const ch of MAGIC) out.push(ch.charCodeAt(0));
  out.push(...u16le(VERSION), ...u16le(0));
  out.push(...asciiBytes(rec.name, NAME_LEN));
  out.push(...asciiBytes(rec.tagline || "", TAGLINE_LEN));
  for (const row of rec.mp) out.push(...row);
  out.push(rec.wave, rec.fmode, rec.kit, rec.pat, rec.locked, rec.tonic, rec.mode);
  out.push(rec.octave & 0xFF);
  out.push(rec.bpm, rec.swing, rec.gate, rec.bars);
  out.push(...rec.lfo_amt, rec.lfo_sel);
  for (const [pit, art] of rec.steps) out.push(pit, art);
  out.push(...u16le(rec.cover_w ?? 0), ...u16le(rec.cover_h ?? 0));
  const bits = rec.cover ?? new Uint8Array(0);
  for (const b of bits) out.push(b);
  const body = Uint8Array.from(out);
  const crc = crc32(body);
  return Uint8Array.from([...body, ...u32le(crc)]);
}

function unpad(raw, what, maxLen) {
  let end = raw.indexOf(0);
  const body = end < 0 ? raw : raw.subarray(0, end);
  if (end >= 0) {
    for (let i = end; i < raw.length; i++)
      if (raw[i] !== 0)
        throw new TrackError(`${what}: non-zero bytes after the NUL terminator`);
  }
  for (const b of body)
    if (b < 0x20 || b > 0x7E)
      throw new TrackError(`${what}: non-printable or non-ASCII byte 0x${b.toString(16).padStart(2, "0")}`);
  return String.fromCharCode(...body);
}

export function unpack(data) {
  const b = data instanceof Uint8Array ? data : Uint8Array.from(data);
  if (b.length < FIXED + 4)
    throw new TrackError(`file is ${b.length} bytes, shorter than the ${FIXED + 4}-byte minimum`);
  if (String.fromCharCode(...b.subarray(0, 4)) !== MAGIC)
    throw new TrackError(`bad magic ${JSON.stringify(String.fromCharCode(...b.subarray(0, 4)))}, expected '${MAGIC}'`);
  const version = b[4] | b[5] << 8;
  const reserved = b[6] | b[7] << 8;
  if (version !== VERSION)
    throw new TrackError(`unsupported version ${version}, expected ${VERSION}`);
  if (reserved !== 0)
    throw new TrackError(`reserved field is ${reserved}, must be 0`);
  const gotCrc = (b[b.length - 4] | b[b.length - 3] << 8 | b[b.length - 2] << 16 | b[b.length - 1] << 24) >>> 0;
  const wantCrc = crc32(b.subarray(0, b.length - 4));
  if (gotCrc !== wantCrc)
    throw new TrackError(`CRC-32 mismatch: file says ${gotCrc.toString(16).toUpperCase().padStart(8, "0")}, bytes give ${wantCrc.toString(16).toUpperCase().padStart(8, "0")}`);
  const rec = {};
  rec.name = unpad(b.subarray(8, 24), "name", 15);
  rec.tagline = unpad(b.subarray(24, 56), "tagline", 31);
  rec.mp = Array.from({ length: NPAGES }, (_, pg) => Array.from({ length: 4 }, (_, slot) => b[56 + pg * 4 + slot]));
  rec.wave = b[76]; rec.fmode = b[77]; rec.kit = b[78]; rec.pat = b[79];
  rec.locked = b[80]; rec.tonic = b[81]; rec.mode = b[82];
  rec.octave = (b[83] << 24) >> 24;
  rec.bpm = b[84]; rec.swing = b[85]; rec.gate = b[86]; rec.bars = b[87];
  rec.lfo_amt = [b[88], b[89], b[90]];
  rec.lfo_sel = b[91];
  rec.steps = Array.from({ length: RIFF_STEPS }, (_, i) => [b[92 + i * 2], b[93 + i * 2]]);
  const cw = b[220] | b[221] << 8, ch = b[222] | b[223] << 8;
  const wantLen = FIXED + Math.ceil((cw * ch) / 8) + 4;
  if (cw > COVER_MAX_W || ch > COVER_MAX_H)
    throw new TrackError(`cover: ${cw}x${ch} outside 0..${COVER_MAX_W} x 0..${COVER_MAX_H}`);
  if ((cw === 0) !== (ch === 0))
    throw new TrackError(`cover: ${cw}x${ch} — width and height must both be 0 or both nonzero`);
  if (b.length !== wantLen)
    throw new TrackError(`file is ${b.length} bytes, ${cw}x${ch} cover needs ${wantLen}`);
  rec.cover_w = cw;
  rec.cover_h = ch;
  rec.cover = b.slice(FIXED, FIXED + Math.ceil((cw * ch) / 8));
  try {
    validate(rec);
  } catch (e) {
    if (e instanceof TrackError)
      throw new TrackError(`field out of range: ${e.message}`);
    throw e;
  }
  return rec;
}

export function check(data) {
  return unpack(data);
}

export function envelopeName(size) {
  if (size <= ENVELOPE_FILLER) return "4 KB filler";
  if (size <= ENVELOPE_SLEEVE) return "8 KB sleeve";
  return "oversize";
}

// ------------------------------------------------------------------------------- beats / seeding ---
// The kick lane of app.c's DRUM_L table, over the 64-step grid: the maker's "start from a beat".
// Bit b is step b, exactly as seq_kit() reads it.
export const BEATS = {
  NONE: 0x0000000000000000n,
  PUNK: 0x0101010101010101n,
  GALLOP: 0x0001090909090909n,
  "D-BEAT": 0x0401040104010401n,
  BOOM: 0x4101010101010101n,
  HALF: 0x2441044104410441n,
};

export function beatSteps(name) {
  const key = String(name || "").toUpperCase();
  if (!(key in BEATS))
    throw new TrackError(`unknown beat '${name}' (${Object.keys(BEATS).join(", ")})`);
  const mask = BEATS[key];
  return Array.from({ length: RIFF_STEPS }, (_, i) => ((mask >> BigInt(i)) & 1n) ? "1" : ".");
}

export function seedBeat(text, beat) {
  const key = String(beat || "").toUpperCase();
  if (!(key in BEATS))
    throw new TrackError(`unknown beat '${beat}' (${Object.keys(BEATS).join(", ")})`);
  const tokens = beatSteps(key);
  const lines = text.split(/\r\n|\n|\r/);
  let gotDrums = false, gotSteps = false;
  const out = lines.map((line) => {
    const t = line.trim();
    const key0 = t.split(/\s+/)[0].toUpperCase();
    if (key0 === "DRUMS") { gotDrums = true; return `DRUMS   ${key}`; }
    if (key0 === "STEPS") { gotSteps = true; return `STEPS   ${tokens.join(" ")}`; }
    return line;
  });
  if (!gotDrums) out.push(`DRUMS   ${key}`);
  if (!gotSteps) out.push(`STEPS   ${tokens.join(" ")}`);
  return out.join("\n").replace(/\n*$/, "") + "\n";
}
