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
kernel_spec = importlib.util.spec_from_file_location("check_baseline_kernel", ROOT / "scripts/check-baseline-kernel.py")
kernel = importlib.util.module_from_spec(kernel_spec)
kernel_spec.loader.exec_module(kernel)


class PreparationSafety(unittest.TestCase):
    def test_same_build_different_kernel_uuid_is_rejected(self):
        loaded = "95 0 org.drip.PhxBringup (1.0.0) B67FEDBD-85AA-32EE-95A4-8C11DE7922D5"
        self.assertFalse(kernel.kernel_matches(loaded, "2C66EF1B-CD6C-31DC-9307-478FC067A122"))

    def test_matching_kernel_uuid_is_admitted(self):
        expected = "2C66EF1B-CD6C-31DC-9307-478FC067A122"
        self.assertTrue(kernel.kernel_matches("95 0 org.drip.PhxBringup (1.0.0) " + expected.lower(), expected))

    def test_uuid_on_unrelated_driver_is_not_admitted(self):
        expected = "2C66EF1B-CD6C-31DC-9307-478FC067A122"
        self.assertFalse(kernel.kernel_matches("62 0 com.overlorddev.RyzenHV " + expected, expected))

    def test_current_trial_cannot_generate_auto_install_profile(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            output = base / "EFI-current"
            result = subprocess.run([sys.executable, str(ROOT / "scripts/prepare-efi.py"),
                                     "--snapshot", "2026-12-05", "--profile", "install",
                                     "--supplement-from", str(base), "--identity-json", str(base / "identity.json"),
                                     "--output", str(output)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("one-shot trial", result.stderr)
            self.assertFalse(output.exists())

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
