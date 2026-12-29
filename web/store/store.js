// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
// The Bootleg Crate store page: list the FM-1's crate, read and draw each live record's sleeve,
// put records on from .spn or track text, take them off (bury), and clear the graveyard.

import { check, buildRecord, pack, unpack, envelopeName } from "./spn.js";
import { requestMidiAccess, findCrate, otherPorts, storedPorts, rememberPort } from "./port.js";

const $ = (id) => document.getElementById(id);
const statusEl = $("status"), alertEl = $("alert"), statusBox = $("statusBox");
const connectBtn = $("connect"), fileEl = $("file"), putBtn = $("put");
const bar = $("bar"), fileInfo = $("fileInfo");

let access = null;
let dev = null;
let busy = false;
let pending = null;

function say(text, isErr = false) {
  statusEl.textContent = isErr ? "" : text;
  alertEl.textContent = isErr ? text : "";
  statusBox.className = "status" + (isErr ? " err" : "");
}

function setBusy(on) {
  busy = on;
  connectBtn.disabled = on;
  fileEl.disabled = on;
  for (const b of document.querySelectorAll("#crate button"))
    b.disabled = on;
  putBtn.disabled = on || !dev || !pending;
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

function fileStem(name) {
  return (name || "record").replace(/[^A-Za-z0-9._-]+/g, "_").replace(/^_+|_+$/g, "") || "record";
}

function downloadRecord(rec, bytes) {
  const blob = new Blob([bytes], { type: "application/octet-stream" });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = `${fileStem(rec.name)}.spn`;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function sleeveCard(ent, rec, bytes) {
  const el = document.createElement("article");
  el.className = "sleeve";
  const box = document.createElement("div");
  box.className = "coverbox";
  if (rec.cover_w && rec.cover_h) {
    const c = document.createElement("canvas");
    c.setAttribute("aria-hidden", "true");
    drawCover(c, rec.cover_w, rec.cover_h, rec.cover);
    box.append(c);
  } else {
    const n = document.createElement("span");
    n.className = "nocover";
    n.textContent = "NO COVER";
    box.append(n);
  }
  el.append(box);
  const h = document.createElement("h3");
  h.textContent = rec.name;
  el.append(h);
  if (rec.tagline) {
    const t = document.createElement("p");
    t.className = "tagline";
    t.textContent = rec.tagline;
    el.append(t);
  }
  const meta = document.createElement("p");
  meta.className = "meta";
  const cover = rec.cover_w ? `cover ${rec.cover_w}×${rec.cover_h}` : "no cover";
  meta.textContent = `SLOT ${ent.slot + 1} · ${bytes.length} B · ${envelopeName(bytes.length)} · ${cover}`;
  el.append(meta);
  const row = document.createElement("div");
  row.className = "row";
  const dl = document.createElement("button");
  dl.type = "button";
  dl.className = "quiet";
  dl.textContent = "Download";
  dl.addEventListener("click", () => downloadRecord(rec, bytes));
  const off = document.createElement("button");
  off.type = "button";
  off.className = "quiet";
  off.textContent = "Take off";
  off.addEventListener("click", () => bury(ent.slot, rec.name));
  row.append(dl, off);
  el.append(row);
  return el;
}

function buriedCard(ent) {
  const el = document.createElement("article");
  el.className = "sleeve buried";
  const box = document.createElement("div");
  box.className = "coverbox";
  const n = document.createElement("span");
  n.className = "nocover";
  n.textContent = "BURIED";
  box.append(n);
  el.append(box);
  const h = document.createElement("h3");
  h.textContent = ent.name || "Buried record";
  el.append(h);
  const meta = document.createElement("p");
  meta.className = "meta";
  meta.textContent = `SLOT ${ent.slot + 1} · ${ent.len} B · buried`;
  el.append(meta);
  return el;
}

async function loadCrate() {
  if (!dev) return;
  const client = dev.client;
  const info = await client.info();
  $("info").textContent = `${info.slots} slots · ${info.live} live · ${info.buried} buried · records up to ${info.max_record} B`;
  $("gravebox").hidden = info.buried === 0;
  $("clearask").hidden = true;
  if (info.buried) $("graveInfo").textContent = `${info.buried} buried record${info.buried === 1 ? "" : "s"} wait in the graveyard. They do not play, and their slots stay taken until you clear it.`;
  const list = await client.list();
  const grid = $("sleeves");
  grid.replaceChildren();
  let shown = 0;
  for (const ent of list) {
    if (ent.state === "empty") continue;
    if (ent.state === "buried") {
      grid.append(buriedCard(ent));
      shown++;
      continue;
    }
    say(`Reading slot ${ent.slot + 1}…`);
    const bytes = await client.get(ent.slot);
    const rec = unpack(bytes);
    grid.append(sleeveCard(ent, rec, bytes));
    shown++;
  }
  $("empty").hidden = shown > 0;
  say(`Connected to ${dev.name}: ${info.live} live, ${info.buried} buried of ${info.slots} slots.`);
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
    b.addEventListener("click", () => connect(n));
    li.append(sp, b);
    ul.append(li);
  }
  $("portpick").hidden = false;
}

async function connect(only = null) {
  if (busy) return;
  setBusy(true);
  say("Looking for the FM-1…");
  try {
    access = access || await requestMidiAccess();
    const d = await findCrate(access, { only });
    if (dev) dev.link.close();
    dev = d;
    if (only) rememberPort(only);
    $("crate").hidden = false;
    $("portpick").hidden = true;
    connectBtn.textContent = "Reconnect";
    await loadCrate();
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
    if (e && e.code === 3) showPorts();
  } finally {
    setBusy(false);
  }
}

async function bury(slot, name) {
  if (busy || !dev) return;
  setBusy(true);
  try {
    await dev.client.bury(slot);
    say(`Took "${name}" off the crate (buried in slot ${slot + 1}). Clear the graveyard to free the slot.`);
    await loadCrate();
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
  } finally {
    setBusy(false);
  }
}

async function clearGraveyard() {
  if (busy || !dev) return;
  setBusy(true);
  try {
    await dev.client.clear();
    say("Graveyard cleared.");
    await loadCrate();
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
  } finally {
    setBusy(false);
  }
}

fileEl.addEventListener("change", async () => {
  pending = null;
  putBtn.disabled = true;
  fileInfo.hidden = true;
  const f = fileEl.files && fileEl.files[0];
  if (!f) return;
  try {
    const raw = new Uint8Array(await f.arrayBuffer());
    const isSpn = raw.length >= 4 && raw[0] === 0x53 && raw[1] === 0x50 && raw[2] === 0x4E && raw[3] === 0x38;
    const rec = isSpn ? check(raw) : buildRecord(new TextDecoder().decode(raw));
    const bytes = isSpn ? raw : pack(rec);
    pending = { bytes, rec, name: f.name };
    fileInfo.hidden = false;
    fileInfo.textContent = `"${rec.name}" · ${bytes.length} B · ${envelopeName(bytes.length)}${rec.cover_w ? ` · cover ${rec.cover_w}×${rec.cover_h}` : " · no cover"} — ready to put on the FM-1.`;
    say(`Ready to put "${rec.name}" on the FM-1.`);
    putBtn.disabled = busy || !dev;
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
  }
});

putBtn.addEventListener("click", async () => {
  if (busy || !dev || !pending) return;
  setBusy(true);
  bar.hidden = false;
  bar.value = 0;
  try {
    const slot = await dev.client.put(pending.bytes, (off, total) => {
      bar.value = Math.round((off * 100) / total);
    });
    say(`Put "${pending.rec.name}" on the FM-1 in slot ${slot + 1}.`);
    pending = null;
    fileInfo.hidden = true;
    fileEl.value = "";
    await loadCrate();
  } catch (e) {
    say(e && e.message ? e.message : String(e), true);
  } finally {
    bar.hidden = true;
    setBusy(false);
  }
});

connectBtn.addEventListener("click", () => connect());
$("clear").addEventListener("click", () => { $("clearask").hidden = false; });
$("clearno").addEventListener("click", () => { $("clearask").hidden = true; });
$("clearyes").addEventListener("click", clearGraveyard);
