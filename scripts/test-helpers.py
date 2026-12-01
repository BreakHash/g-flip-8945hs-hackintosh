#!/usr/bin/env python3
"""Offline failure-path tests; no machine identity fixtures or system writes."""
import importlib.util
import stat
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("prepare_runtime", ROOT / "scripts/prepare-runtime.py")
runtime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runtime)


class PreparationSafety(unittest.TestCase):
    def test_archive_traversal_is_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d).resolve()
            archive, output = base / "bad.zip", base / "output"
            output.mkdir()
            with zipfile.ZipFile(archive, "w") as z:
                z.writestr("../escaped", "unexpected")
            with self.assertRaises(ValueError):
                runtime.extract_checked(archive, output)
            self.assertFalse((base / "escaped").exists())

    def test_symlink_escape_is_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d).resolve()
            archive, output = base / "bad.zip", base / "output"
            output.mkdir()
            link = zipfile.ZipInfo("loader")
            link.create_system = 3
            link.external_attr = (stat.S_IFLNK | 0o777) << 16
            with zipfile.ZipFile(archive, "w") as z:
                z.writestr(link, "../outside")
            with self.assertRaises(ValueError):
                runtime.extract_checked(archive, output)

    def test_vulkan_style_symlink_preserves_binary(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d).resolve()
            archive, output = base / "good.zip", base / "output"
            output.mkdir()
            link = zipfile.ZipInfo("lib/libvulkan.1.dylib")
            link.create_system = 3
            link.external_attr = (stat.S_IFLNK | 0o777) << 16
            with zipfile.ZipFile(archive, "w") as z:
                z.writestr("lib/libvulkan.1.4.dylib", b"binary-loader")
                z.writestr(link, "libvulkan.1.4.dylib")
            runtime.extract_checked(archive, output)
            self.assertTrue((output / "lib/libvulkan.1.dylib").is_symlink())
            self.assertEqual((output / "lib/libvulkan.1.dylib").read_bytes(), b"binary-loader")

    def test_incomplete_efi_never_produces_partial_output(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            source = base / "missing"
            source.mkdir()
            output = base / "EFI-output"
            result = subprocess.run([sys.executable, str(ROOT / "scripts/prepare-efi.py"),
                                     "--supplement-from", str(source), "--identity-json", str(base / "identity.json"),
                                     "--output", str(output)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Missing or different files", result.stderr)
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)
