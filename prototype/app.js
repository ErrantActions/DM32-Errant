// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { RadioModel, channels, zones, contacts } from "./model.js";

let radio = new RadioModel();
let catalog = null;
let catalogError = "";
let scenario = "quiet";
let largeText = false;
let dialog = null;
let actions = [];
let toastTimer;
const content = document.querySelector("#screen-content");
const lcd = document.querySelector("#lcd");
const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");
const titles = {
  home: ["Radio", "radio"], apps: ["Your radio", "radio"], channels: ["Channels", "channels"],
  zones: ["Zones", "zone"], contacts: ["Contacts", "people"], contact: ["Contact", "people"],
  messages: ["Messages", "message"], compose: ["New message", "edit"], recipients: ["Send to", "people"],
  drafts: ["Drafts", "edit"], outbox: ["Outbox", "send"], inbox: ["Inbox", "message"],
  scan: ["Scan", "scan"], tools: ["Tools", "tools"], settings: ["Settings", "settings"],
  display: ["Display", "display"], channelInfo: ["Channel details", "channels"],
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
const go = (name, data) => { radio.open(name, data); render(); };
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

function row(label, subtitle, glyph, action, value = "", extra = "") {
  const index = actions.push(action) - 1;
  return `<button class="list-item ${radio.screen.focus === index ? "selected" : ""} ${extra}" data-select="${index}" aria-label="${escape(label)}">
    ${icon(glyph)}<span class="item-copy"><strong>${escape(label)}</strong>${subtitle ? `<small>${escape(subtitle)}</small>` : ""}</span>
    ${value ? `<span class="item-value">${escape(value)}</span>` : icon("chevron")}</button>`;
}

function tile(label, subtitle, glyph, color, action) {
  const index = actions.push(action) - 1;
  return `<button class="app-tile ${radio.screen.focus === index ? "selected" : ""}" style="--tile-color:${color}" data-select="${index}" aria-label="${escape(label)}">${icon(glyph)}<span>${escape(label)}</span><small>${escape(subtitle)}</small></button>`;
}

function empty(glyph, title, text) {
  return `<div class="empty-state">${icon(glyph)}<h3>${escape(title)}</h3><p>${escape(text)}</p></div>`;
}

function homeView() {
  const active = radio.activeChannel;
  const other = radio.active === "A" ? "B" : "A";
  const standby = channels.find(channel => channel.id === radio.slots[other]);
  actions.push(() => go("channels"), () => { radio.active = other; render(); }, () => go("zones"));
  const receiving = scenario === "receive";
  const activity = receiving ? "Demo RX / TEST GROUP A" : radio.scan ? "Scanning preview / 3 channels" : "Demo idle / low power";
  return `<div class="home-layout">
    <button class="hero-channel ${radio.screen.focus === 0 ? "selected" : ""}" data-select="0" aria-label="Choose active channel">
      <span class="hero-top">RECEIVER ${radio.active} / ACTIVE <span class="mode-tag ${active.mode === "DMR" ? "dmr" : ""}">${active.mode}</span></span>
      <div class="frequency">${active.frequency}</div>
      <span class="channel-name">${active.name}<small>${active.mode === "DMR" ? active.detail : "SIMPLEX"}</small></span>
    </button>
    ${radio.dual ? `<button class="standby-channel ${radio.screen.focus === 1 ? "selected" : ""}" data-select="1" aria-label="Switch active receiver">
      <span class="slot-letter">${other}</span><span><div class="standby-frequency">${standby.frequency}</div><div class="standby-caption">${standby.name} / standby</div></span>
      <span class="mode-tag ${standby.mode === "DMR" ? "dmr" : ""}">${standby.mode}</span></button>` : `<div class="activity-bar">Single-receiver view / ${other} hidden</div>`}
    <button class="zone-pill ${radio.screen.focus === 2 ? "selected" : ""}" data-select="2" aria-label="Choose zone">${icon("zone")}<span>${radio.currentZone.name}</span>${icon("chevron")}</button>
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
        ${row("Write message", "Compose without transmitting", "message", () => { radio.startMessage(contact.id); render(); })}
        ${row("Stock contact actions", "Mapped controls / reference only", "book", () => openCatalogGroup(contact.type === "Private" ? "private-actions" : "group-actions"))}`;
    }
    case "messages": return `<div class="item-list">
      ${row("Compose message", "Choose a recipient & write", "edit", () => { radio.startMessage(); render(); })}
      ${row("Inbox", "One synthetic preview message", "message", () => go("inbox"), "1")}
      ${row("Drafts", "Saved safely until you're ready", "edit", () => go("drafts"), String(radio.drafts.length))}
      ${row("Outbox", "Simulated sends only", "send", () => go("outbox"), String(radio.outbox.length))}
    </div>`;
    case "inbox": return `<div class="info-card"><div class="section-heading">SYNTHETIC MESSAGE / 10:24</div><h3>TEST GROUP A</h3><p>This is the new radio interface preview. No radio is connected.</p></div>
      ${row("Reply in prototype", "Open a new message", "edit", () => { radio.startMessage("group-a"); render(); })}`;
    case "drafts": return radio.drafts.length ? `<div class="item-list">${radio.drafts.map(draft => row(
      draft.text.slice(0, 24), contactName(draft.recipient), "edit", () => { radio.startMessage("", draft.id); render(); })).join("")}</div>` :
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
      ${row("Active channel", radio.activeChannel.detail, "channels", () => go("channelInfo"))}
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
    case "channelInfo": return `<div class="info-card"><h3>${radio.activeChannel.name}</h3>${[
      ["Frequency", `${radio.activeChannel.frequency} MHz`], ["Mode", radio.activeChannel.mode],
      ["Channel", radio.activeChannel.detail], ["Receiver", radio.active], ["Power", "Low (demo)"],
    ].map(([label, value]) => `<div class="info-pair"><span>${label}</span><strong>${value}</strong></div>`).join("")}</div>
      ${row("Mapped channel settings", "Reference only / no firmware edit", "book", () => openCatalogGroup(radio.activeChannel.mode === "FM" ? "fm-channel" : "channel"))}`;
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
  actions.push(() => go("recipients"), () => document.querySelector("#message-text").focus(),
    () => { radio.saveDraft(); render(true); notify("Draft saved in prototype memory"); },
    () => { radio.simulateSend(); render(true); notify("Simulated only / no message transmitted"); });
  return `<button class="list-item recipient-button ${radio.screen.focus === 0 ? "selected" : ""}" data-select="0" aria-label="Choose recipient">${icon("people")}<span class="item-copy"><strong>${escape(contactName(radio.compose.recipient))}</strong></span>${icon("chevron")}</button>
    <label class="composer-label" for="message-text">MESSAGE <span id="remaining">${128 - radio.compose.text.length} left</span></label>
    <textarea class="composer-text" id="message-text" data-select="1" maxlength="128" placeholder="Write your message..." aria-label="Message text">${escape(radio.compose.text)}</textarea>
    <div class="compose-actions"><button data-select="2" aria-label="Save draft" ${radio.compose.text.trim() ? "" : "disabled"}>Save draft</button><button data-select="3" aria-label="Simulate send" ${radio.compose.text.trim() && radio.compose.recipient ? "" : "disabled"}>Simulate send</button></div>
    <div class="activity-bar">Local prototype / no RF transmission</div>`;
}

