// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Synthetic UI data, following RadioFoundry's data-only DM32 stock codeplug specification.
import { mkdir, writeFile } from "node:fs/promises";
import { dirname } from "node:path";
import { pathToFileURL } from "node:url";
import { putFreq } from "./vendor/radiofoundry/fields.js";
import { readStock, detectStock, pageMap } from "./vendor/radiofoundry/stock_baofeng.js";

const PAGE = 0x1000;
const put16 = (bytes, offset, value) => {
  bytes[offset] = value & 255;
  bytes[offset + 1] = value >> 8;
};
const put24 = (bytes, offset, value) => {
  bytes[offset] = value & 255;
  bytes[offset + 1] = (value >> 8) & 255;
  bytes[offset + 2] = value >> 16;
};
const name = (bytes, offset, size, text) => {
  if (text.length >= size || !/^[ -~]+$/.test(text)) throw new Error("Invalid synthetic name.");
  bytes.fill(0, offset, offset + size);
  bytes.set(new TextEncoder().encode(text), offset);
};

export function buildFixture() {
  const blocks = new Map([0x0B, 0x0F, 0x12, 0x42, 0x44, 0x5C, 0x67].map(id => [id, new Uint8Array(PAGE)]));
  const channels = [
    { name: "TEST FM", frequency: 145500000, digital: false, contact: 0, slot: 1 },
    { name: "TEST DMR A", frequency: 433500000, digital: true, contact: 1, slot: 1 },
    { name: "TEST DMR B", frequency: 433525000, digital: true, contact: 2, slot: 2 },
  ];
  const bank = blocks.get(0x12);
  put16(bank, 0, channels.length);
  channels.forEach((channel, index) => {
    const offset = 0x10 + index * 0x30;
    name(bank, offset, 16, channel.name);
    putFreq(bank, offset + 0x10, channel.frequency);
    putFreq(bank, offset + 0x14, channel.frequency);
    bank[offset + 0x18] = channel.digital ? 0x10 : 0;
    bank[offset + 0x19] = channel.digital ? 0 : 0x80;
    bank[offset + 0x1D] = (channel.slot === 2 ? 0x10 : 0) | 1;
    bank[offset + 0x1F] = channel.digital ? 1 : 0;
    put16(bank, offset + 0x21, 0xFFFF);
    put16(bank, offset + 0x23, 0xFFFF);
    blocks.get(0x42)[index * 2] = channel.digital ? 1 : 0;
    blocks.get(0x42)[index * 2 + 1] = channel.contact;
  });

  const contacts = [
    { name: "TEST GROUP A", id: 1001, type: 4 },
    { name: "TEST GROUP B", id: 1002, type: 4 },
    { name: "TEST PRIVATE", id: 16776399, type: 3 },
  ];
  contacts.forEach((contact, index) => {
    const offset = index * 0x18;
    const block = blocks.get(0x44);
    name(block, offset + 2, 16, contact.name);
    put24(block, offset + 0x13, contact.id);
    block[offset + 0x16] = contact.type;
  });
  // The stock contact UI needs block 0x0B's counts, free-slot bitmap, and sorted indexes.
  const contactIndex = blocks.get(0x0B);
  put16(contactIndex, 0, contacts.length);
  put16(contactIndex, 2, contacts.filter(contact => contact.type === 4).length);
  contactIndex.fill(0xFF, 0x10, 0x20);
  const indexed = contacts.map((contact, index) => ({ ...contact, slot: index + 1 }));
  for (const contact of indexed) {
    const bit = contact.slot - 1;
    contactIndex[0x10 + (bit >> 3)] &= ~(1 << (bit & 7));
  }
  for (const [offset, ordered] of [
    [0x100, [...indexed].sort((a, b) => a.name < b.name ? -1 : a.name > b.name ? 1 : 0)],
    [0x740, [...indexed].sort((a, b) => a.id - b.id)],
  ]) {
    ordered.forEach((contact, index) => {
      contactIndex[offset + index * 2] = contact.slot;
      contactIndex[offset + index * 2 + 1] = contact.type << 4;
    });
  }

  const list = blocks.get(0x0F);
  list[0] = 1;
  list[0x10] = 1;
  name(list, 0x11, 11, "TEST RX");
  put24(list, 0x1C, 1001);
  put24(list, 0x1F, 1002);

  const zones = blocks.get(0x5C);
  zones[0] = 2;
  for (const [index, label, members] of [[0, "TEST ALL", [1, 2, 3]], [1, "TEST DIGITAL", [2, 3]]]) {
    const offset = 0x10 + index * 0x91;
    name(zones, offset, 16, label);
    zones[offset + 0x10] = members.length;
    members.forEach((member, position) => put16(zones, offset + 0x11 + position * 2, member));
  }

  const ids = blocks.get(0x67);
  ids[0] = 1;
  put24(ids, 0x10, 16776400);
  name(ids, 0x13, 13, "TEST RADIO");

  const image = new Uint8Array(0x1000000).fill(0xFF);
  let address = 0x1000;
  for (const [id, block] of blocks) {
    image.set(block, address);
    image[address + PAGE - 1] = id;
    address += PAGE;
  }
  return image;
}

export function validateFixture(image) {
  if (detectStock(image) !== "baofeng-dm32") throw new Error("Stock codeplug detection failed.");
  const records = readStock(image);
  if (records.channels.length !== 3 || records.contacts.length !== 3 || records.zones.length !== 2) {
    throw new Error("Synthetic codeplug lost expected records.");
  }
  const channelIds = new Set(records.channels.map(channel => channel.index));
  const contactIds = new Set(records.contacts.map(contact => contact.index));
  if (records.zones.some(zone => zone.a.some(index => !channelIds.has(index)))) {
    throw new Error("Synthetic zone has a dangling channel reference.");
  }
  if (records.channels.some(channel => channel.contact && !contactIds.has(channel.contact))) {
    throw new Error("Synthetic channel has a dangling contact reference.");
  }
  const pages = pageMap(image);
  const contactIndex = pages.get(0x0B);
  if (!contactIndex || (contactIndex[0] | contactIndex[1] << 8) !== records.contacts.length) {
    throw new Error("Synthetic contacts need a matching quick-access index.");
  }
  for (const offset of [0x100, 0x740]) {
    for (let index = 0; index < records.contacts.length; index++) {
      const slot = contactIndex[offset + index * 2];
      const contact = records.contacts.find(record => record.index === slot);
      if (!contact || contactIndex[offset + index * 2 + 1] !== (contact.type === "group" ? 0x40 : 0x30)) {
        throw new Error("Synthetic contact index has an invalid slot or call type.");
      }
    }
  }
  if (pages.has(2)) throw new Error("Synthetic fixture must not invent factory calibration.");
  return records;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const output = process.argv[2];
  if (!output) throw new Error("Usage: node tools/stock_fixture.mjs <new local datachip.bin>");
  const image = buildFixture();
  const records = validateFixture(image);
  await mkdir(dirname(output), { recursive: true });
  await writeFile(output, image, { flag: "wx" });
  console.log(JSON.stringify({
    output, synthetic: true, calibrationIncluded: false,
    channels: records.channels.map(channel => channel.name),
    contacts: records.contacts.map(contact => contact.name),
    zones: records.zones.map(zone => zone.name),
  }, null, 2));
  console.log("EMULATOR TEST DATA ONLY. No physical radio is accessed.");
}
