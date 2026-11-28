// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildFixture, validateFixture } from "../tools/stock_fixture.mjs";
import { pageMap } from "../tools/vendor/radiofoundry/stock_baofeng.js";

test("synthetic stock data decodes FM/DMR channels, contacts, and zone membership", () => {
  const records = validateFixture(buildFixture());
  assert.deepEqual(records.channels.map(channel => [channel.name, channel.mode, channel.rxHz, channel.contact]), [
    ["TEST FM", "fm", 145500000, 0],
    ["TEST DMR A", "dmr", 433500000, 1],
    ["TEST DMR B", "dmr", 433525000, 2],
  ]);
  assert.deepEqual(records.zones.map(zone => zone.a), [[1, 2, 3], [2, 3]]);
  assert.deepEqual(records.contacts.map(contact => contact.type), ["group", "group", "private"]);
});

test("dangling zone references are rejected", () => {
  const image = buildFixture();
  pageMap(image).get(0x5C)[0x21] = 99;
  assert.throws(() => validateFixture(image), /dangling channel reference/);
});

test("fixture contains no calibration page and no invented device calibration", () => {
  const image = buildFixture();
  assert.equal(pageMap(image).has(2), false);
  const firstUnusedPage = 0x8000;
  assert.ok(image.subarray(firstUnusedPage).every(value => value === 0xFF));
});

test("contact-list indexes cannot be omitted or point at nonexistent records", () => {
  const missing = buildFixture();
  missing[0x1FFF] = 0xFF;
  assert.throws(() => validateFixture(missing), /quick-access index/);
  const invalid = buildFixture();
  pageMap(invalid).get(0x0B)[0x100] = 99;
  assert.throws(() => validateFixture(invalid), /invalid slot or call type/);
});
