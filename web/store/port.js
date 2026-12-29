// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 Charles Vestal
//
// Web MIDI plumbing for the store and maker: one port pair as the crate's link, and finding the FM-1
// with the same port rules as the installer and backup pages (web/fm1ports.js: usual names, the
// screen reader's HELLO for unusual ones, and a manual Try list for the rest).

import { pairs, usualName, askAll, IS_BLUETOOTH } from "../fm1ports.js";
import { Client, CrateError, OP_INFO } from "./crate.js";

const PICKED = "fm1-ports";

export class Link {
  constructor(input, output) {
    this.input = input;
    this.output = output;
    this.q = [];
    this.waiter = null;
    input.onmidimessage = (ev) => {
      if (ev.data[0] !== 0xF0) return;
      this.q.push(Array.from(ev.data));
      if (this.waiter) {
        const w = this.waiter;
        this.waiter = null;
        w();
      }
    };
  }
  get lost() { return this.input.state === "disconnected" || this.output.state === "disconnected"; }
  send(bytes) {
    try { this.output.send(bytes); return true; } catch (_) { return false; }
  }
  drain() { this.q.length = 0; }
  async read(ms) {
    if (!this.q.length) {
      let tm;
      await Promise.race([
        new Promise((r) => { this.waiter = r; }),
        new Promise((r) => { tm = setTimeout(r, Math.max(0, ms)); }),
      ]);
      clearTimeout(tm);
      this.waiter = null;
    }
    return this.q.length ? this.q.shift() : null;
  }
  close() { this.input.onmidimessage = null; }
}

export function storedPorts() {
  try {
    const v = JSON.parse(localStorage.getItem(PICKED) || "[]");
    return Array.isArray(v) ? v.filter((x) => typeof x === "string") : [];
  } catch (_) {
    return [];
  }
}

export function rememberPort(name) {
  const ports = storedPorts();
  if (!ports.includes(name)) {
    ports.push(name);
    try { localStorage.setItem(PICKED, JSON.stringify(ports)); } catch (_) { /* private mode: not kept */ }
  }
}

export async function requestMidiAccess() {
  if (!navigator.requestMIDIAccess)
    throw Object.assign(new Error("This browser has no Web MIDI. Open this page in Chrome or Edge."), { code: "nomidi" });
  try {
    return await navigator.requestMIDIAccess({ sysex: true });
  } catch (e) {
    throw Object.assign(new Error("Web MIDI was not allowed. Allow MIDI access and try again."), { code: "nomidi", cause: e });
  }
}

export function otherPorts(access, allowed = []) {
  return [...new Set(pairs(access).map((p) => p.name)
    .filter((n) => !usualName(n) && !allowed.includes(n) && !IS_BLUETOOTH(n)))];
}

export async function findCrate(access, { allowed = storedPorts(), only = null } = {}) {
  const probe = new Client(null, { timeout: 400, tries: 1 });
  let found = null;
  const tryPair = async (p) => {
    if (!p.output) return null;
    try { await p.input.open(); await p.output.open(); } catch (_) { return null; }
    const link = new Link(p.input, p.output);
    probe.link = link;
    try {
      await probe._ok(OP_INFO);
      return { link, name: p.name, client: new Client(link) };
    } catch (_) {
      link.close();
      return null;
    }
  };
  const askable = pairs(access).filter((p) => !IS_BLUETOOTH(p.name) &&
    (only != null ? p.name === only : usualName(p.name) || allowed.includes(p.name)));
  askable.sort((a, b) => Number(usualName(b.name)) - Number(usualName(a.name)));
  for (const p of askable) {
    found = await tryPair(p);
    if (found) break;
  }
  if (!found && only == null) {
    const heard = await askAll(access, {
      skip: (n) => usualName(n) || allowed.includes(n) || IS_BLUETOOTH(n),
    });
    for (const h of heard) {
      const p = pairs(access).find((x) => x.input === h.input);
      if (!p) continue;
      found = await tryPair(p);
      if (found) break;
    }
  }
  if (!found)
    throw new CrateError(3, "FM-1 not found. Plug it in with a USB data cable, close other apps that use its MIDI, and try again.");
  return found;
}
