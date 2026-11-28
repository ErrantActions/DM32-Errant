# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import stock_image


def updater() -> bytes:
    header = bytearray(b"\xFF" * 0x100)
    header[:9] = b"BFUV32-V2"
    header[0xFD:] = b"END"
    app = bytearray(b"\xA5" * 0xD2000)
    app[:6] = bytes.fromhex("2c1101c02064")
    for offset, value in stock_image.BOOT_LITERALS.items():
        struct.pack_into("<I", app, offset, value)
    alpu_offset = 0xBD768 + 0x6C46 - 0xC000
    app[alpu_offset:alpu_offset + 4] = bytes.fromhex("20e90400")
    return bytes(header + app)


class StockImageTests(unittest.TestCase):
    def test_updater_loads_at_application_base_and_copies_initialized_ram(self) -> None:
        source = updater()
        flash, iram, sram = stock_image.prepare(source)
        self.assertEqual(flash[0xC000:0xDE000], source[0x100:])
        self.assertEqual(flash[:0xC000], b"\xFF" * 0xC000)
        self.assertEqual(iram[:0x1F098], flash[0xBD768:0xDC800])
        self.assertEqual(iram[0x1F098:], bytes(0x48000 - 0x1F098))
        self.assertEqual(sram[0x800:0x4BFC], flash[0x6FDC0:0x741BC])

    def test_missing_runtime_tail_is_rejected(self) -> None:
        with self.assertRaisesRegex(ValueError, "omits initialized RAM"):
            stock_image.prepare(updater()[:0xC0000])

    def test_other_boot_layout_is_rejected(self) -> None:
        source = bytearray(updater())
        struct.pack_into("<I", source, 0x100 + 0xD8, 0x030BFC20)
        with self.assertRaisesRegex(ValueError, "Unsupported boot layout"):
            stock_image.prepare(bytes(source))

    def test_raw_application_is_not_mistaken_for_vendor_updater(self) -> None:
        with self.assertRaisesRegex(ValueError, "BFUV32-V2"):
            stock_image.prepare(updater()[0x100:])

    def test_emulator_bypass_is_opt_in_and_reaches_the_initialized_ram_copy(self) -> None:
        original_flash, original_iram, _ = stock_image.prepare(updater())
        flash, iram, _ = stock_image.prepare(updater(), emulator_boot=True)
        self.assertEqual(original_iram[0x6C46:0x6C4A], bytes.fromhex("20e90400"))
        self.assertEqual(iram[0x6C46:0x6C4A], bytes.fromhex("00330033"))
        changes = [i for i, pair in enumerate(zip(original_flash, flash)) if pair[0] != pair[1]]
        self.assertEqual(changes, [0xB10D, *range(0xC43AE, 0xC43B2)])

    def test_emulator_bypass_refuses_an_unrecognized_branch(self) -> None:
        source = bytearray(updater())
        source[0x100 + 0xC43AE - 0xC000] ^= 1
        with self.assertRaisesRegex(ValueError, "branch bytes differ"):
            stock_image.prepare(bytes(source), emulator_boot=True)


if __name__ == "__main__":
    unittest.main()
