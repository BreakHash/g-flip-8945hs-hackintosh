#!/usr/bin/env python3
"""Assemble the pinned nullarc release and the verified G-FLIP overlay offline or online."""
import argparse
import hashlib
import json
import os
import shutil
import stat
import tempfile
import urllib.request
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def extract_checked(archive, target):
    """Preserve the Vulkan loader's symlinks; reject paths escaping the archive."""
    links = []
    with zipfile.ZipFile(archive) as zf:
        for member in zf.infolist():
            rel = PurePosixPath(member.filename)
            if rel.is_absolute() or ".." in rel.parts:
                raise ValueError("Unsafe archive path")
            path = target.joinpath(*rel.parts)
            mode = member.external_attr >> 16
            if stat.S_ISLNK(mode):
                link = zf.read(member).decode()
                if Path(link).is_absolute() or not (path.parent / link).resolve().is_relative_to(target):
                    raise ValueError("Unsafe archive symlink")
                links.append((path, link))
            elif member.is_dir():
                path.mkdir(parents=True, exist_ok=True)
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                with path.open("wb") as handle:
                    handle.write(zf.read(member))
                path.chmod((mode & 0o777) or 0o644)
    for path, link in links:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.symlink_to(link)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream-zip", type=Path, help="Use an already downloaded zip; no network")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.expanduser().resolve()
    if output.exists():
        parser.error("Output already exists; choose a new folder.")
    lock = json.loads((ROOT / "manifests/runtime-lock.json").read_text())
    for record in lock["overlay"]:
        if digest(ROOT / "runtime-overlay" / record["path"]) != record["sha256"]:
            parser.error("Overlay checksum mismatch: " + record["path"])
    with tempfile.TemporaryDirectory(prefix="gflip-runtime-") as temporary:
        temporary = Path(temporary).resolve()
        archive = args.upstream_zip.expanduser().resolve() if args.upstream_zip else temporary / "upstream.zip"
        if not args.upstream_zip:
            request = urllib.request.Request(lock["upstream"]["url"], headers={"User-Agent": "G-FLIP-archive/1"})
            print("Downloading pinned upstream v0.4.0-alpha (not latest)...", flush=True)
            with urllib.request.urlopen(request, timeout=60) as response, archive.open("wb") as handle:
                shutil.copyfileobj(response, handle)
        if digest(archive) != lock["upstream"]["sha256"]:
            parser.error("Upstream ZIP checksum mismatch; stopped before extraction.")
        unpack = temporary / "unpacked"
        unpack.mkdir()
        extract_checked(archive, unpack)
        candidates = [p.parent for p in unpack.rglob("install.sh") if (p.parent / "PhxGPU").is_dir()]
        if len(candidates) != 1:
            parser.error("Unexpected upstream package layout.")
        base = candidates[0]
        output.mkdir(parents=True)
        for name in ["PhxGPU", "Library", "gpu", "LICENSES"]:
            shutil.copytree(base / name, output / name, symlinks=True)
        for name in ["LICENSE", "THIRD_PARTY_NOTICES.md", "uninstall.sh"]:
            shutil.copy2(base / name, output / name)
        for record in lock["overlay"]:
            destination = output / record["path"]
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / "runtime-overlay" / record["path"], destination)
        # The upstream installer only checks this kernel; it does not install it.
        kernel = ROOT / "EFI/OC/Kexts/PhxBringup.kext"
        shutil.copytree(kernel, output / "EFI/OC/Kexts/PhxBringup.kext")
        installer = (base / "install.sh").read_text()
        installer = installer.replace("phxboot.sh full.sh bringup5.sh kinst.sh; do",
                                      "phxboot.sh full.sh bringup5.sh kinst.sh display-layout-guard.py; do")
        (output / "install.sh").write_text(installer)
        (output / "install.sh").chmod(0o755)
        entries = []
        for path in sorted(output.rglob("*")):
            if path.is_symlink():
                entries.append({"path": str(path.relative_to(output)), "link": os.readlink(path)})
            elif path.is_file():
                entries.append({"path": str(path.relative_to(output)), "sha256": digest(path)})
        (output / "manifest.json").write_text(json.dumps({"snapshot": lock["snapshot"], "files": entries}, indent=2) + "\n")
    print(f"Runtime prepared: {output}")
    print("Only a new output folder was written. No system installation or GPU initialization was run.")


if __name__ == "__main__":
    main()
