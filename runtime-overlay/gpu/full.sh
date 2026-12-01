#!/bin/bash
# full.sh <mesboot step>: power the GPU up (bringup5.sh), open the doorbells, unhalt the CP and start MES with the GART,
# then run one mesboot step with its options from the environment (phxboot: MC=1 CS=1 ADOPT=1 GFX=1 AG=1 ... kiqsched).
# Run as root (phxboot) or as a user with sudo. A reboot is armed for 4 minutes in case the GPU hangs the bus.
set -e
set -o pipefail
SUDO=""; [ "$(id -u)" = 0 ] || SUDO=sudo
# Retain initializer stderr in phxboot's log even when stdout is filtered.
if bash ~/gpu/bringup5.sh >/dev/null; then :; else
    rc=$?
    echo "upstream34-full: bringup5.sh failed with status $rc; GPU queue initialization not started" >&2
    exit "$rc"
fi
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
nohup $SUDO /sbin/shutdown -r +4 </dev/null >/dev/null 2>&1 &
WATCHDOG_PID=$!
$SUDO ~/gpu/phxctl/phxctl wreg 0xDE0 1 | tail -1
$SUDO ~/gpu/phxctl/phxctl wreg 0xA802 0 | tail -1
$SUDO ~/gpu/phxctl/phxctl wreg 0xA803 0x01000000 | tail -1
$SUDO ~/gpu/phxctl/mesboot gart
$SUDO ~/gpu/phxctl/mesboot mes
$SUDO env MESBOOT_MC=$MC MESBOOT_CS=$CS MESBOOT_VMT=$VMT PTE_SYS=$PS PTE_NOFB=$NF FAULT_DEFAULT=$FD PT_SYS=$PTS VARONLY=$VAR PTE_EXTRA=$PX ROOT_FL=$RF AGPTEST=$AGP CTX0_OFF=$C0 VM8=$V8 VM8_MT=$VMT8 IB0=$IB0 VM8_FLAT=$FLAT VM8_SYS=$VSYS ADOPT=$ADOPT MESBOOT_GFX=$GFX ADOPT_GFX=$AG VM8_IBSYS=$IBSYS VM8_HI=$VHI ~/gpu/phxctl/mesboot "$1" 2>&1
echo "GPU queues initialized; owned watchdog will be cancelled"
