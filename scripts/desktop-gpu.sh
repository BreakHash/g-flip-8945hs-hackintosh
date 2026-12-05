#!/bin/bash
# Explicit enable/disable only; never reboots or restarts WindowServer.
set -euo pipefail
MODE=${1:---status}
G=/Users/Shared/gpu
case "$MODE" in
    --status)
        for flag in phxboot-off phxboot-m2 phxboot-apps-only; do
            if [ -e "$G/$flag" ]; then echo "$flag: present"; else echo "$flag: absent"; fi
        done
        /usr/sbin/sysctl debug.nvaccelfb debug.nvaccel_iop debug.phx_hang_kills 2>/dev/null || true
        exit 0;;
    --disable)
        [ "$(id -u)" = 0 ] || { echo 'Use sudo for --disable.'; exit 1; }
        [ -d "$G" ] || { echo 'Graphics runtime is not installed.'; exit 1; }
        touch "$G/phxboot-off"
        rm -f "$G/phxboot-m2" "$G/phxboot-apps-only"
        /usr/sbin/nvram -d phxfb-boot 2>/dev/null || true
        /usr/sbin/nvram IONVRAM-FORCESYNCNOW-PROPERTY=phxfb 2>/dev/null || true
        sync
        echo 'GPU disabled for the next boot. Reboot manually when ready.'
        exit 0;;
    --arm) ;;
    *) echo "Usage: $0 --status|--arm|--disable"; exit 2;;
esac
[ "$(id -u)" = 0 ] || { echo 'Use sudo for --arm.'; exit 1; }
[ "$(sw_vers -buildVersion)" = 25G342 ] || { echo 'Unexpected macOS build.'; exit 1; }
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
/usr/bin/python3 "$SCRIPT_DIR/check-baseline-kernel.py"
/usr/bin/python3 - "$SCRIPT_DIR/.." <<'PY'
import hashlib,json,sys
from pathlib import Path
root=Path(sys.argv[1]).resolve()
lock=json.loads((root/'manifests/runtime-lock.json').read_text())
record=next(x for x in lock['overlay'] if x['path']=='gpu/phxboot.sh')
actual=Path('/Users/Shared/gpu/phxboot.sh')
if hashlib.sha256(actual.read_bytes()).hexdigest()!=record['sha256']:
    raise SystemExit('Current startup policy is not the historical baseline. Refusing to arm desktop GPU.')
PY
/usr/bin/python3 "$G/display-layout-guard.py"
# These commands inspect geometry/admission; they do not load firmware or start queues.
"$G/phxctl/phxctl" layout >/dev/null
[ "$(/usr/sbin/sysctl -n debug.phx_hang_kills)" = 0 ] || { echo 'GPU hang recorded; do not arm desktop.'; exit 1; }
/usr/sbin/ioreg -r -c NMXAccel -d0 | /usr/bin/grep -q NMXAccel || { echo 'NMXAccel is not present.'; exit 1; }
touch "$G/phxboot-m2"
rm -f "$G/phxboot-off" "$G/phxboot-apps-only"
/usr/sbin/nvram phxfb-boot=1
/usr/sbin/nvram IONVRAM-FORCESYNCNOW-PROPERTY=phxfb
sync
echo 'Desktop GPU armed for the next boot. Save your work and reboot manually.'
