// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { test } from "node:test";
import assert from "node:assert/strict";
import { RadioModel, KeypadEditor } from "./model.js";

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

test("multi-tap cycles a key, commits on timeout, and respects cursor movement", () => {
  const editor = new KeypadEditor();
  editor.press("4", 0);
  editor.press("4", 100);
  assert.equal(editor.text, "h");
  editor.press("4", 1000);
  editor.press("4", 1100);
  editor.press("4", 1200);
  assert.equal(editor.text, "hi");
  editor.move(-1);
  editor.press("2", 1250);
  assert.equal(editor.text, "hai");
  editor.erase();
  assert.equal(editor.text, "hi");
});

test("case and numeric modes work without a desktop keyboard", () => {
  const editor = new KeypadEditor();
  editor.cycleMode();
  editor.press("2", 0);
  editor.press("2", 100);
  assert.equal(editor.text, "B");
  editor.cycleMode();
  editor.press("2", 200);
  editor.press("2", 300);
  assert.equal(editor.text, "B22");
  editor.cycleMode();
  editor.press("0", 400);
  editor.press("0", 500);
  assert.equal(editor.text, "B22  ");
});

test("a full keypad message can still cycle its last character but rejects insertion", () => {
  const editor = new KeypadEditor("x".repeat(127));
  editor.press("2", 0);
  editor.press("2", 100);
  assert.equal(editor.text, "x".repeat(127) + "b");
  assert.throws(() => editor.press("3", 200), /Message full/);
  assert.equal(editor.text, "x".repeat(127) + "b");
  editor.erase();
  editor.press("3", 300);
  assert.equal(editor.text, "x".repeat(127) + "d");
});

test("channel settings are staged and saved only to the selected channel record", () => {
  const radio = new RadioModel();
  const other = { ...radio.channels[0] };
  radio.openChannelSettings();
  radio.updateChannelField("frequency", "433.55");
  radio.updateChannelField("power", "High");
  assert.equal(radio.activeChannel.frequency, "433.50000");
  assert.equal(radio.dirtyChannel, true);
  radio.saveChannelSettings();
  assert.equal(radio.activeChannel.frequency, "433.55000");
  assert.equal(radio.activeChannel.power, "High");
  assert.deepEqual(radio.channels[0], other);
  assert.equal(new RadioModel().activeChannel.frequency, "433.50000");
});

test("invalid channel edits and cancelled drafts leave the original channel unchanged", () => {
  const radio = new RadioModel();
  radio.openChannelSettings();
  assert.throws(() => radio.updateChannelField("frequency", "abc"), /Use MHz/);
  assert.equal(radio.channelDraft.frequency, "433.50000");
  assert.throws(() => radio.updateChannelField("id", "other"), /Unknown channel setting/);
  radio.updateChannelField("name", "MY CHANNEL");
  radio.discardChannelSettings();
  assert.equal(radio.activeChannel.name, "TEST DMR A");
  assert.equal(radio.screen.name, "home");
});
