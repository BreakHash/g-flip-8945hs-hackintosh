#!/bin/bash
PHX_GPU_DIR=/Users/Shared/gpu
PHX_ONCE_DIR=/Users/Shared/gpu/resource-repair-20261205
# full.sh <mesboot step>: power the GPU up (bringup5.sh), open the doorbells, unhalt the CP and start MES with the GART,
# then run one mesboot step with its options from the environment (phxboot: MC=1 CS=1 ADOPT=1 GFX=1 AG=1 ... kiqsched).
set -e
set -o pipefail
SUDO=""; [ "$(id -u)" = 0 ] || SUDO=sudo
# Retain initializer stderr in phxboot's log even when stdout is filtered.
if bash "$PHX_ONCE_DIR/bringup5.once.sh" >/dev/null; then :; else
    rc=$?
    echo "upstream34-full: bringup5.sh failed with status $rc; GPU queue initialization not started" >&2
    exit "$rc"
fi
$SUDO "$PHX_GPU_DIR"/phxctl/phxctl wreg 0xDE0 1 | tail -1
$SUDO "$PHX_GPU_DIR"/phxctl/phxctl wreg 0xA802 0 | tail -1
$SUDO "$PHX_GPU_DIR"/phxctl/phxctl wreg 0xA803 0x01000000 | tail -1
$SUDO "$PHX_GPU_DIR"/phxctl/mesboot gart
$SUDO "$PHX_GPU_DIR"/phxctl/mesboot mes
$SUDO env MESBOOT_MC=$MC MESBOOT_CS=$CS MESBOOT_VMT=$VMT PTE_SYS=$PS PTE_NOFB=$NF FAULT_DEFAULT=$FD PT_SYS=$PTS VARONLY=$VAR PTE_EXTRA=$PX ROOT_FL=$RF AGPTEST=$AGP CTX0_OFF=$C0 VM8=$V8 VM8_MT=$VMT8 IB0=$IB0 VM8_FLAT=$FLAT VM8_SYS=$VSYS ADOPT=$ADOPT MESBOOT_GFX=$GFX ADOPT_GFX=$AG VM8_IBSYS=$IBSYS VM8_HI=$VHI "$PHX_GPU_DIR"/phxctl/mesboot "$1" 2>&1
echo "GPU queues initialized; one-shot initialization completed"
