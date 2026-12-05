#!/usr/bin/env python3
"""Build a personalized EFI in a new folder. Never mounts or writes a disk."""
import argparse
import hashlib
import json
import plistlib
import shutil
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--supplement-from", required=True, type=Path,
                        help="Your legally obtained EFI folder, containing OC/")
    identity = parser.add_mutually_exclusive_group(required=True)
    identity.add_argument("--identity-from", type=Path, help="Your own config.plist")
    identity.add_argument("--identity-json", type=Path, help="Your GenSMBIOS values; ROM as 12 hex digits")
    parser.add_argument("--profile", choices=["install", "rescue"], default="install")
    parser.add_argument("--snapshot", choices=["2026-12-01", "2026-12-05"], default="2026-12-01")
    args = parser.parse_args()
    output = args.output.expanduser().resolve()
    if output.exists():
        parser.error("Output already exists; choose a new folder.")
    if output == ROOT or ROOT in output.parents and output.parts[len(ROOT.parts)] != "build":
        parser.error("Inside this repository, output must be under build/.")
    if args.snapshot == "2026-12-05" and args.profile != "rescue":
        parser.error("The current graphics repair is a one-shot trial. Only the rescue profile can be generated automatically.")
    template = ROOT / ("EFI" if args.snapshot == "2026-12-01" else "snapshots/2026-12-05/EFI")
    manifest_name = "efi-files.json" if args.snapshot == "2026-12-01" else "efi-files-2026-12-05.json"
    manifest = json.loads((ROOT / "manifests" / manifest_name).read_text())
    source = args.supplement_from.expanduser().resolve()
    if not (source / "OC").is_dir() and (source / "EFI/OC").is_dir():
        source /= "EFI"
    missing = []
    files = []
    for record in manifest["files"]:
        relative = Path(record["path"])
        original = (source if record["supplied_by_user"] else template) / relative
        if not original.is_file() or digest(original) != record["sha256"]:
            missing.append(str(relative))
        else:
            files.append((original, relative))
    if missing:
        parser.error("Missing or different files (no EFI was produced):\n" + "\n".join(missing)
                     + "\nSee docs/COMPONENTS.md. Do not substitute untested binaries.")
    if args.identity_from:
        values = plistlib.loads(args.identity_from.expanduser().read_bytes())["PlatformInfo"]["Generic"]
    else:
        values = json.loads(args.identity_json.expanduser().read_text())
        try:
            values["ROM"] = bytes.fromhex(values["ROM"])
        except (KeyError, ValueError, TypeError):
            parser.error("ROM must contain exactly 12 hex digits.")
    try:
        serial, mlb = values["SystemSerialNumber"], values["MLB"]
        system_uuid = str(uuid.UUID(values["SystemUUID"]))
        rom = values["ROM"]
        if not (isinstance(serial, str) and 10 <= len(serial) <= 13
                and isinstance(mlb, str) and len(mlb) == 17
                and uuid.UUID(system_uuid).int and isinstance(rom, bytes)
                and len(rom) == 6 and any(rom)):
            raise ValueError()
    except (ValueError, KeyError, TypeError, AttributeError):
        parser.error("Incomplete SMBIOS identity. Use your own MacBookPro16,1 GenSMBIOS values.")
    config = plistlib.loads((template / "OC/config.plist").read_bytes())
    generic = config["PlatformInfo"]["Generic"]
    generic.update(SystemSerialNumber=serial, MLB=mlb, SystemUUID=system_uuid.upper(), ROM=rom)
    if args.profile == "rescue":
        config["Misc"]["Boot"]["ShowPicker"] = True
        for kext in config["Kernel"]["Add"]:
            if kext["BundlePath"] == "PhxBringup.kext":
                kext["Enabled"] = False
        guid = "7C436110-AB2A-4BBB-A880-FE41995C9F82"
        config["NVRAM"]["Add"].setdefault(guid, {}).pop("phxfb-boot", None)
        delete = config["NVRAM"]["Delete"].setdefault(guid, [])
        if "phxfb-boot" not in delete:
            delete.append("phxfb-boot")
    output.mkdir(parents=True, mode=0o700)
    for original, relative in files:
        destination = output / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(original, destination)
    destination = output / "OC/config.plist"
    destination.write_bytes(plistlib.dumps(config, sort_keys=False))
    destination.chmod(0o600)
    print(f"EFI prepared: {output} (profile: {args.profile})")
    print("The generated config contains your private identity. Keep it out of GitHub.")
    print("No disk was mounted, formatted, or modified.")


if __name__ == "__main__":
    main()
