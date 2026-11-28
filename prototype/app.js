// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { RadioModel, KeypadEditor, zones, contacts } from "./model.js";

let radio = new RadioModel();
let catalog = null;
let catalogError = "";
let scenario = "quiet";
let largeText = false;
let dialog = null;
let actions = [];
let toastTimer;
let touchInspection = false;
let textEditing = false;
let keypad = null;
let keypadOwner = null;
let keypadTimer;
let channelField = null;
const content = document.querySelector("#screen-content");
const lcd = document.querySelector("#lcd");
const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");
const titles = {
  home: ["Radio", "radio"], apps: ["Your radio", "radio"], channels: ["Channels", "channels"],
  zones: ["Zones", "zone"], contacts: ["Contacts", "people"], contact: ["Contact", "people"],
  messages: ["Messages", "message"], compose: ["New message", "edit"], recipients: ["Send to", "people"],
  drafts: ["Drafts", "edit"], outbox: ["Outbox", "send"], inbox: ["Inbox", "message"],
  scan: ["Scan", "scan"], tools: ["Tools", "tools"], settings: ["Settings", "settings"],
  display: ["Display", "display"], channelSettings: ["Channel settings", "channels"],
  channelField: ["Edit channel", "edit"], channelChoice: ["Choose setting", "settings"],
  position: ["Position", "location"], catalog: ["Stock feature library", "book"],
  catalogGroup: ["Mapped controls", "book"], reference: ["Mapped feature", "info"],
  sentPreview: ["Message preview", "message"],
};
const groupNames = {
  alias: "Caller alias", "alias-tx": "Transmit alias", aprs: "APRS reporting", "auto-roam": "Automatic roaming",
  calllog: "Call history", channel: "Digital channel", "contact-detail": "Contact details",
  "delete-calls": "Call-history deletion", device: "Device information", display: "Display settings",
  draftbox: "Draft box", encrypt: "Digital privacy", "fm-channel": "Analog channel",
  gnss: "GNSS and position", "group-actions": "Group-contact actions", inbox: "Inbox",
  "key-lock": "Keypad lock", keys: "Key assignments", "new-channel": "Channel creation",
  other: "Radio functions", outbox: "Outbox", "private-actions": "Private-contact actions",
  roaming: "Roaming", scan: "Scanning", sms: "Messaging", talk: "Talk groups",
  time: "Date and time", "tone-types": "Tone selection", tones: "Receive / transmit tones",
  voice: "Audio and alerts", vox: "Voice activation", "zone-actions": "Zone actions", "zone-detail": "Zones",
};
const escape = value => String(value).replace(/[&<>"']/g, character => ({
  "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;",
})[character]);
const icon = name => `<svg class="icon" viewBox="0 0 24 24" aria-hidden="true"><use href="assets/icons.svg#${name}"></use></svg>`;
const go = (name, data) => { finishText(); radio.open(name, data); render(); };
const contactName = id => contacts.find(contact => contact.id === id)?.name || "Choose recipient";

function notify(message, error = false) {
  const toast = document.querySelector("#toast");
  clearTimeout(toastTimer);
  toast.textContent = message;
  toast.className = `visible${error ? " error" : ""}`;
  toastTimer = setTimeout(() => { toast.className = ""; }, 2600);
}

function invoke(action) {
  try { action(); }
  catch (error) { notify(error.message, true); }
}

function finishText() {
  clearTimeout(keypadTimer);
  keypad?.commit();
  textEditing = false;
}

function beginMessage(recipient = "", draftId = null) {
  finishText();
  radio.startMessage(recipient, draftId);
  keypad = new KeypadEditor(radio.compose.text);
  keypadOwner = radio.compose;
  render();
}

function openChannelSettings() {
  finishText();
  channelField = null;
  radio.openChannelSettings();
  render();
}

function openChannelField(field, label) {
  finishText();
  channelField = { field, label };
  keypad = new KeypadEditor(String(radio.channelDraft[field]), 800, field === "name" ? 16 : 9);
  keypadOwner = radio.channelDraft;
  if (field !== "name") keypad.mode = "123";
  radio.open("channelField");
  textEditing = true;
  render();
}

function saveChannelField() {
  radio.updateChannelField(channelField.field, keypad.text);
  finishText();
  channelField = null;
  radio.back();
}

function channelChoice(field, label, options) {
  go("channelChoice", { field, label, options });
}

