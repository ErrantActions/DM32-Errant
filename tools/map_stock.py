# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Capture a menu group's children, verifying every Back returns to its parent."""

import argparse
import hashlib
import json
from pathlib import Path
import time
from urllib.error import HTTPError
from urllib.request import Request, urlopen


class Radio:
    def __init__(self, url: str) -> None:
        self.url = url.rstrip("/")

    def status(self) -> dict:
        with urlopen(self.url + "/status", timeout=5) as response:
            return json.load(response)

    def reset(self) -> None:
        with urlopen(Request(self.url + "/reset", data=b"", method="POST"), timeout=5):
            pass
        time.sleep(4)
        self.screen()

    def key(self, key: str) -> None:
        status = self.status()
        if not status["running"] or status["pending_key_reads"]:
            raise RuntimeError("Radio is not ready for another key.")
        request = Request(self.url + "/key", data=json.dumps({"key": key}).encode(),
                          headers={"Content-Type": "application/json"}, method="POST")
        with urlopen(request, timeout=5):
            pass
        deadline = time.monotonic() + 30
        while self.status()["pending_key_reads"]:
            if time.monotonic() > deadline:
                raise TimeoutError(f"Radio did not finish {key}.")
            time.sleep(0.1)
        time.sleep(2)
        self.screen()

    def screen(self) -> bytes:
        previous = b""
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            try:
                with urlopen(self.url + "/screen.png", timeout=5) as response:
                    data = response.read()
            except HTTPError as error:
                if error.code != 503:
                    raise
                time.sleep(0.25)
                continue
            if not data.startswith(b"\x89PNG\r\n\x1a\n") or data[16:24] != bytes.fromhex("000002d0000003c0"):
                raise ValueError("Expected the full 720x960 LCD PNG.")
            if data == previous:
                return data
            previous = data
            time.sleep(0.6)
        raise TimeoutError("LCD did not settle.")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--url", default="http://127.0.0.1:8765")
    args = parser.parse_args()
    plan = json.loads(args.plan.read_text(encoding="utf-8"))
    if isinstance(plan, dict):
        plan = plan["groups"]
    base = Path(__file__).resolve().parents[1]
    if args.out.exists():
        parser.error("Use a new output directory; captures are never overwritten.")
    args.out.mkdir(parents=True)
    radio = Radio(args.url)
    results = []
    for group in plan:
        radio.reset()
        if group.get("mode", "dmr") == "dmr":
            radio.key("Down")
        for key in group["enter"]:
            radio.key(key)
        parent = radio.screen()
        reference = Path(group["reference"])
        if not reference.is_absolute():
            reference = base / reference
        if parent != reference.read_bytes():
            raise RuntimeError(f"{group['id']} entry did not match its observed menu; stopped before visiting children.")
        (args.out / f"{group['id']}-menu.png").write_bytes(parent)
        for index, label in enumerate(group["items"]):
            before = radio.screen()
            radio.key("Ok")
            image = radio.screen()
            filename = f"{group['id']}-{index + 1:02}.png"
            (args.out / filename).write_bytes(image)
            transitioned = image != before
            if transitioned:
                radio.key("Back")
                after = radio.screen()
                returned = before == after
            else:
                after = image
                returned = True
            results.append({
                "group": group["id"], "item": label, "index": index + 1, "file": filename,
                "route": group["enter"] + ["Down"] * index + ["Ok"],
                "mode": group.get("mode", "dmr"),
                "back_verified": returned if transitioned else None,
                "screen_sha256": hashlib.sha256(image).hexdigest(),
                "transition_observed": transitioned,
            })
            (args.out / "map.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
            print(f"{group['id']}/{label}: captured, parent return={returned}", flush=True)
            if not returned:
                (args.out / f"{group['id']}-{index + 1:02}-before.png").write_bytes(before)
                (args.out / f"{group['id']}-{index + 1:02}-after.png").write_bytes(after)
                radio.reset()
                if group.get("mode", "dmr") == "dmr":
                    radio.key("Down")
                for key in group["enter"]:
                    radio.key(key)
                if radio.screen() != parent:
                    raise RuntimeError(f"Reset did not restore {group['id']}; stopped to avoid route drift.")
                for _ in range(index):
                    radio.key("Down")
            if index + 1 < len(group["items"]):
                radio.key("Down")
    radio.reset()
    print(f"Verified {len(results)} leaf routes.", flush=True)


if __name__ == "__main__":
    main()
