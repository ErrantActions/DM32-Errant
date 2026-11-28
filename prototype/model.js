// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
export const channels = [
  { id: "fm", name: "TEST FM", frequency: "145.50000", mode: "FM", detail: "Wide / simplex", color: "mint" },
  { id: "dmr-a", name: "TEST DMR A", frequency: "433.50000", mode: "DMR", detail: "Slot 1 / CC 1", color: "blue" },
  { id: "dmr-b", name: "TEST DMR B", frequency: "433.52500", mode: "DMR", detail: "Slot 2 / CC 1", color: "violet" },
];
export const zones = [
  { id: "all", name: "TEST ALL", channels: ["fm", "dmr-a", "dmr-b"] },
  { id: "digital", name: "TEST DIGITAL", channels: ["dmr-a", "dmr-b"] },
];
export const contacts = [
  { id: "group-a", name: "TEST GROUP A", number: 1001, type: "Group" },
  { id: "group-b", name: "TEST GROUP B", number: 1002, type: "Group" },
  { id: "private", name: "TEST PRIVATE", number: 16776399, type: "Private" },
];

const KEYPAD_TEXT = {
  "0": " ", "1": ".,?!-1", "2": "abc2", "3": "def3", "4": "ghi4",
  "5": "jkl5", "6": "mno6", "7": "pqrs7", "8": "tuv8", "9": "wxyz9",
};

export class KeypadEditor {
  constructor(text = "", delay = 800) {
    this.text = text;
    this.cursor = text.length;
    this.mode = "abc";
    this.delay = delay;
    this.pending = null;
  }

  commit() { this.pending = null; }

  press(key, now) {
    if (!Object.hasOwn(KEYPAD_TEXT, key)) throw new Error("Use the radio's number keypad to enter text.");
    if (this.mode === "123") {
      this.commit();
      this.insert(key);
      return;
    }
    const alphabet = this.mode === "ABC" ? KEYPAD_TEXT[key].toUpperCase() : KEYPAD_TEXT[key];
    if (key !== "0" && this.pending?.key === key && now - this.pending.at <= this.delay) {
      this.pending.index = (this.pending.index + 1) % alphabet.length;
      this.pending.at = now;
      this.text = this.text.slice(0, this.cursor - 1) + alphabet[this.pending.index] + this.text.slice(this.cursor);
      return;
    }
    this.commit();
    this.insert(alphabet[0]);
    if (key !== "0") this.pending = { key, index: 0, at: now };
  }

  insert(character) {
    if (this.text.length >= 128) throw new Error("Message full: delete a character before adding more.");
    this.text = this.text.slice(0, this.cursor) + character + this.text.slice(this.cursor);
    this.cursor++;
  }

  move(delta) {
    this.commit();
    this.cursor = Math.max(0, Math.min(this.text.length, this.cursor + delta));
  }

  erase() {
    this.commit();
    if (!this.cursor) return;
    this.text = this.text.slice(0, this.cursor - 1) + this.text.slice(this.cursor);
    this.cursor--;
  }

  cycleMode() {
    this.commit();
    const modes = ["abc", "ABC", "123"];
    this.mode = modes[(modes.indexOf(this.mode) + 1) % modes.length];
  }
}

export class RadioModel {
  constructor() {
    this.active = "B";
    this.slots = { A: "fm", B: "dmr-a" };
    this.zone = "all";
    this.scan = false;
    this.motion = true;
    this.dual = true;
    this.history = [];
    this.screen = { name: "home", focus: 0 };
    this.compose = null;
    this.drafts = [];
    this.outbox = [];
    this.sequence = 0;
  }

  get activeChannel() { return channels.find(channel => channel.id === this.slots[this.active]); }
  get currentZone() { return zones.find(zone => zone.id === this.zone); }
  get availableChannels() { return channels.filter(channel => this.currentZone.channels.includes(channel.id)); }

  open(name, data = {}) {
    this.history.push({ ...this.screen });
    this.screen = { name, focus: 0, ...data };
  }

  back() {
    if (this.history.length) this.screen = this.history.pop();
  }

  home() {
    this.history = [];
    this.screen = { name: "home", focus: 0 };
  }

  selectChannel(id) {
    if (!this.availableChannels.some(channel => channel.id === id)) {
      throw new Error("This channel is not in the selected zone.");
    }
    this.slots[this.active] = id;
    this.home();
  }

  selectZone(id) {
    const zone = zones.find(item => item.id === id);
    if (!zone) throw new Error("Unknown zone.");
    this.zone = id;
    for (const slot of ["A", "B"]) {
      if (!zone.channels.includes(this.slots[slot])) this.slots[slot] = zone.channels[0];
    }
    this.back();
  }

  startMessage(recipient = "", draftId = null) {
    const draft = draftId === null ? null : this.drafts.find(item => item.id === draftId);
    if (draftId !== null && !draft) throw new Error("This draft no longer exists.");
    this.compose = draft ? { ...draft } : { id: null, recipient, text: "" };
    this.open("compose");
  }

  updateMessage(text) {
    if (!this.compose) throw new Error("No message is being edited.");
    if (text.length > 128) throw new Error("Messages are limited to 128 characters.");
    this.compose.text = text;
  }

  setRecipient(id) {
    if (!this.compose || !contacts.some(contact => contact.id === id)) throw new Error("Choose a valid test contact.");
    this.compose.recipient = id;
    this.back();
  }

  get dirtyMessage() {
    if (!this.compose) return false;
    const saved = this.drafts.find(draft => draft.id === this.compose.id);
    return saved ? saved.text !== this.compose.text || saved.recipient !== this.compose.recipient :
      Boolean(this.compose.text || this.compose.recipient);
  }

  saveDraft() {
    if (!this.compose?.text.trim()) throw new Error("Write a message before saving a draft.");
    const draft = { ...this.compose, id: this.compose.id ?? ++this.sequence };
    const index = this.drafts.findIndex(item => item.id === draft.id);
    if (index === -1) this.drafts.push(draft);
    else this.drafts[index] = draft;
    this.compose = null;
    this.back();
    return draft;
  }

  discardMessage() {
    this.compose = null;
    this.back();
  }

  simulateSend() {
    if (!this.compose?.text.trim()) throw new Error("Write a message first.");
    if (!contacts.some(contact => contact.id === this.compose.recipient)) throw new Error("Choose a recipient first.");
    const sent = { ...this.compose, id: ++this.sequence, status: "Simulated only" };
    this.outbox.push(sent);
    this.drafts = this.drafts.filter(draft => draft.id !== this.compose.id);
    this.compose = null;
    this.back();
    return sent;
  }
}
