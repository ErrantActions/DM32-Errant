// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { test } from "node:test";
import assert from "node:assert/strict";
import { RadioModel } from "./model.js";

test("channel selection changes the active receiver only; zone membership stays coherent", () => {
  const radio = new RadioModel();
  radio.open("channels");
  radio.selectChannel("dmr-b");
  assert.deepEqual(radio.slots, { A: "fm", B: "dmr-b" });
  radio.open("zones");
  radio.selectZone("digital");
  assert.deepEqual(radio.slots, { A: "dmr-a", B: "dmr-b" });
  assert.throws(() => radio.selectChannel("fm"), /not in the selected zone/);
});

test("Back restores menu selection instead of resetting the user's position", () => {
  const radio = new RadioModel();
  radio.open("apps");
  radio.screen.focus = 4;
  radio.open("tools");
  radio.back();
  assert.equal(radio.screen.name, "apps");
  assert.equal(radio.screen.focus, 4);
});

test("editing a saved draft does not mutate it until Save; discard preserves the original", () => {
  const radio = new RadioModel();
  radio.startMessage("group-a");
  radio.updateMessage("Original");
  const draft = radio.saveDraft();
  radio.startMessage("", draft.id);
  radio.updateMessage("Changed");
  assert.equal(radio.drafts[0].text, "Original");
  assert.equal(radio.dirtyMessage, true);
  radio.discardMessage();
  assert.equal(radio.drafts[0].text, "Original");
});

test("simulated sends validate inputs, update outbox, and remove only the sent draft", () => {
  const radio = new RadioModel();
  radio.startMessage();
  assert.throws(() => radio.simulateSend(), /Write a message/);
  radio.updateMessage("Hello");
  assert.throws(() => radio.simulateSend(), /recipient/);
  radio.open("recipients");
  radio.setRecipient("group-a");
  const draft = radio.saveDraft();
  radio.startMessage("", draft.id);
  const sent = radio.simulateSend();
  assert.equal(sent.status, "Simulated only");
  assert.equal(radio.outbox.length, 1);
  assert.equal(radio.drafts.length, 0);
});

test("overlong messages are rejected without changing the existing text", () => {
  const radio = new RadioModel();
  radio.startMessage();
  radio.updateMessage("Keep this");
  assert.throws(() => radio.updateMessage("x".repeat(129)), /128 characters/);
  assert.equal(radio.compose.text, "Keep this");
});
