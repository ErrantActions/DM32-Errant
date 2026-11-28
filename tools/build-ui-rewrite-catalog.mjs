// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { readFile, writeFile } from "node:fs/promises";

const map = JSON.parse(await readFile(new URL("../docs/ui-routes.json", import.meta.url), "utf8"));
const expected = new Map(map.groups.flatMap(group => group.items.map((item, offset) =>
  [`${group.id}:${offset + 1}`, { item, mode: group.mode }])));
const seen = new Set();
const rows = map.routes.map((route, offset) => {
  const key = `${route.group}:${route.index}`;
  const entry = expected.get(key);
  if (!entry || entry.item !== route.item || entry.mode !== route.mode || seen.has(key)) {
    throw new Error(`Invalid or duplicate mapped route: ${key}`);
  }
  if (![route.group, route.item].every(text => /^[\x20-\x7e]+$/.test(text))) {
    throw new Error(`Native route needs an explicit text encoding: ${key}`);
  }
  seen.add(key);
  return `    {${offset + 1}, ${JSON.stringify(route.group)}, ${JSON.stringify(route.item)}, ${route.mode === "dmr" ? "UI_ROUTE_DMR" : "UI_ROUTE_FM"}},`;
});
if (seen.size !== expected.size || seen.size !== 168) throw new Error("The complete 168-route inventory does not match.");
const content = `/* Generated from docs/ui-routes.json; SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */\n${rows.join("\n")}\n`;
const output = new URL("../firmware/ui/rewrite/ui_routes.inc", import.meta.url);
if (process.argv.includes("--check")) {
  if (await readFile(output, "utf8") !== content) throw new Error("Native rewrite catalog is stale.");
} else {
  await writeFile(output, content);
}
console.log(`Native rewrite inventory: ${seen.size} routes; no backend functionality is implied.`);