function keypadInput(key) {
  if (!textEditing || (!radio.compose && radio.screen.name !== "channelField")) {
    if (/^[1-9]$/.test(key)) {
      if (radio.screen.name === "home") requestApps();
      const index = Number(key) - 1;
      const target = content.querySelector(`[data-select="${index}"]`);
      if (!target || target.disabled) { notify("That shortcut isn't available on this screen."); return; }
      moveFocus(index - radio.screen.focus);
    } else notify("* Delete and # case are used inside the text editor.");
    return;
  }
  invoke(() => {
    clearTimeout(keypadTimer);
    if (key === "*") keypad.erase();
    else if (key === "#" && channelField && channelField.field !== "name") {
      keypad.commit();
      keypad.insert(".");
    }
    else if (key === "#") keypad.cycleMode();
    else keypad.press(key, performance.now());
    if (radio.screen.name === "compose") radio.updateMessage(keypad.text);
    render(false, false);
    if (keypad.pending) {
      const owner = keypad;
      keypadTimer = setTimeout(() => {
        if (textEditing && keypad === owner) { keypad.commit(); render(false, false); }
      }, keypad.delay);
    }
  });
}

function row(label, subtitle, glyph, action, value = "", extra = "") {
  const index = actions.push(action) - 1;
  return `<button class="list-item ${radio.screen.focus === index ? "selected" : ""} ${extra}" data-select="${index}" aria-label="${escape(label)}">
    ${icon(glyph)}<span class="item-copy"><strong>${index < 9 ? `<span class="item-shortcut">${index + 1}</span>` : ""}${escape(label)}</strong>${subtitle ? `<small>${escape(subtitle)}</small>` : ""}</span>
    ${value ? `<span class="item-value">${escape(value)}</span>` : icon("chevron")}</button>`;
}

function tile(label, subtitle, glyph, color, action) {
  const index = actions.push(action) - 1;
  return `<button class="app-tile ${radio.screen.focus === index ? "selected" : ""}" style="--tile-color:${color}" data-select="${index}" aria-label="${escape(label)}"><span class="tile-shortcut">${index + 1}</span>${icon(glyph)}<span>${escape(label)}</span><small>${escape(subtitle)}</small></button>`;
}

function empty(glyph, title, text) {
  return `<div class="empty-state">${icon(glyph)}<h3>${escape(title)}</h3><p>${escape(text)}</p></div>`;
}

function homeView() {
  const active = radio.activeChannel;
  const other = radio.active === "A" ? "B" : "A";
  const standby = radio.channels.find(channel => channel.id === radio.slots[other]);
  actions.push(openChannelSettings, () => { radio.active = other; radio.screen.focus = 0; render(); }, () => go("zones"), requestApps);
  const receiving = scenario === "receive";
  const activity = receiving ? "Demo RX / TEST GROUP A" : radio.scan ? "Scanning preview / 3 channels" : "P1 selects A / P2 selects B";
  return `<div class="home-layout">
    <button class="hero-channel ${radio.screen.focus === 0 ? "selected" : ""}" data-select="0" aria-label="Active channel settings">
      <span class="hero-top">RECEIVER ${radio.active} / ACTIVE <span class="mode-tag ${active.mode === "DMR" ? "dmr" : ""}">${active.mode} / ${active.power[0]}</span></span>
      <div class="frequency">${active.frequency}</div>
      <span class="channel-name">${escape(active.name)}<small>${escape(active.detail)}</small></span>
    </button>
    ${radio.dual ? `<button class="standby-channel ${radio.screen.focus === 1 ? "selected" : ""}" data-select="1" aria-label="Switch active receiver">
      <span class="slot-letter">${other}</span><span><div class="standby-frequency">${standby.frequency}</div><div class="standby-caption">${escape(standby.name)} / standby</div></span>
      <span class="mode-tag ${standby.mode === "DMR" ? "dmr" : ""}">${standby.mode}</span></button>` : `<div class="activity-bar">Single-receiver view / ${other} hidden</div>`}
    <div class="home-shortcuts"><button class="zone-pill ${radio.screen.focus === 2 ? "selected" : ""}" data-select="2" aria-label="Choose zone">${icon("zone")}<span>${radio.currentZone.name}</span>${icon("chevron")}</button>
    <button class="zone-pill ${radio.screen.focus === 3 ? "selected" : ""}" data-select="3" aria-label="Open apps">${icon("radio")}Apps</button></div>
    <div class="activity-bar ${receiving ? "receiving" : radio.scan ? "scanning" : ""}"><span class="pulse-dot"></span>${activity}</div>
  </div>`;
}

