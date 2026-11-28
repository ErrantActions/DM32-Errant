# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Build a labeled contact sheet from local stock UI reference PNGs."""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--columns", type=int, default=4)
    args = parser.parse_args()
    if args.columns < 1:
        parser.error("--columns must be positive.")
    paths = sorted(args.directory.glob("*.png"))
    if not paths:
        parser.error("No reference PNGs found.")
    sheet = Image.new("RGB", (240 * args.columns, 350 * ((len(paths) + args.columns - 1) // args.columns)), "#26313b")
    draw = ImageDraw.Draw(sheet)
    for index, path in enumerate(paths):
        x, y = index % args.columns * 240, index // args.columns * 350
        with Image.open(path) as image:
            sheet.paste(image.resize((240, 320), Image.Resampling.NEAREST), (x, y + 30))
        draw.text((x + 4, y + 7), path.stem[:36], fill="white")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(args.out)
    print(f"{len(paths)} labeled screens: {args.out}")


if __name__ == "__main__":
    main()
