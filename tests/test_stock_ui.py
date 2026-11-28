# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
from pathlib import Path
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from stock_ui import Qmp


class QmpTests(unittest.TestCase):
    def test_async_events_do_not_replace_the_command_reply(self) -> None:
        stream = MagicMock()
        stream.readline.side_effect = [
            b'{"QMP": {}}\n', b'{"return": {}}\n',
            b'{"event": "STOP"}\n', b'{"return": {"status": "running"}}\n',
        ]
        connection = MagicMock()
        connection.makefile.return_value = stream
        with patch("stock_ui.socket.socket", return_value=connection):
            control = Qmp(Path("control.sock"))
            self.assertEqual(control.execute("query-status"), {"status": "running"})
            control.close()

    def test_qemu_errors_are_reported_to_the_caller(self) -> None:
        stream = MagicMock()
        stream.readline.side_effect = [
            b'{"QMP": {}}\n', b'{"return": {}}\n',
            b'{"error": {"desc": "invalid property"}}\n',
        ]
        connection = MagicMock()
        connection.makefile.return_value = stream
        with patch("stock_ui.socket.socket", return_value=connection):
            control = Qmp(Path("control.sock"))
            with self.assertRaisesRegex(RuntimeError, "invalid property"):
                control.execute("qom-set", {"property": "unknown"})
            control.close()


if __name__ == "__main__":
    unittest.main()