function screenView() {
  const screen = radio.screen;
  switch (screen.name) {
    case "home": return homeView();
    case "apps": return `<div class="app-grid">
      ${tile("Channels", "Tune & organize", "channels", "#79e8ce", () => go("channels"))}
      ${tile("Contacts", "People & groups", "people", "#a7bbff", () => go("contacts"))}
      ${tile("Messages", "Read & compose", "message", "#ffc48e", () => go("messages"))}
      ${tile("Scan", "Explore the band", "scan", "#80d5f8", () => go("scan"))}
      ${tile("Tools", "Position & more", "tools", "#d4aaff", () => go("tools"))}
      ${tile("Settings", "Make it yours", "settings", "#b7cbc9", () => go("settings"))}
    </div>`;
    case "channels": return `<div class="section-heading">${radio.currentZone.name} / receiver ${radio.active}</div><div class="item-list">
      ${radio.availableChannels.map(channel => row(channel.name, `${channel.frequency} MHz / ${channel.mode}`, "channels",
        () => { radio.selectChannel(channel.id); render(); notify(`Receiver ${radio.active}: ${channel.name}`); },
        radio.slots[radio.active] === channel.id ? "Active" : "")).join("")}
      ${row("Change zone", "Choose a channel collection", "zone", () => go("zones"))}</div>`;
    case "zones": return `<div class="item-list">${zones.map(zone => row(zone.name, `${zone.channels.length} test channels`, "zone",
      () => { radio.selectZone(zone.id); render(true); notify("Zone selected / prototype only"); }, radio.zone === zone.id ? "Selected" : "")).join("")}</div>`;
    case "contacts":
    case "recipients": return `<div class="item-list">${contacts.map(contact => row(contact.name, `${contact.type} / ${contact.number}`, "people",
      () => screen.name === "recipients" ? (radio.setRecipient(contact.id), render(true)) : go("contact", { contactId: contact.id }))).join("")}</div>`;
    case "contact": {
      const contact = contacts.find(item => item.id === screen.contactId);
      return `<div class="info-card">${icon("people")}<h3>${contact.name}</h3><div class="info-pair"><span>Call type</span><strong>${contact.type}</strong></div><div class="info-pair"><span>DMR ID</span><strong>${contact.number}</strong></div></div>
        ${row("Write message", "Compose without transmitting", "message", () => beginMessage(contact.id))}
        ${row("Stock contact actions", "Mapped controls / reference only", "book", () => openCatalogGroup(contact.type === "Private" ? "private-actions" : "group-actions"))}`;
    }
    case "messages": return `<div class="item-list">
      ${row("Compose message", "Choose a recipient & write", "edit", () => beginMessage())}
      ${row("Inbox", "One synthetic preview message", "message", () => go("inbox"), "1")}
      ${row("Drafts", "Saved safely until you're ready", "edit", () => go("drafts"), String(radio.drafts.length))}
      ${row("Outbox", "Simulated sends only", "send", () => go("outbox"), String(radio.outbox.length))}
    </div>`;
    case "inbox": return `<div class="info-card"><div class="section-heading">SYNTHETIC MESSAGE / 10:24</div><h3>TEST GROUP A</h3><p>This is the new radio interface preview. No radio is connected.</p></div>
      ${row("Reply in prototype", "Open a new message", "edit", () => beginMessage("group-a"))}`;
    case "drafts": return radio.drafts.length ? `<div class="item-list">${radio.drafts.map(draft => row(
      draft.text.slice(0, 24), contactName(draft.recipient), "edit", () => beginMessage("", draft.id))).join("")}</div>` :
      empty("edit", "No drafts yet", "Write a message, then Save draft. Nothing will be transmitted.");
    case "outbox": return radio.outbox.length ? `<div class="item-list">${radio.outbox.map(sent => row(
      sent.text.slice(0, 24), `${contactName(sent.recipient)} / simulated`, "send",
      () => go("sentPreview", { sentId: sent.id }), "Demo")).join("")}</div>` :
      empty("send", "No simulated sends", "This prototype never transmits. Test a message from Compose.");
    case "sentPreview": {
      const sent = radio.outbox.find(item => item.id === screen.sentId);
      return `<div class="info-card">${icon("send")}<h3>Simulation only</h3><p>${escape(sent.text)}</p><div class="info-pair"><span>Recipient</span><strong>${contactName(sent.recipient)}</strong></div><p>Recorded in prototype memory. No RF or external message was sent.</p></div>`;
    }
    case "compose": return composeView();
    case "scan": return `<div class="info-card"><div class="section-heading">SCAN PREVIEW</div><h3>${radio.scan ? "Exploring your zone" : "Ready when you are"}</h3><p>${radio.currentZone.name} / ${radio.availableChannels.length} channels</p>
      <div class="scan-visual ${radio.scan ? "running" : ""}">${[15, 27, 39, 49, 36, 25, 13].map((height, index) => `<i style="--height:${height}px;--delay:${index * -.13}s"></i>`).join("")}</div><p>Visual simulation only. The active channel does not change.</p></div>
      ${row(radio.scan ? "Pause preview" : "Start preview", "No RF scanning is performed", radio.scan ? "pause" : "scan", () => { radio.scan = !radio.scan; render(); })}
      ${row("Scan controls", "Stock feature reference", "book", () => openCatalogGroup("scan"))}`;
    case "tools": return `<div class="item-list">
      ${row("Position", "GNSS preview / no live fix", "location", () => go("position"))}
      ${row("APRS", "Mapped reporting controls", "send", () => openCatalogGroup("aprs"))}
      ${row("Roaming", "Mapped roaming controls", "scan", () => openCatalogGroup("roaming"))}
      ${row("Stock feature library", "All 168 mapped routes", "book", () => go("catalog"))}
    </div>`;
    case "position": return `<div class="info-card">${icon("location")}<h3>No live position</h3><p>GNSS is not connected to this prototype. No location is requested from your browser.</p><div class="info-pair"><span>Fix</span><strong>Not simulated</strong></div><div class="info-pair"><span>Satellites</span><strong>--</strong></div></div>
      ${row("GNSS controls", "View the mapped feature list", "book", () => openCatalogGroup("gnss"))}`;
    case "settings": return `<div class="item-list">
      ${row("Display & motion", "Text, transitions & dual watch", "display", () => go("display"))}
      ${row("Active channel", radio.activeChannel.detail, "channels", openChannelSettings)}
      ${row("Audio & alerts", "Stock control reference", "radio", () => openCatalogGroup("voice"))}
      ${row("Key assignments", "Stock control reference", "channels", () => openCatalogGroup("keys"))}
      ${row("All stock settings", "Nothing hidden or discarded", "book", () => go("catalog"))}
    </div>`;
    case "display": return `<div class="item-list">
      ${row("Animations", "Respect system reduced motion", "display", () => { radio.motion = !radio.motion; render(); }, radio.motion ? "On" : "Reduced")}
      ${row("Text size", "Prototype readability preview", "edit", () => { largeText = !largeText; render(); }, largeText ? "Large" : "Standard")}
      ${row("Dual watch", "Show the standby receiver", "radio", () => { radio.dual = !radio.dual; render(); }, radio.dual ? "On" : "Off")}
      ${row("Stock display settings", "Mapped colors & controls", "book", () => openCatalogGroup("display"))}
    </div>`;
    case "channelSettings": {
      const draft = radio.channelDraft;
      return `<div class="section-heading">RECEIVER ${radio.active} / LOCAL DRAFT</div><div class="item-list channel-settings">
        ${row("Name", "", "edit", () => openChannelField("name", "Channel name"), draft.name)}
        ${row("Receive frequency", "MHz / prototype only", "channels", () => openChannelField("frequency", "Receive frequency"), draft.frequency)}
        ${row("Transmit frequency", "MHz / prototype only", "channels", () => openChannelField("txFrequency", "Transmit frequency"), draft.txFrequency)}
        ${row("Power", "", "radio", () => channelChoice("power", "Power", ["Low", "Mid", "High"]), draft.power)}
        ${row("Mode", "", "radio", () => channelChoice("mode", "Mode", ["FM", "DMR"]), draft.mode)}
        ${draft.mode === "DMR" ?
          row("Time slot", "", "clock", () => channelChoice("slot", "Time slot", [1, 2]), String(draft.slot)) +
          row("Color code", "", "settings", () => channelChoice("colorCode", "Color code", Array.from({ length: 16 }, (_, index) => index)), String(draft.colorCode)) :
          row("Bandwidth", "", "channels", () => channelChoice("bandwidth", "Bandwidth", ["Wide", "Narrow"]), draft.bandwidth)}
        ${row("Save changes", "Apply to prototype memory only", "check", () => { radio.saveChannelSettings(); render(true); notify("Channel saved / prototype only"); })}
        ${row("More stock settings", "Reference-only mapped controls", "book", () => openCatalogGroup(draft.mode === "FM" ? "fm-channel" : "channel"))}</div>`;
    }
    case "channelChoice": return `<div class="item-list">${screen.options.map(value =>
      row(String(value), "", "settings", () => { radio.updateChannelField(screen.field, value); radio.back(); render(true); },
        radio.channelDraft[screen.field] === value ? "Selected" : "")).join("")}</div>`;
    case "channelField": return `<div class="info-card"><h3>${escape(channelField.label)}</h3><p>OK accepts this field. Back cancels it.</p></div>
      <label class="composer-label" for="message-text">${channelField.field === "name" ? keypad.mode : "MHz / numeric"}<span>${keypad.limit - keypad.text.length} left</span></label>
      <textarea id="message-text" class="composer-text keypad-editing" readonly aria-label="Channel field value">${escape(keypad.text)}</textarea>
      <div class="activity-bar">* Delete / # ${channelField.field === "name" ? "case" : "decimal"} / P1-P2 cursor</div>`;
    case "catalog":
      if (catalogError) return empty("info", "Library unavailable", catalogError);
      if (!catalog) return empty("book", "Loading library", "Reading the local stock UI map.");
      return `<div class="section-heading">${catalog.count} ROUTES / REFERENCE ONLY</div><div class="item-list">${catalog.groups.map(group =>
        row(groupNames[group.id] || group.id, `${group.items.length} mapped controls / ${group.mode.toUpperCase()}`, "book",
          () => go("catalogGroup", { groupId: group.id }), "", "reference")).join("")}</div>`;
    case "catalogGroup": {
      const group = catalog.groups.find(item => item.id === screen.groupId);
      return `<div class="section-heading">REFERENCE / NOT IMPLEMENTED</div><div class="item-list">${group.items.map(item => row(
        item, "Stock UI mapping evidence", "info", () => go("reference", { feature: item, groupId: group.id }), "Planned", "reference")).join("")}</div>`;
    }
    case "reference": return `<div class="info-card">${icon("book")}<h3>${escape(screen.feature)}</h3><p>Mapped stock feature. Its redesigned control is not implemented in this prototype yet.</p><p>This library keeps the feature visible while we validate the new workflows.</p><span class="label-chip">REFERENCE ONLY / NO ACTION</span></div>`;
    default: throw new Error(`Unknown prototype screen: ${screen.name}`);
  }
}

