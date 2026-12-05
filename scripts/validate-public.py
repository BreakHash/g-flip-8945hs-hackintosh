#!/usr/bin/env python3
"""Validate public files without touching EFI partitions or GPU state."""
import argparse
import base64
import hashlib
import json
import plistlib
import re
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIRECTORIES = {".github", "EFI", "docs", "evidence", "licenses", "manifests", "patches", "runtime-overlay", "scripts", "sources", "snapshots", "optional"}
FILES = {"README.md", "LICENSE", "THIRD_PARTY_NOTICES.md", ".gitignore"}
IGNORED = {".git", "build", "dist", ".cache", "__pycache__", ".DS_Store"}
PUBLIC_MANIFEST = ROOT / "manifests/public-files.json"


def public_files():
    for entry in sorted(ROOT.iterdir()):
        if entry.name in IGNORED:
            continue
        if entry.is_dir() and entry.name in DIRECTORIES:
            for path in sorted(entry.rglob("*")):
                if "__pycache__" in path.parts or path.suffix == ".pyc":
                    continue
                if path.is_file():
                    yield path
        elif entry.is_file() and entry.name in FILES:
            yield entry
        else:
            raise ValueError("Unexpected top-level publication path: " + entry.name)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def private_needles(path):
    # All extracted values remain in memory, never in reports or published files.
    config = plistlib.loads(path.read_bytes())
    needles = set()
    keys = {"SystemSerialNumber", "MLB", "SystemUUID", "ROM", "BoardSerialNumber", "ChassisSerialNumber"}

    def walk(value):
        if isinstance(value, dict):
            for key, item in value.items():
                if key in keys:
                    if isinstance(item, str) and len(item) >= 6:
                        for text in [item, item.upper(), item.lower()]:
                            needles.add(text.encode())
                    if isinstance(item, bytes) and len(item) >= 6 and any(item):
                        needles.update([item, item.hex().encode(), item.hex().upper().encode(), base64.b64encode(item)])
                walk(item)
        elif isinstance(value, list):
            for item in value:
                walk(item)

    walk(config)
    return needles


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write-manifest", action="store_true")
    parser.add_argument("--private-reference", type=Path, help="Optional private original config; values never printed")
    parser.add_argument("--archive", type=Path, help="Also verify a public release ZIP against these exact files")
    args = parser.parse_args()
    files = list(public_files())
    config = plistlib.loads((ROOT / "EFI/OC/config.plist").read_bytes())
    generic = config["PlatformInfo"]["Generic"]
    assert generic["SystemSerialNumber"] == generic["MLB"] == generic["SystemUUID"] == "", "SMBIOS identity is not blank"
    assert generic["ROM"] == bytes(6), "ROM is not cleared"
    assert generic["SystemProductName"] == "MacBookPro16,1"
    for path in files:
        if path.suffix == ".plist":
            plistlib.loads(path.read_bytes())
        assert not path.is_symlink(), "Unexpected symlink in publication"
        assert path.stat().st_size < 100 * 1024 * 1024, "File exceeds normal GitHub file limit"
        assert path.suffix not in {".kc", ".ips", ".spin", ".dmg", ".img"}, "Forbidden runtime/private artifact"
    supplied = 0
    for manifest_path in sorted((ROOT / "manifests").glob("efi-files*.json")):
        efi = json.loads(manifest_path.read_text())
        base = ROOT / efi.get("base", "EFI")
        current = plistlib.loads((base / "OC/config.plist").read_bytes())["PlatformInfo"]["Generic"]
        assert current["SystemSerialNumber"] == current["MLB"] == current["SystemUUID"] == ""
        assert current["ROM"] == bytes(6)
        for record in efi["files"]:
            path = base / record["path"]
            if record["supplied_by_user"]:
                assert not path.exists(), "User-supplied file unexpectedly entered public package"
                supplied += 1
            else:
                assert sha(path.read_bytes()) == record["sha256"], "EFI hash mismatch: " + record["path"]
    current_snapshot = json.loads((ROOT / "manifests/snapshot-2026-12-05.json").read_text())
    for record in current_snapshot["files"]:
        assert sha((ROOT / "snapshots/2026-12-05" / record["path"]).read_bytes()) == record["sha256"]
    assert not current_snapshot["automaticInstallationAllowed"]
    source_snapshot = json.loads((ROOT / "manifests/source-2026-12-05.json").read_text())
    for record in source_snapshot["files"]:
        assert sha((ROOT / record["path"]).read_bytes()) == record["sha256"], "Current source input changed"
        assert record["matchedFinalBuildInput"], "Source input was not matched to the installed build"
    lock = json.loads((ROOT / "manifests/runtime-lock.json").read_text())
    for record in lock["overlay"]:
        assert sha((ROOT / "runtime-overlay" / record["path"]).read_bytes()) == record["sha256"], "Overlay changed"
    patterns = [rb"gh[pousr]_[A-Za-z0-9]{30,}", rb"github_pat_[A-Za-z0-9_]{40,}", rb"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----"]
    needles = private_needles(args.private_reference) if args.private_reference else set()
    for path in files:
        data = path.read_bytes()
        assert not any(re.search(pattern, data) for pattern in patterns), "Credential pattern in " + str(path.relative_to(ROOT))
        assert not any(needle in data for needle in needles), "Private machine identifier in " + str(path.relative_to(ROOT))
    documents = [ROOT / "README.md", ROOT / "THIRD_PARTY_NOTICES.md", *sorted((ROOT / "docs").glob("*.md")),
                 *sorted((ROOT / "snapshots").rglob("*.md")), *sorted((ROOT / "optional").rglob("*.md"))]
    for document in documents:
        for target in re.findall(r"\[[^\]]*\]\(([^)]+)\)", document.read_text()):
            if re.match(r"[a-z]+://", target) or target.startswith("#"):
                continue
            target = target.split("#", 1)[0].strip("<>")
            assert (document.parent / target).exists(), f"Broken local link in {document.name}: {target}"
    records = [{"path": str(path.relative_to(ROOT)), "sha256": sha(path.read_bytes()), "size": path.stat().st_size}
               for path in files if path != PUBLIC_MANIFEST]
    date = json.loads((ROOT / "manifests/publication.json").read_text())["updated"]
    snapshot = {"snapshot": date, "files": records}
    if args.write_manifest:
        PUBLIC_MANIFEST.write_text(json.dumps(snapshot, ensure_ascii=False, indent=2) + "\n")
    else:
        assert json.loads(PUBLIC_MANIFEST.read_text()) == snapshot, "Public manifest is out of date; review changes before regenerating"
    if args.archive:
        expected = {"g-flip-8945hs-hackintosh/" + str(p.relative_to(ROOT)): p for p in public_files()}
        with zipfile.ZipFile(args.archive) as archive:
            actual = {i.filename for i in archive.infolist() if not i.is_dir()}
            assert actual == set(expected), "ZIP publication file set differs"
            for name, path in expected.items():
                assert sha(archive.read(name)) == sha(path.read_bytes()), "ZIP hash mismatch: " + name
    print(f"PASS: {len(list(public_files()))} public files; plists, hashes, privacy scan and document links checked.")
    print(f"Expected user-supplied EFI files across both snapshots: {supplied} (same three components per snapshot). No disk/GPU/system changes performed.")


if __name__ == "__main__":
    main()
