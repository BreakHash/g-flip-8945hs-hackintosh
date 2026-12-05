#!/bin/bash
# Install only the archived graphics runtime. EFI and all disks remain user-managed.
set -euo pipefail
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
MODE=${1:---check}
PAYLOAD=${2:-"$SCRIPT_DIR/../build/runtime"}
case "$MODE" in --check|--apply) ;; *) echo "Usage: $0 --check|--apply /path/to/runtime"; exit 2;; esac
[ -f "$PAYLOAD/manifest.json" ] || { echo 'First run scripts/prepare-runtime.py.'; exit 1; }
/usr/bin/python3 - "$PAYLOAD" <<'PY'
import hashlib,json,os,sys
from pathlib import Path
base=Path(sys.argv[1]).resolve()
for f in json.loads((base/'manifest.json').read_text())['files']:
    p=base/f['path']
    if not p.resolve().is_relative_to(base): raise SystemExit('Payload path escapes its folder')
    if 'link' in f:
        ok=p.is_symlink() and os.readlink(p)==f['link']
    else:
        ok=p.is_file() and not p.is_symlink() and hashlib.sha256(p.read_bytes()).hexdigest()==f['sha256']
    if not ok: raise SystemExit('Payload checksum mismatch: '+f['path'])
print('Payload checksums and symlinks verified.')
PY
[ "$(uname -s)" = Darwin ] && [ "$(uname -m)" = x86_64 ] || { echo 'Requires Intel/AMD macOS.'; exit 1; }
[ "$(sw_vers -productVersion)" = 26.7.3 ] && [ "$(sw_vers -buildVersion)" = 25G342 ] || {
    echo 'Only macOS 26.7.3 (25G342) is archived as verified. Stop and revalidate other versions.'; exit 1;
}
/usr/bin/python3 "$SCRIPT_DIR/check-baseline-kernel.py"
REGISTRY=$(/usr/sbin/ioreg -r -c PhxBringup -l -w0)
case "$REGISTRY" in *'"phx-build" = 48'*) ;; *) echo 'Boot with the paired EFI build-48 PhxBringup first.'; exit 1;; esac
case "$REGISTRY" in *'"phx-vcn-port" = "4k-main-v1"'*) ;; *) echo 'Unexpected kernel port.'; exit 1;; esac
if [ "$MODE" = --check ]; then
    echo 'Archive and kernel version checks passed. System installation prerequisites will be checked by upstream install.sh.'
    echo 'Read docs/INSTALL.md before --apply. No system changes were made.'
    exit 0
fi
[ "$(id -u)" = 0 ] || { echo 'Run --apply with sudo.'; exit 1; }
# Do all upstream preflight checks before making a backup or replacing files.
/bin/bash "$PAYLOAD/install.sh" --check
BACKUP="/Library/Application Support/GFlipHackintoshBackups/$(date +%Y%m%d-%H%M%S)-$$"
mkdir -m 700 -p "$BACKUP"
for item in /Users/Shared/gpu /Library/Extensions/PhxAccel.kext /Library/GPUBundles \
    /System/Library/CoreServices/CoreTypes.bundle/Contents/Library/PhxGPU \
    /Library/LaunchDaemons/local.phxboot.plist /Library/KernelCollections/AuxiliaryKernelExtensions.kc; do
    if [ -e "$item" ]; then
        mkdir -p "$BACKUP$(dirname "$item")"
        /usr/bin/ditto "$item" "$BACKUP$item"
    fi
done
/usr/sbin/nvram -p > "$BACKUP/nvram-before.txt"
chmod -R go-rwx "$BACKUP"
echo "Backup saved privately: $BACKUP"
echo 'Installing app GPU support first; desktop activation is a separate manual step.'
/bin/bash "$PAYLOAD/install.sh"
touch /Users/Shared/gpu/phxboot-apps-only
echo 'Installed. Save your work and reboot manually. Follow docs/INSTALL.md for desktop activation.'