function composeView() {
  if (keypadOwner !== radio.compose) {
    keypad = new KeypadEditor(radio.compose.text);
    keypadOwner = radio.compose;
    textEditing = false;
  }
  actions.push(() => go("recipients"), () => { textEditing = true; render(false, false); },
    () => { finishText(); radio.saveDraft(); render(true); notify("Draft saved in prototype memory"); },
    () => { finishText(); radio.simulateSend(); render(true); notify("Simulated only / no message transmitted"); });
  return `<button class="list-item recipient-button ${radio.screen.focus === 0 ? "selected" : ""}" data-select="0" aria-label="Choose recipient">${icon("people")}<span class="item-copy"><strong>${escape(contactName(radio.compose.recipient))}</strong></span>${icon("chevron")}</button>
    <label class="composer-label" for="message-text">${textEditing ? `EDIT / ${keypad.mode}` : "2 MESSAGE / OK to edit"} <span id="remaining">${128 - radio.compose.text.length} left</span></label>
    <textarea class="composer-text ${radio.screen.focus === 1 ? "selected" : ""} ${textEditing ? "keypad-editing" : ""}" id="message-text" data-select="1" readonly placeholder="Use 2-9 to enter letters..." aria-label="Message text">${escape(radio.compose.text)}</textarea>
    <div class="compose-actions"><button data-select="2" class="${radio.screen.focus === 2 ? "selected" : ""}" aria-label="Save draft" ${radio.compose.text.trim() ? "" : "disabled"}>3 Save draft</button><button data-select="3" class="${radio.screen.focus === 3 ? "selected" : ""}" aria-label="Simulate send" ${radio.compose.text.trim() && radio.compose.recipient ? "" : "disabled"}>4 Simulate send</button></div>
    <div class="activity-bar">${textEditing ? "* Delete / # case / P1-P2 cursor" : "Up/Down fields / OK selects"}</div>`;
}

