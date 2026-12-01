#!/bin/bash
# Phoenix GFX power-up in the Linux driver's order: PSP ring, TOC and TMR, the firmware of every engine through
# LOAD_IP_FW, RLC autoload, then the SMU messages that switch GFX on (EnableGfxImu with 1). Firmware from ~/gpu/fw at
# the offsets and sizes of linux-firmware's gc_11_0_1/psp_13_0_4 files. Run as root (phxboot) or as a user with sudo.
# A reboot is armed for 3 minutes in case the PSP hangs and cancelled at the end.
set -Eeu
set -o pipefail
trap 'rc=$?; printf "upstream34-bringup: line %s failed with status %s\n" "$LINENO" "$rc" >&2; exit "$rc"' ERR
SUDO=""; [ "$(id -u)" = 0 ] || SUDO=sudo
P(){ $SUDO ~/gpu/phxctl/phxctl "$@"; }
/usr/bin/python3 ~/gpu/display-layout-guard.py
# Original build-34 metadata/ABI admission precedes the watchdog or first hardware write.
layout=$(P layout)
read -r TOC_LO TOC_HI TMR_LO TMR_HI TMR_PA_LO TMR_PA_HI extra <<< "$layout"
[ -z "$extra" ] || exit 75
for value in "$TOC_LO" "$TOC_HI" "$TMR_LO" "$TMR_HI" "$TMR_PA_LO" "$TMR_PA_HI"; do
    case "$value" in ''|*[!0-9]*) echo "invalid target layout" >&2; exit 75;; esac
done
WATCHDOG_PID=""
cancel_owned_watchdog() {
    local status=$?
    trap - EXIT
    if [ -n "$WATCHDOG_PID" ]; then
        $SUDO /bin/kill "$WATCHDOG_PID" 2>/dev/null || true
        wait "$WATCHDOG_PID" 2>/dev/null || true
    fi
    exit "$status"
}
trap cancel_owned_watchdog EXIT
nohup $SUDO /sbin/shutdown -r +3 </dev/null >/dev/null 2>&1 &
WATCHDOG_PID=$!
P psp destroy >/dev/null
P psp create 0x2200000 >/dev/null
P stage ~/gpu/fw/psp_13_0_4_toc.bin 256 2304 0x0 >/dev/null
P raw 0x20 "$TOC_LO" "$TOC_HI" 0x900 0 0 0 >/dev/null
P raw 0x5 "$TMR_LO" "$TMR_HI" 0x4000000 0x2 "$TMR_PA_LO" "$TMR_PA_HI" >/dev/null
echo "== load firmware =="
L(){ P loadfw "$@" | grep loadfw >> ~/gpu/fwaddr.log; }
: > ~/gpu/fwaddr.log
L ~/gpu/fw/gc_11_0_1_pfp.bin 256 263168 2 0x000000
L ~/gpu/fw/gc_11_0_1_me.bin  256 263168 1 0x100000
L ~/gpu/fw/gc_11_0_1_mec.bin 256 267008 4 0x200000
L ~/gpu/fw/sdma_6_0_1.bin    256 17408 71 0x380000
L ~/gpu/fw/sdma_6_0_1.bin    17664 16896 72 0x3C0000
L ~/gpu/fw/gc_11_0_1_mes_2.bin 256 135648 33 0x400000
L ~/gpu/fw/gc_11_0_1_mes_2.bin 135904 131072 34 0x440000
L ~/gpu/fw/gc_11_0_1_mes1.bin 256 104272 81 0x480000
L ~/gpu/fw/gc_11_0_1_mes1.bin 104528 131072 82 0x4C0000
L ~/gpu/fw/gc_11_0_1_imu.bin 256 66048 68 0x500000
L ~/gpu/fw/gc_11_0_1_imu.bin 66304 66048 69 0x600000
L ~/gpu/fw/gc_11_0_1_rlc.bin 25344 2560 20 0x700000
L ~/gpu/fw/gc_11_0_1_rlc.bin 27904 21104 21 0x720000
L ~/gpu/fw/gc_11_0_1_rlc.bin 49008 66048 26 0x800000
L ~/gpu/fw/gc_11_0_1_rlc.bin 115056 33280 48 0x840000
L ~/gpu/fw/gc_11_0_1_rlc.bin 148336 8704 25 0x880000
L ~/gpu/fw/gc_11_0_1_rlc.bin 256 25088  8 0x300000
echo "== AUTOLOAD_RLC =="
P autoload
echo "== SMU 0x3, 0x2, EnableGfxImu(param=1) (linux order) =="
P smu 0x3 0 | tail -1
P smu 0x2 0 | tail -1
P smu 0x16 1 | tail -1
sleep 2
P regs 0xee7e 0x21a0 0x2004 0x263e
echo "GPU firmware initialization completed; owned watchdog will be cancelled"
