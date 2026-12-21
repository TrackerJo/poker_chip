import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("retro_feed_export", ROOT / "tools/retro_feed.py")
exporter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(exporter)


class FeedTests(unittest.TestCase):
    def test_encoding_is_rgb565_little_endian_and_round(self):
        data = exporter.encode_frame(Image.new("RGB", (800, 400), "red"))
        self.assertEqual(struct.unpack("<4sHH", data[:8]), (b"RPF1", 240, 240))
        self.assertEqual(len(data), 8 + 240 * 240 * 2)
        self.assertEqual(data[8:10], b"\0\0")
        center = 8 + (120 * 240 + 120) * 2
        self.assertEqual(data[center:center + 2], b"\x00\xf8")

    def test_export_sanitizes_manifest_and_restricts_permissions(self):
        with tempfile.TemporaryDirectory() as folder:
            directory = Path(folder) / "feed"
            exporter.save_frames(directory, [(b"fixture", "@name\n\tother")])
            manifest = (directory / "feed.txt").read_text()
            self.assertEqual(len(manifest.splitlines()), 1)
            self.assertIn("\t@name other\n", manifest)
            filename = manifest.split("\t")[0]
            self.assertEqual((directory / filename).read_bytes(), b"fixture")
            self.assertEqual((directory / filename).stat().st_mode & 0o777, 0o600)

    def test_amoled_resolution(self):
        data = exporter.encode_frame(Image.new("RGB", (240, 240), "blue"), size=466)
        self.assertEqual(struct.unpack("<4sHH", data[:8]), (b"RPF1", 466, 466))
        self.assertEqual(len(data), 8 + 466 * 466 * 2)

    def test_empty_refresh_does_not_replace_working_feed(self):
        with tempfile.TemporaryDirectory() as folder:
            directory = Path(folder)
            manifest = directory / "feed.txt"
            manifest.write_text("previous feed")
            with self.assertRaisesRegex(RuntimeError, "No photos"):
                exporter.save_frames(directory, [])
            self.assertEqual(manifest.read_text(), "previous feed")


if __name__ == "__main__":
    unittest.main()
