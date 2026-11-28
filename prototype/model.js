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
  constructor(text = "", delay = 800, limit = 128) {
    this.text = text;
    this.cursor = text.length;
    this.mode = "abc";
    this.delay = delay;
    this.pending = null;
    this.limit = limit;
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
    if (this.text.length >= this.limit) throw new Error(`${this.limit === 128 ? "Message" : "Field"} full: delete a character before adding more.`);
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
    this.channels = channels.map(channel => ({
      ...channel, txFrequency: channel.frequency, power: "Low", slot: channel.id === "dmr-b" ? 2 : 1,
      colorCode: 1, bandwidth: "Wide",
    }));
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
    this.channelDraft = null;
  }

  get activeChannel() { return this.channels.find(channel => channel.id === this.slots[this.active]); }
  get currentZone() { return zones.find(zone => zone.id === this.zone); }
  get availableChannels() { return this.channels.filter(channel => this.currentZone.channels.includes(channel.id)); }

  openChannelSettings() {
    this.channelDraft = { ...this.activeChannel };
    this.open("channelSettings");
  }

  get dirtyChannel() {
    if (!this.channelDraft) return false;
    const original = this.channels.find(channel => channel.id === this.channelDraft.id);
    return Object.keys(original).some(key => original[key] !== this.channelDraft[key]);
  }

  updateChannelField(field, value) {
    if (!this.channelDraft) throw new Error("No channel is being edited.");
    if (!["name", "frequency", "txFrequency", "power", "mode", "slot", "colorCode", "bandwidth"].includes(field)) {
      throw new Error("Unknown channel setting.");
    }
    const candidate = { ...this.channelDraft, [field]: value };
    this.channelDraft[field] = this.validateChannel(candidate)[field];
  }

  validateChannel(channel) {
    const validFrequency = value => {
      if (!/^\d{1,3}(?:\.\d{1,5})?$/.test(value) || Number(value) <= 0) {
        throw new Error("Use MHz, for example 145.50000. RF band limits are not tested in this prototype.");
      }
      return Number(value).toFixed(5);
    };
    const name = channel.name.trim();
    if (!name || name.length > 16) throw new Error("Channel names need 1-16 characters.");
    if (!["FM", "DMR"].includes(channel.mode)) throw new Error("Choose FM or DMR.");
    if (!["Low", "Mid", "High"].includes(channel.power)) throw new Error("Choose a valid power level.");
    if (![1, 2].includes(channel.slot)) throw new Error("Choose slot 1 or 2.");
    if (!Number.isInteger(channel.colorCode) || channel.colorCode < 0 || channel.colorCode > 15) throw new Error("Color code must be 0-15.");
    if (!["Wide", "Narrow"].includes(channel.bandwidth)) throw new Error("Choose Wide or Narrow bandwidth.");
    return { ...channel, name, frequency: validFrequency(channel.frequency), txFrequency: validFrequency(channel.txFrequency) };
  }

  saveChannelSettings() {
    if (!this.channelDraft) throw new Error("No channel is being edited.");
    const saved = this.validateChannel(this.channelDraft);
    saved.detail = saved.mode === "DMR" ? `Slot ${saved.slot} / CC ${saved.colorCode}` :
      `${saved.bandwidth} / ${saved.frequency === saved.txFrequency ? "simplex" : "split TX"}`;
    const index = this.channels.findIndex(channel => channel.id === saved.id);
    if (index < 0) throw new Error("The channel being edited no longer exists.");
    this.channels[index] = saved;
    this.channelDraft = null;
    this.back();
  }

  discardChannelSettings() {
    this.channelDraft = null;
    this.back();
  }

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
