# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
from io import BytesIO
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
from urllib.error import HTTPError

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from map_stock import Radio


class MapStockTests(unittest.TestCase):
    def test_repaint_response_is_retried_before_accepting_a_stable_png(self) -> None:
        png = b"\x89PNG\r\n\x1a\n" + bytes(8) + bytes.fromhex("000002d0000003c0")
        repaint = HTTPError("http://localhost/screen.png", 503, "repaint", {}, None)
        with patch("map_stock.urlopen", side_effect=[repaint, BytesIO(png), BytesIO(png)]), \
                patch("map_stock.time.sleep"):
            self.assertEqual(Radio("http://localhost").screen(), png)

    def test_wrong_frame_dimensions_are_rejected(self) -> None:
        png = b"\x89PNG\r\n\x1a\n" + bytes(16)
        with patch("map_stock.urlopen", return_value=BytesIO(png)):
            with self.assertRaisesRegex(ValueError, "full 720x960"):
                Radio("http://localhost").screen()

    def test_non_repaint_http_errors_are_not_hidden(self) -> None:
        failure = HTTPError("http://localhost/screen.png", 500, "failure", {}, None)
        with patch("map_stock.urlopen", side_effect=failure):
            with self.assertRaises(HTTPError):
                Radio("http://localhost").screen()


if __name__ == "__main__":
    unittest.main()