function openCatalogGroup(id) {
  if (!catalog) { notify(catalogError || "Feature library is still loading.", true); return; }
  if (!catalog.groups.some(group => group.id === id)) throw new Error(`Mapped group ${id} is missing.`);
  go("catalogGroup", { groupId: id });
}

function render(reverse = false, animate = true) {
  actions = [];
  const [title, glyph] = titles[radio.screen.name];
  const actualTitle = radio.screen.name === "catalogGroup" ? groupNames[radio.screen.groupId] || radio.screen.groupId :
    radio.screen.name === "channelChoice" ? radio.screen.label : title;
  document.querySelector("#status-strip").innerHTML = `${icon("signal")}<span>DEMO</span><span class="status-activity">${scenario === "receive" ? "RX" : radio.scan ? "SCAN" : ""}</span><span class="status-right">20:36 ${icon("battery")}85%</span>`;
  document.querySelector("#screen-heading").innerHTML = `${icon(glyph)}<h2>${escape(actualTitle)}</h2><span class="count">${radio.active}</span>`;
  content.innerHTML = screenView();
  content.getAnimations().forEach(animation => animation.cancel());
  if (animate && radio.motion && !reducedMotion.matches) {
    content.animate([
      { opacity: 0.6, transform: `translateX(${reverse ? -6 : 8}px)` },
      { opacity: 1, transform: "translateX(0)" },
    ], { duration: 150, easing: "ease-out" });
  }
  document.body.classList.toggle("no-motion", !radio.motion);
  document.body.classList.toggle("touch-inspection", touchInspection);
  lcd.classList.toggle("large-text", largeText);
  document.querySelector("#motion-toggle").checked = radio.motion;
  const homeAction = ["OK Edit channel", "OK Activate", "OK Zone", "OK Apps"][radio.screen.focus];
  document.querySelector("#softkeys").innerHTML = `<span>${radio.screen.name === "home" ? homeAction : radio.screen.name === "channelField" ? "OK Accept" : textEditing ? "OK Done" : actions.length ? "OK Select" : "View only"}</span><span>Back / hold Home</span>`;
  content.querySelectorAll("[data-select]").forEach(button => {
    button.tabIndex = touchInspection ? 0 : -1;
    button.onclick = () => invoke(() => {
      if (!touchInspection) return;
      radio.screen.focus = Number(button.dataset.select);
      actions[radio.screen.focus]();
    });
  });
  const editor = document.querySelector("#message-text");
  if (editor && textEditing && !dialog) {
    editor.focus({ preventScroll: true });
    editor.setSelectionRange(keypad.pending ? keypad.cursor - 1 : keypad.cursor, keypad.cursor);
  }
  renderDialog();
  if (!dialog) showFocus();
  updateInspector();
}

