// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
// The Bootleg Crate record maker: edit the text source, seed it from a beat, load a cover,
// build the .spn with spn.js, and download it or put it on the FM-1 with crate.js.

import { buildRecord, pack, envelopeName, coverBitsFromRGBA, seedBeat, TrackError,
  COVER_MAX_W, COVER_MAX_H } from "./spn.js";
import { requestMidiAccess, findCrate, otherPorts, storedPorts, rememberPort } from "./port.js";

const $ = (id) => document.getElementById(id);
const statusEl = $("status"), alertEl = $("alert"), statusBox = $("statusBox");
const textEl = $("text"), coverEl = $("cover"), clearCoverBtn = $("clearcover");
const buildBtn = $("build"), downloadBtn = $("download"), sendBtn = $("send");
const bar = $("bar"), buildInfo = $("buildInfo"), previewBox = $("previewbox");

const DEFAULT_TEXT = `NAME    THE RIFF
TAGLINE the artist is the FM-1
TEMPO   155
SWING   0
GATE    6
LOCK    ON E PENTA
OCTAVE  0
BARS    4
DRUMS   GALLOP
KIT     ANALOG
WAVE    RIFF
FILTER  LADDER
PAGE1   CRUNCH 9 REZO 2 SHRED 3 VOLUME 9
PAGE2   SHAPE 2 DETUNE 4 XMOD 3 BIG BOTTOM 3
PAGE3   RATE 1 AMOUNT 4 SHAPE 0 DEST 0
PAGE4   ATTACK 0 DECAY 3 SUSTAIN 9 RELEASE 1
PAGE5   TEMPO 5 CHORUS 3 DELAY 2 REVERB 2
LFO     4,0,0
LFO SEL FILTER
STEPS   1 . 1m 1m 1 . 1m 1m 1 . 1m 1m 1 3^ 5r2 5r2 1 . 1m 1m 1 . 1m 1m 1+ . 1m+ 1m 6> . 6m> . 4 . 4m 4m 4 . 4m 4m 4 . 4m 4m 5r3 5r3 5r2 5 1 1 1 1 C4 . C4m C4m 1+ 1+ 7r4m^>+ . 5 5 . 1
`;

let access = null;
let dev = null;
let busy = false;
let cover = null;
let built = null;

function say(text, isErr = false) {
  statusEl.textContent = isErr ? "" : text;
  alertEl.textContent = isErr ? text : "";
  statusBox.className = "status" + (isErr ? " err" : "");
}

function setBusy(on) {
  busy = on;
  for (const b of document.querySelectorAll("button"))
    b.disabled = on;
  coverEl.disabled = on;
  if (!on) {
    buildBtn.disabled = false;
    downloadBtn.disabled = !built;
    sendBtn.disabled = !built;
    clearCoverBtn.hidden = !cover;
  }
}

function drawCover(canvas, w, h, bits) {
  canvas.width = w;
  canvas.height = h;
  const ctx = canvas.getContext("2d");
  const img = ctx.createImageData(w, h);
  const px = img.data;
  for (let i = 0; i < w * h; i++) {
    const ink = (bits[i >> 3] >> (7 - (i & 7))) & 1;
    px[i * 4] = ink ? 23 : 250;
    px[i * 4 + 1] = ink ? 19 : 244;
    px[i * 4 + 2] = ink ? 15 : 232;
    px[i * 4 + 3] = 255;
  }
  ctx.putImageData(img, 0, 0);
}

function showCover() {
  previewBox.replaceChildren();
  if (!cover) {
    const n = document.createElement("span");
    n.className = "nocover";
    n.textContent = "NO COVER";
    previewBox.append(n);
    $("coverInfo").textContent = "No cover.";
    clearCoverBtn.hidden = true;
    return;
  }
  const c = document.createElement("canvas");
  c.setAttribute("aria-hidden", "true");
  drawCover(c, cover.width, cover.height, cover.bits);
  previewBox.append(c);
  $("coverInfo").textContent = `${cover.name || "cover"} · ${cover.width}×${cover.height} · ${cover.bits.length} B of bits`;
  clearCoverBtn.hidden = false;
}

function fileStem(name) {
  return (name || "record").replace(/[^A-Za-z0-9._-]+/g, "_").replace(/^_+|_+$/g, "") || "record";
}

function buildNow() {
  try {
    const rec = buildRecord(textEl.value, { cover });
    const bytes = pack(rec);
    built = { rec, bytes };
    buildInfo.hidden = false;
    buildInfo.textContent = `"${rec.name}" · ${bytes.length} B · ${envelopeName(bytes.length)}${rec.cover_w ? ` · cover ${rec.cover_w}×${rec.cover_h}` : " · no cover"}`;
    say(`Made "${rec.name}": ${bytes.length} bytes.`);
    downloadBtn.disabled = false;
    sendBtn.disabled = false;
    return built;
  } catch (e) {
    built = null;
    buildInfo.hidden = true;
    downloadBtn.disabled = true;
    sendBtn.disabled = true;
    say(e && e.message ? e.message : String(e), true);
    return null;
  }
}

