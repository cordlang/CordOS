"""Host tests for the F9 serial reader, no virtual machine required."""
from pathlib import Path
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import desktop_fps as meter


class Telemetry(unittest.TestCase):
    def stream(self, *chunks):
        path = MagicMock()
        stream = path.open.return_value.__enter__.return_value
        stream.read.side_effect = chunks
        return path, stream

    def test_cancelled_split_and_complete(self):
        path, stream = self.stream(
            b"bench: dark begin\r\nbench: cancelled\nbench: 60 presented\nbench: lig",
            b"ht begin\r\n",
            b"bench: 60 presented\r\n",
        )
        with patch.object(meter.time, "monotonic_ns", side_effect=[1, 2, 2000000002]):
            result = list(meter.measure(path, 1, 5))
        stream.seek.assert_called_once_with(0, 2)
        self.assertEqual(result, [dict(theme="light", frames=60, seconds=2, fps=30)])

    def test_buffered(self):
        path, _ = self.stream(b"bench: dark begin\nbench: 60 presented\n")
        with self.assertRaises(RuntimeError):
            list(meter.measure(path, 1, 5))

    def test_timeout(self):
        path, _ = self.stream(b"")
        with patch.object(meter.time, "monotonic", side_effect=[0, 6]):
            with self.assertRaises(TimeoutError):
                list(meter.measure(path, 1, 5))


if __name__ == "__main__":
    unittest.main()
