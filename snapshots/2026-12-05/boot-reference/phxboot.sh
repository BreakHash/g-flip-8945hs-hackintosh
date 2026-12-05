#!/bin/bash
# A reviewed one-shot token admits only this process; the off switch remains present.
set -u
set -o pipefail
G=/Users/Shared/gpu
PROFILE=$G/resource-repair-20261205
LOG=/var/log/phxboot.log
MARK=/var/db/phxboot.pending
OFF=$G/phxboot-off
ALLOW=/Library/GPUBundles/nvmtl-allow.txt
DENY="mediaanalysisd photoanalysisd Spotlight"
release() { sysctl -w debug.phxfb_hold=0 >/dev/null 2>&1; }
write_allow() {
    local target_tmp
    target_tmp=$(mktemp "$ALLOW.resource-once.XXXXXX") || return 1
    if ! { printf '%s\n' "$@" > "$target_tmp" && chmod 644 "$target_tmp" && chown 0:0 "$target_tmp" && mv -f "$target_tmp" "$ALLOW"; }; then
        rm -f "$target_tmp"
        return 1
    fi
}
apps_only() { write_allow '# phxboot: Metal for the built-in test tools only'; }
all_apps() {
    local d content
    content=$(printf '# phxboot: Metal for every app%s\n-iStat Menus\n' "$1") || return 1
    for d in $DENY; do content="$content
-$d"; done
    content="$content
*"
    [ -z "$2" ] || content="$content
$2"
    write_allow "$content"
}


fail_once() {
    printf 'resource repair failed: %s; next boot remains basic\n' "$1" > "$OFF"
    printf '%s failure: %s\n' "$(date '+%F %T')" "$1" > "$PROFILE/boot-result.txt"
    sync
    release
    exit 75
}
if [ -e "$MARK" ]; then
    /usr/bin/python3 "$PROFILE/consume-once.py" --reject
    release
    exit 75
fi
if ! /usr/bin/python3 "$PROFILE/consume-once.py"; then
    release
    exit 75
fi
exec >>"$LOG" 2>&1 || fail_once "boot log redirection failed"
echo "== $(date '+%F %T') resource-repair one-shot boot"
# NVRAM is cleared and the token durably consumed before these commands are reachable.
M2=1
touch "$MARK" || fail_once "pending marker write failed"
sync || fail_once "pending marker sync failed"
apps_only || fail_once "initial allow-list write failed"
(set -o pipefail; MC=1 CS=1 ADOPT=1 GFX=1 AG=1 bash "$PROFILE/full.once.sh" kiqsched | grep -E "^compute:|^gfx:|adopt") || fail_once "GPU bring-up failed"
$G/phxctl/mesboot claim || fail_once "accelerator claim failed"
# no BO cache flushing per submit/wait (the GPU maps system memory snooped): 41 fps window drag instead of 13, and no
# artifacts seen (2026-10-20)
sysctl -w debug.phxbos_flush=0 >/dev/null 2>&1 || fail_once "BO coherence policy write failed"
RESOURCE_NMX_READY=0
for i in $(seq 1 20); do
RESOURCE_NMX=$(ioreg -rc NMXAccel -d0) || fail_once "NMXAccel metadata query failed"
case "$RESOURCE_NMX" in *NMXAccel*) RESOURCE_NMX_READY=1; break;; esac
sleep 1
done
[ "$RESOURCE_NMX_READY" = 1 ] || fail_once "NMXAccel did not start"
sysctl -w debug.nvaccelfb=1 >/dev/null || fail_once "framebuffer preparation failed"; sleep 1
sysctl -w debug.nvaccel_iop=1 >/dev/null || fail_once "scanout preparation failed"; sysctl -w debug.nvaccelfb=3 >/dev/null || fail_once "framebuffer arming failed"; sleep 1
sysctl -w debug.phxagdc=1 >/dev/null || fail_once "AGDC arming failed"; sleep 1
# frames copied with SSE streaming loads (XMM saved around them): 1.0 ms a frame against 2.1 (2026-10-20)
sysctl -w debug.nvaccel_iop_sse=1 >/dev/null || fail_once "SSE copy policy write failed"
# a copied frame completes on the next VBL tick, as a flip latches: fewer frames presented twice within one refresh
# and then a skipped one (2026-10-21)
sysctl -w debug.nvaccel_iop_vsync=1 >/dev/null 2>&1 || fail_once "vblank copy policy write failed"
all_apps "; WindowServer composites on the 780M (armed only)" '!WindowServer' || fail_once "desktop allow-list write failed"
# WindowServer's process starts early but opens the panel only once GPUWrangler publishes the GPU, which the busy
# hold delays. A panel opened before the arming (the hold timed out) stays black, and a restarted WindowServer then
RESOURCE_FB=$(ioreg -rc PhxAMDFB -d2) || fail_once "framebuffer metadata query failed"
case "$RESOURCE_FB" in *IOFramebufferUserClient*) fail_once "WindowServer opened the panel before the arming";; esac

RESOURCE_WS=$(pgrep -x WindowServer)
[ -n "$RESOURCE_WS" ] || fail_once "WindowServer missing before release"
release || fail_once "framebuffer release failed"
echo "armed and released at $(date '+%T')"
for ((t = 0; t < 15; t += 5)); do
    sleep 5
    [ "$(pgrep -x WindowServer)" = "$RESOURCE_WS" ] || fail_once "WindowServer changed after release"
done
printf '%s completed; awaiting postboot validation; next boot remains basic\n' "$(date '+%F %T')" > "$PROFILE/boot-result.txt" || fail_once "boot receipt write failed"
rm -f "$MARK" || fail_once "pending marker removal failed"
sync || fail_once "boot receipt sync failed"
exit 0
