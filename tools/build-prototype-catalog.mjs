// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import { readFile, writeFile } from "node:fs/promises";

const source = new URL("../docs/ui-routes.json", import.meta.url);
const output = new URL("../prototype/catalog.json", import.meta.url);
const map = JSON.parse(await readFile(source, "utf8"));
const groups = map.groups.map(({ id, mode, items }) => ({ id, mode, items }));
const count = groups.reduce((total, group) => total + group.items.length, 0);
if (count !== map.routes.length) throw new Error("Mapped feature counts do not agree.");
await writeFile(output, JSON.stringify({ firmware: map.firmware, count, groups }, null, 2) + "\n");
console.log(`Prototype catalog: ${count} mapped routes across ${groups.length} groups.`);