function showFocus() {
  const target = content.querySelector(`[data-select="${radio.screen.focus}"]`);
  if (!target) return;
  const top = target.offsetTop;
  const bottom = top + target.offsetHeight;
  if (top < content.scrollTop) content.scrollTop = top;
  else if (bottom > content.scrollTop + content.clientHeight) content.scrollTop = bottom - content.clientHeight;
}

function updateInspector() {
  document.querySelector("#inspector").innerHTML = [
    ["Screen", titles[radio.screen.name][0]],
    ["Active receiver", `${radio.active} / ${radio.activeChannel.mode}`],
    ["Zone", radio.currentZone.name], ["Drafts / simulated sends", `${radio.drafts.length} / ${radio.outbox.length}`],
  ].map(([label, value]) => `<div><dt>${escape(label)}</dt><dd>${escape(value)}</dd></div>`).join("");
}

function renderDialog() {
  const overlay = document.querySelector("#overlay");
  const wasOpen = overlay.childElementCount > 0;
  content.inert = Boolean(dialog);
  if (!dialog) {
    overlay.innerHTML = "";
    if (wasOpen) document.querySelector("#message-text")?.focus();
    return;
  }
  const channel = dialog.kind === "channel";
  overlay.innerHTML = `<div class="modal" role="dialog" aria-modal="true" aria-label="${channel ? "Unsaved channel settings" : "Unsaved message"}"><h3>${channel ? "Save channel changes?" : "Keep this message?"}</h3><p>Your edits aren't saved. Choose what happens next.</p>
    <button data-dialog="keep" class="${dialog.focus === 0 ? "selected" : ""}">Keep editing</button>
    <button data-dialog="save" class="${dialog.focus === 1 ? "selected" : ""}" ${dialogCanSave() ? "" : "disabled"}>${channel ? "Save changes" : "Save draft"}</button>
    <button data-dialog="discard" class="danger ${dialog.focus === 2 ? "selected" : ""}">Discard edits</button></div>`;
  overlay.querySelectorAll("[data-dialog]").forEach(button => {
    button.onclick = () => { if (touchInspection) resolveDialog(button.dataset.dialog); };
  });
  overlay.querySelectorAll("button")[dialog.focus].focus();
}

function resolveDialog(choice) {
  invoke(() => {
    const destination = dialog.destination;
    if (choice === "keep") {
      textEditing = dialog.resumeEditing;
      dialog = null;
      render(false, false);
      return;
    }
    finishText();
    const channel = dialog.kind === "channel";
    if (channel) {
      if (choice === "save" && radio.screen.name === "channelField") {
        radio.updateChannelField(channelField.field, keypad.text);
      }
      channelField = null;
      while (radio.screen.name !== "channelSettings" && radio.history.length) radio.back();
      if (radio.screen.name !== "channelSettings") throw new Error("Channel editor history was lost.");
      if (choice === "save") radio.saveChannelSettings();
      else radio.discardChannelSettings();
    } else if (choice === "save") radio.saveDraft();
    else radio.discardMessage();
    dialog = null;
    if (destination === "apps") { radio.home(); radio.open("apps"); }
    if (destination === "home") radio.home();
    render(true);
    if (choice === "save") notify(channel ? "Channel saved / prototype only" : "Draft saved in prototype memory");
  });
}