function openCatalogGroup(id) {
  if (!catalog) { notify(catalogError || "Feature library is still loading.", true); return; }
  if (!catalog.groups.some(group => group.id === id)) throw new Error(`Mapped group ${id} is missing.`);
  go("catalogGroup", { groupId: id });
}

function render(reverse = false) {
  actions = [];
  const [title, glyph] = titles[radio.screen.name];
  const actualTitle = radio.screen.name === "catalogGroup" ? groupNames[radio.screen.groupId] || radio.screen.groupId : title;
  document.querySelector("#status-strip").innerHTML = `${icon("signal")}<span>DEMO</span><span class="status-activity">${scenario === "receive" ? "RX" : radio.scan ? "SCAN" : ""}</span><span class="status-right">20:36 ${icon("battery")}85%</span>`;
  document.querySelector("#screen-heading").innerHTML = `${icon(glyph)}<h2>${escape(actualTitle)}</h2><span class="count">${radio.active}</span>`;
  content.innerHTML = screenView();
  content.getAnimations().forEach(animation => animation.cancel());
  if (radio.motion && !reducedMotion.matches) {
    content.animate([
      { opacity: 0.6, transform: `translateX(${reverse ? -6 : 8}px)` },
      { opacity: 1, transform: "translateX(0)" },
    ], { duration: 150, easing: "ease-out" });
  }
  document.body.classList.toggle("no-motion", !radio.motion);
  lcd.classList.toggle("large-text", largeText);
  document.querySelector("#motion-toggle").checked = radio.motion;
  document.querySelector("#softkeys").innerHTML = `<button id="soft-back" aria-label="${radio.screen.name === "home" ? "Open apps" : "Navigate back"}">${icon(radio.screen.name === "home" ? "radio" : "back")}${radio.screen.name === "home" ? "Apps" : "Back"}</button><button id="soft-select" aria-label="Select focused item" ${actions.length ? "" : "disabled"}>${actions.length ? radio.screen.name === "compose" ? "Select" : "Open" : "View only"}${icon("chevron")}</button>`;
  document.querySelector("#soft-back").onclick = () => radio.screen.name === "home" ? requestApps() : requestBack();
  document.querySelector("#soft-select").onclick = selectFocused;
  content.querySelectorAll("[data-select]").forEach(button => {
    button.onclick = () => invoke(() => {
      radio.screen.focus = Number(button.dataset.select);
      actions[radio.screen.focus]();
    });
  });
  const editor = document.querySelector("#message-text");
  if (editor) editor.addEventListener("input", () => invoke(() => {
    radio.updateMessage(editor.value);
    document.querySelector("#remaining").textContent = `${128 - editor.value.length} left`;
    content.querySelector('[data-select="2"]').disabled = !editor.value.trim();
    content.querySelector('[data-select="3"]').disabled = !editor.value.trim() || !radio.compose.recipient;
  }));
  renderDialog();
  updateInspector();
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
  overlay.innerHTML = `<div class="modal" role="dialog" aria-modal="true" aria-label="Unsaved message"><h3>Keep this message?</h3><p>Your edits aren't saved. Choose what happens next.</p>
    <button data-dialog="keep" class="${dialog.focus === 0 ? "selected" : ""}">Keep editing</button>
    <button data-dialog="save" class="${dialog.focus === 1 ? "selected" : ""}" ${radio.compose.text.trim() ? "" : "disabled"}>Save draft</button>
    <button data-dialog="discard" class="danger ${dialog.focus === 2 ? "selected" : ""}">Discard edits</button></div>`;
  overlay.querySelectorAll("[data-dialog]").forEach(button => { button.onclick = () => resolveDialog(button.dataset.dialog); });
  overlay.querySelectorAll("button")[dialog.focus].focus();
}