async function readCover(file) {
  let source;
  if (window.createImageBitmap) {
    source = await createImageBitmap(file);
  } else {
    source = await new Promise((resolve, reject) => {
      const img = new Image();
      const url = URL.createObjectURL(file);
      img.onload = () => { URL.revokeObjectURL(url); resolve(img); };
      img.onerror = () => { URL.revokeObjectURL(url); reject(new TrackError("cannot read the cover image")); };
      img.src = url;
    });
  }
  const w = source.width, h = source.height;
  if (w < 1 || h < 1 || w > COVER_MAX_W || h > COVER_MAX_H)
    throw new TrackError(`cover ${w}×${h} outside 1..${COVER_MAX_W} x 1..${COVER_MAX_H}`);
  const c = document.createElement("canvas");
  c.width = w;
  c.height = h;
  const ctx = c.getContext("2d", { willReadFrequently: true });
  ctx.fillStyle = "#000";
  ctx.fillRect(0, 0, w, h);
  ctx.drawImage(source, 0, 0);
  if (source.close) source.close();
  const bits = coverBitsFromRGBA(ctx.getImageData(0, 0, w, h).data, w, h);
  return { width: w, height: h, bits, name: file.name };
}

function showPorts() {
  const ul = $("portlist");
  ul.replaceChildren();
  const names = access ? otherPorts(access, storedPorts()) : [];
  if (!names.length) {
    const li = document.createElement("li");
    li.textContent = "No other MIDI ports.";
    ul.append(li);
  }
  for (const n of names) {
    const li = document.createElement("li");
    const sp = document.createElement("span");
    sp.textContent = n;
    const b = document.createElement("button");
    b.type = "button";
    b.className = "quiet";
    b.textContent = "Try";
    b.setAttribute("aria-label", `Try ${n}`);
    b.addEventListener("click", () => connectPort(n));
    li.append(sp, b);
    ul.append(li);
  }
  $("portpick").hidden = false;
}

async function connectPort(only = null) {
  if (busy) return null;
  setBusy(true);
  try {
    access = access || await requestMidiAccess();
    const d = await findCrate(access, { only });
    if (dev) dev.link.close();
    dev = d;
    if (only) rememberPort(only);
    $("portpick").hidden = true;
    say(`Connected to ${dev.name}.`);
    return dev;
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
    if (e && e.code === 3) showPorts();
    return null;
  } finally {
    setBusy(false);
  }
}

textEl.addEventListener("input", () => {
  built = null;
  downloadBtn.disabled = true;
  sendBtn.disabled = true;
  buildInfo.hidden = true;
});

for (const b of document.querySelectorAll("#beats button")) {
  b.addEventListener("click", () => {
    textEl.value = seedBeat(textEl.value, b.dataset.beat);
    built = null;
    downloadBtn.disabled = true;
    sendBtn.disabled = true;
    buildInfo.hidden = true;
    say(`${b.dataset.beat} beat seeded into STEPS.`);
  });
}

$("reset").addEventListener("click", () => {
  textEl.value = DEFAULT_TEXT;
  cover = null;
  coverEl.value = "";
  built = null;
  showCover();
  downloadBtn.disabled = true;
  sendBtn.disabled = true;
  buildInfo.hidden = true;
  say("The text is back to the starting record.");
});

coverEl.addEventListener("change", async () => {
  const f = coverEl.files && coverEl.files[0];
  if (!f) return;
  try {
    cover = await readCover(f);
    showCover();
    built = null;
    downloadBtn.disabled = true;
    sendBtn.disabled = true;
    say(`Cover loaded: ${cover.width}×${cover.height} from ${f.name}.`);
  } catch (e) {
    cover = null;
    showCover();
    say(e && e.message ? e.message : String(e), true);
  }
});

clearCoverBtn.addEventListener("click", () => {
  cover = null;
  coverEl.value = "";
  showCover();
  built = null;
  downloadBtn.disabled = true;
  sendBtn.disabled = true;
  say("Cover removed.");
});

buildBtn.addEventListener("click", buildNow);

downloadBtn.addEventListener("click", () => {
  const b = built || buildNow();
  if (!b) return;
  const blob = new Blob([b.bytes], { type: "application/octet-stream" });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = `${fileStem(b.rec.name)}.spn`;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
  say(`Downloaded "${a.download}" (${b.bytes.length} bytes).`);
});

sendBtn.addEventListener("click", async () => {
  const b = built || buildNow();
  if (!b || busy) return;
  if (!dev) {
    const d = await connectPort();
    if (!d) return;
  }
  setBusy(true);
  bar.hidden = false;
  bar.value = 0;
  try {
    const slot = await dev.client.put(b.bytes, (off, total) => {
      bar.value = Math.round((off * 100) / total);
    });
    say(`Saved "${b.rec.name}" to the FM-1 in slot ${slot + 1}.`);
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
    if (e && e.code === 3) showPorts();
  } finally {
    bar.hidden = true;
    setBusy(false);
  }
});

textEl.value = DEFAULT_TEXT;
showCover();