function dialogCanSave() {
  return dialog.kind === "channel" || Boolean(radio.compose.text.trim());
}

function leaveChannel(destination) {
  if (!radio.channelDraft) return false;
  const pending = radio.screen.name === "channelField" &&
    keypad.text !== String(radio.channelDraft[channelField.field]);
  const resumeEditing = textEditing;
  finishText();
  if (radio.dirtyChannel || pending) {
    dialog = { kind: "channel", focus: 0, destination, resumeEditing };
    renderDialog();
    return true;
  }
  channelField = null;
  while (radio.screen.name !== "channelSettings" && radio.history.length) radio.back();
  if (radio.screen.name !== "channelSettings") throw new Error("Channel editor history was lost.");
  radio.discardChannelSettings();
  return false;
}

function leaveCompose(destination) {
  if (radio.screen.name !== "compose") return false;
  const resumeEditing = textEditing;
  finishText();
  if (radio.dirtyMessage) { dialog = { kind: "message", focus: 0, destination, resumeEditing }; renderDialog(); return true; }
  radio.discardMessage();
  return false;
}

function requestBack() {
  if (dialog) { resolveDialog("keep"); return; }
  if (radio.screen.name === "channelField") {
    finishText();
    channelField = null;
    radio.back();
    render(true);
    return;
  }
  if (radio.screen.name === "channelSettings") {
    if (leaveChannel("back")) return;
    render(true);
    return;
  }
  if (radio.screen.name === "compose") {
    if (leaveCompose("back")) return;
    render(true);
    return;
  }
  radio.back();
  render(true);
}

function requestApps() {
  if (dialog || radio.screen.name === "apps") return;
  if (leaveCompose("apps")) return;
  if (leaveChannel("apps")) return;
  if (radio.screen.name !== "home") radio.home();
  radio.open("apps");
  render();
}

function requestHome() {
  if (dialog) return;
  if (leaveCompose("home")) return;
  if (leaveChannel("home")) return;
  finishText();
  radio.home();
  render(true);
}

function selectFocused() {
  if (dialog) { resolveDialog(["keep", "save", "discard"][dialog.focus]); return; }
  if (radio.screen.name === "channelField") { invoke(() => { saveChannelField(); render(true); }); return; }
  if (textEditing) { finishText(); render(false, false); return; }
  invoke(() => {
    if (!actions[radio.screen.focus]) { notify("This screen is view-only."); return; }
    actions[radio.screen.focus]();
  });
}

function moveFocus(delta) {
  if (dialog) {
    do { dialog.focus = (dialog.focus + delta + 3) % 3; }
    while (dialog.focus === 1 && !dialogCanSave());
    renderDialog();
    return;
  }
  if (radio.screen.name === "channelField") { notify("P1/P2 move the cursor. OK accepts; Back cancels."); return; }
  if (textEditing) finishText();
  if (!actions.length) return;
  do { radio.screen.focus = (radio.screen.focus + delta + actions.length) % actions.length; }
  while (!content.querySelector(`[data-select="${radio.screen.focus}"]`) ||
    content.querySelector(`[data-select="${radio.screen.focus}"]`).disabled);
  content.querySelectorAll("[data-select]").forEach(button => {
    button.classList.toggle("selected", Number(button.dataset.select) === radio.screen.focus);
  });
  showFocus();
  if (radio.screen.name === "compose" || radio.screen.name === "home") render(false, false);
}