function resolveDialog(choice) {
  invoke(() => {
    const destination = dialog.destination;
    if (choice === "keep") { dialog = null; renderDialog(); return; }
    if (choice === "save") radio.saveDraft();
    else radio.discardMessage();
    dialog = null;
    if (destination === "apps") { radio.home(); radio.open("apps"); }
    if (destination === "home") radio.home();
    render(true);
    if (choice === "save") notify("Draft saved in prototype memory");
  });
}

function leaveCompose(destination) {
  if (radio.screen.name !== "compose") return false;
  if (radio.dirtyMessage) { dialog = { focus: 0, destination }; renderDialog(); return true; }
  radio.discardMessage();
  return false;
}

function requestBack() {
  if (dialog) { dialog = null; renderDialog(); return; }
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
  radio.home();
  radio.open("apps");
  render();
}

function selectFocused() {
  if (dialog) { resolveDialog(["keep", "save", "discard"][dialog.focus]); return; }
  if (radio.screen.name === "home") { requestApps(); return; }
  invoke(() => {
    if (!actions[radio.screen.focus]) { notify("This screen is view-only."); return; }
    actions[radio.screen.focus]();
  });
}

function moveFocus(delta) {
  if (dialog) {
    do { dialog.focus = (dialog.focus + delta + 3) % 3; }
    while (dialog.focus === 1 && !radio.compose.text.trim());
    renderDialog();
    return;
  }
  if (radio.screen.name === "home") {
    const list = radio.availableChannels;
    const index = list.findIndex(channel => channel.id === radio.slots[radio.active]);
    radio.slots[radio.active] = list[(index + delta + list.length) % list.length].id;
    render();
    return;
  }
  if (!actions.length) return;
  radio.screen.focus = (radio.screen.focus + delta + actions.length) % actions.length;
  content.querySelectorAll("[data-select]").forEach(button => {
    button.classList.toggle("selected", Number(button.dataset.select) === radio.screen.focus);
  });
  content.querySelector(`[data-select="${radio.screen.focus}"]`)?.scrollIntoView({ block: "nearest" });
}

function hardware(key) {
  if (key === "back") requestBack();
  else if (key === "apps") requestApps();
  else if (key === "ok") selectFocused();
  else moveFocus((key === "up" ? -1 : 1) * (radio.screen.name === "apps" ? 2 : 1));
}

document.querySelectorAll("[data-hardware]").forEach(button => { button.onclick = () => hardware(button.dataset.hardware); });
document.addEventListener("keydown", event => {
  if (event.repeat) return;
  const editing = event.target instanceof HTMLInputElement || event.target instanceof HTMLTextAreaElement;
  if (event.key === "Escape") { event.preventDefault(); requestBack(); return; }
  if (editing && !dialog) return;
  if (dialog && event.key === "Tab") {
    event.preventDefault();
    moveFocus(event.shiftKey ? -1 : 1);
    return;
  }
  const key = { Enter: "ok", ArrowUp: "up", ArrowDown: "down", m: "apps", M: "apps" }[event.key];
  if (key) { event.preventDefault(); hardware(key); }
  else if (event.key === "ArrowLeft" || event.key === "ArrowRight") {
    event.preventDefault();
    if (radio.screen.name === "home") { radio.active = radio.active === "A" ? "B" : "A"; render(); }
    else moveFocus(event.key === "ArrowLeft" ? -1 : 1);
  } else if ((event.key === "a" || event.key === "A") && radio.screen.name === "home") {
    radio.active = radio.active === "A" ? "B" : "A"; render();
  }
});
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
  radio = new RadioModel(); dialog = null; scenario = "quiet"; largeText = false;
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
