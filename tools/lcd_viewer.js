const screen = document.querySelector("#screen");
const message = document.querySelector("#message");
let busy = false;
async function press(key) {
  if (busy) { message.textContent = "Wait for the previous key."; return; }
  busy = true;
  try {
    const response = await fetch("/key", {
      method:"POST", headers:{"Content-Type":"application/json"}, body:JSON.stringify({key})
    });
    if (!response.ok) throw new Error(await response.text());
    message.textContent = `Sent ${key}`;
  } catch (error) { busy = false; message.textContent = `Key failed: ${error.message}`; }
}
document.querySelectorAll("[data-key]").forEach(button => button.addEventListener("click", () => press(button.dataset.key)));
document.querySelector("#reset").addEventListener("click", async () => {
  if (!confirm("Restart the emulator from its original test fixture? Unsaved guest edits will be discarded.")) return;
  try {
    const response = await fetch("/reset", {method:"POST"});
    if (!response.ok) throw new Error(await response.text());
    message.textContent = "Cold reset complete; waiting for firmware boot.";
  } catch (error) { message.textContent = `Reset failed: ${error.message}`; }
});
document.addEventListener("keydown", event => {
  if (event.repeat) return;
  const keys = {Enter:"Ok",Escape:"Back",ArrowUp:"Up",ArrowDown:"Down",ArrowLeft:"P1",ArrowRight:"P2",m:"Menu",M:"Menu"};
  const key = keys[event.key] ?? (/^[0-9*#]$/.test(event.key) ? event.key : null);
  if (key) { event.preventDefault(); press(key); }
});
screen.onload = () => { if (message.textContent === "Waiting for the LCD...") message.textContent = "LCD ready."; };
screen.onerror = () => { message.textContent = "LCD unavailable; check the emulator terminal and guest log."; };
setInterval(async () => {
  screen.src = `/screen.png?t=${Date.now()}`;
  try {
    const response = await fetch("/status");
    if (!response.ok) throw new Error(await response.text());
    const status = await response.json();
    busy = status.pending_key_reads > 0 || status.native_busy === true;
    document.querySelectorAll("[data-key]").forEach(button => { button.disabled = busy; });
    if (status.native_busy) message.textContent = status.native_ready ? "Processing firmware navigation..." : "Booting native firmware...";
    else if (status.native_ready && /^(Booting native firmware|Processing firmware navigation)/.test(message.textContent)) message.textContent = "Firmware ready.";
    else if (!status.running) message.textContent = `Guest is ${status.status}.`;
  } catch (error) { message.textContent = `Emulator status failed: ${error.message}`; }
}, 750);
screen.src = "/screen.png";