function hardware(key) {
  if (/^[0-9*#]$/.test(key)) {
    if (dialog) {
      const index = Number(key) - 1;
      if (!Number.isInteger(index) || index < 0 || index > 2 || (index === 1 && !dialogCanSave())) {
        notify("Use Up/Down and OK for this confirmation.");
      } else { dialog.focus = index; renderDialog(); }
    } else keypadInput(key);
  }
  else if (key === "back") requestBack();
  else if (key === "home") requestHome();
  else if (key === "ok") selectFocused();
  else if (key === "left" || key === "right") {
    const delta = key === "left" ? -1 : 1;
    if (textEditing && !dialog) { keypad.move(delta); render(false, false); }
    else if (radio.screen.name === "home" && !dialog) {
      radio.active = key === "left" ? "A" : "B";
      radio.screen.focus = 0;
      render(false, false);
    } else moveFocus(delta);
  }
  else if (key === "encoder-up" || key === "encoder-down") {
    const delta = key === "encoder-up" ? -1 : 1;
    if (radio.screen.name === "home" && !dialog) {
      const list = radio.availableChannels;
      const index = list.findIndex(channel => channel.id === radio.slots[radio.active]);
      radio.slots[radio.active] = list[(index + delta + list.length) % list.length].id;
      render(false, false);
    } else moveFocus(delta);
  }
  else if (key === "up" || key === "down") moveFocus((key === "up" ? -1 : 1) * (radio.screen.name === "apps" ? 2 : 1));
  else if (key === "sk1" || key === "sk2") {
    if (radio.screen.name === "home") go(key === "sk1" ? "channels" : "scan");
    else notify("Prototype quick keys are available from Home.");
  }
  else if (key === "ptt") notify("PTT is RF-only. This prototype never transmits.");
  else throw new Error(`Unknown hardware key: ${key}`);
}

document.querySelectorAll("[data-hardware]").forEach(button => {
  if (button.dataset.hardware !== "back") {
    button.onclick = () => invoke(() => hardware(button.dataset.hardware));
    return;
  }
  let holdTimer;
  let held = false;
  let pressing = false;
  button.onpointerdown = event => {
    if (event.button !== 0) return;
    pressing = true;
    held = false;
    button.setPointerCapture(event.pointerId);
    holdTimer = setTimeout(() => { held = true; invoke(requestHome); }, 600);
  };
  button.onpointerup = () => {
    if (!pressing) return;
    pressing = false;
    clearTimeout(holdTimer);
    if (!held) invoke(requestBack);
  };
  button.onpointercancel = () => { pressing = false; clearTimeout(holdTimer); };
  button.onclick = event => { if (event.detail === 0) invoke(requestBack); };
  window.addEventListener("blur", () => { pressing = false; clearTimeout(holdTimer); });
});
document.addEventListener("keydown", event => {
  if (event.repeat || event.ctrlKey || event.altKey || event.metaKey) return;
  if (event.key === "Escape") { event.preventDefault(); requestBack(); return; }
  if (event.target instanceof HTMLInputElement && !dialog) return;
  if (dialog && event.key === "Tab") {
    event.preventDefault();
    moveFocus(event.shiftKey ? -1 : 1);
    return;
  }
  const key = {
    Enter: "ok", ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right",
    m: "ok", M: "ok", Home: "home", F1: "sk1", F2: "sk2", "[": "encoder-up", "]": "encoder-down", p: "ptt", P: "ptt",
    Backspace: "*", Delete: "*",
  }[event.key] || (/^[0-9*#]$/.test(event.key) ? event.key : null);
  if (key) { event.preventDefault(); invoke(() => hardware(key)); }
  else if ((event.key === "a" || event.key === "A") && radio.screen.name === "home") hardware("left");
  else if (textEditing && event.key.length === 1) {
    event.preventDefault();
    notify("Use 2-9 for letters, 0 for space, and # for case.");
  }
});
document.querySelector("#touch-toggle").onchange = event => { touchInspection = event.target.checked; render(false, false); };
document.querySelector("#motion-toggle").onchange = event => { radio.motion = event.target.checked; render(); };
reducedMotion.addEventListener("change", event => {
  if (event.matches) content.getAnimations().forEach(animation => animation.cancel());
});
document.querySelectorAll("[data-scenario]").forEach(button => {
  button.onclick = () => {
    scenario = button.dataset.scenario;
    radio.scan = scenario === "scan";
    document.querySelectorAll("[data-scenario]").forEach(item => item.classList.toggle("active", item === button));
    render();
  };
});
document.querySelector("#reset-prototype").onclick = () => {
  if (!confirm("Reset this prototype's channels, drafts, and simulated sends? The stock emulator is not affected.")) return;
  finishText();
  radio = new RadioModel(); dialog = null; scenario = "quiet"; largeText = false; keypad = null; keypadOwner = null; channelField = null;
  document.querySelectorAll("[data-scenario]").forEach(button => button.classList.toggle("active", button.dataset.scenario === "quiet"));
  render();
  notify("Prototype reset / stock unchanged");
};

render();
try {
  const response = await fetch("catalog.json");
  if (!response.ok) throw new Error(`Feature library returned HTTP ${response.status}.`);
  const loaded = await response.json();
  if (!Array.isArray(loaded.groups) || loaded.groups.reduce((sum, group) => sum + group.items.length, 0) !== loaded.count) {
    throw new Error("The feature library has inconsistent route counts.");
  }
  catalog = loaded;
  document.querySelector("#load-status").textContent = `${catalog.count} mapped routes available. Core workflows are interactive; other controls are reference-only.`;
} catch (error) {
  catalogError = error.message;
  document.querySelector("#load-status").textContent = `Feature library failed: ${error.message}`;
  notify("Feature library unavailable / check the preview server.", true);
}
if (radio.screen.name === "catalog") render();
