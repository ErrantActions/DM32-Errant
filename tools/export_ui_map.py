# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Export observed route metadata and a local screenshot gallery from mapping runs."""

import argparse
import hashlib
import html
import json
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runs", nargs="+", type=Path)
    parser.add_argument("--metadata", type=Path, required=True)
    parser.add_argument("--gallery", type=Path, required=True)
    parser.add_argument("--firmware", type=Path, required=True, help="The updater used for the capture runs.")
    parser.add_argument("--fixture", type=Path, required=True, help="The immutable data-chip input used for the runs.")
    args = parser.parse_args()
    base = Path(__file__).resolve().parents[1]
    records: dict[tuple[str, int], dict] = {}
    groups: dict[str, dict] = {}
    for run in args.runs:
        for record in json.loads((run / "map.json").read_text(encoding="utf-8")):
            image = run / record["file"]
            if not image.is_file():
                parser.error(f"Missing reference image: {image}")
            record["capture"] = str(image.resolve().relative_to(base)).replace("\\", "/")
            record["mode"] = record.get("mode", "dmr")
            record["cold_boot_route"] = (["Down"] if record["mode"] == "dmr" else []) + record["route"]
            record.setdefault("transition_observed", None)
            if record["transition_observed"] is False:
                record["back_verified"] = None
            records[(record["group"], record["index"])] = record
            if record["index"] == 1:
                parent = run / f"{record['group']}-menu.png"
                if not parent.is_file():
                    parser.error(f"Missing parent-menu reference: {parent}")
                groups[record["group"]] = {
                    "id": record["group"], "mode": record["mode"], "enter": record["route"][:-1],
                    "reference": parent.resolve().relative_to(base).as_posix(), "items": [],
                }
    ordered = sorted(records.values(), key=lambda record: (record["group"], record["index"]))
    for record in ordered:
        groups[record["group"]]["items"].append(record["item"])
    payload = {
        "firmware": "DM32.01.L01.048",
        "fixture": "synthetic-datachip-v2",
        "firmware_sha256": hashlib.sha256(args.firmware.read_bytes()).hexdigest(),
        "fixture_sha256": hashlib.sha256(args.fixture.read_bytes()).hexdigest(),
        "scope": "Observed FM/DMR menu and widget baseline; hardware-dependent states are not certified.",
        "routes": ordered,
        "groups": sorted(groups.values(), key=lambda group: group["id"]),
    }
    args.metadata.parent.mkdir(parents=True, exist_ok=True)
    args.metadata.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    cards = []
    for record in ordered:
        image = base / record["capture"]
        relative = image.relative_to(args.gallery.parent).as_posix()
        caption = html.escape(f"{record['group']} / {record['index']}. {record['item']}")
        result = ("Back restores identical parent pixels" if record["back_verified"] is True else
                  "Back result differs; cold reset used" if record["back_verified"] is False else
                  "No screen transition observed")
        cards.append(f'<figure><a href="{html.escape(relative)}"><img loading="lazy" src="{html.escape(relative)}" '
                     f'alt="{caption}"></a><figcaption>{caption}<br>{html.escape(result)}</figcaption></figure>')
    page = (
        '<!doctype html><html lang="en"><meta charset="utf-8"><title>Stock UI reference atlas</title>'
        '<style>body{background:#17212b;color:white;font:16px system-ui;margin:24px}'
        'main{display:flex;flex-wrap:wrap;gap:18px}figure{margin:0;width:240px}'
        'img{width:240px;height:320px;image-rendering:pixelated}figcaption{padding:8px 0;font-size:13px}</style>'
        f'<h1>Stock UI reference atlas</h1><p>{len(ordered)} observed routes. '
        'Click a screen for its full-resolution PNG. This is a stock reference, not the redesign.</p><main>'
        + "".join(cards) + "</main></html>"
    )
    args.gallery.write_text(page, encoding="utf-8")
    print(f"Exported {len(ordered)} observed routes and their screenshot gallery.")


if __name__ == "__main__":
    main()
