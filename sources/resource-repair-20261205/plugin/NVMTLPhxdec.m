// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
/* Included by NVMTLDevice.m: registers the VCN VideoToolbox decoder (libphxdec_hevc.dylib next to this plugin, with
   its FFmpeg libraries and its own RADV build nvmtl/libvulkan_radeon_vcn.dylib) in Metal processes. Adapted from
   Vermilion's src/metal-plugin/NVMTLPhxdec.m (RX 7900 XT) for Phoenix. */
// H.264 / HEVC / AV1 on VCN 4.0.2. The client process picks the decoder from its own registry, so it registers in
// every Metal process but WindowServer. Off with NVMTL_PHXDEC=0 or the file nvmtl/phxdec-off next to the plugin's
// bundle. A session it cannot serve (VCN not up) fails StartSession and VideoToolbox falls back to Apple's decoder.
#include <libgen.h>
#include <errno.h>
#include "nvmtl_phxdec_ready.h"
static void nvmtl_phxdec_register(io_service_t accelerator)
{
    static dispatch_once_t once;
        const char *me = getprogname();
        if (!me || !strcmp(me, "WindowServer")) return;
        const char *e = getenv("NVMTL_PHXDEC");
        if (e && e[0] == '0') return;
        if (!nvmtl_phxdec_ready(accelerator)) return;
        Dl_info di;
        if (!dladdr((const void *)nvmtl_phxdec_register, &di) || !di.dli_fname) { nvlog("phxdec: dladdr failed"); return; }
        char dir[1024], path[1200], off[1300];
        strlcpy(dir, di.dli_fname, sizeof dir);
        const char *d = dirname(dir);
        if (snprintf(path, sizeof path, "%s/libphxdec_hevc.dylib", d) >= sizeof path ||
            snprintf(off, sizeof off, "%s/../../../nvmtl/phxdec-off", d) >= sizeof off) return;
        const int validation = e && !strcmp(e, "validation") && !strcmp(me, "vtdec_test");
        // A sandbox/read error is not evidence that the off latch is absent.
        errno = 0;
        const int offResult = access(off, F_OK), offError = errno;
        if (!validation && (offResult == 0 || offError != ENOENT)) {
            nvlog("phxdec: disabled or unreadable off latch in %s", me); return;
        }
        const char *loadPath = path;
    dispatch_once(&once, ^{
        if (access(loadPath, R_OK) != 0) return;
        if (!nvmtl_loadable_root_only(loadPath)) { nvlog("phxdec: decoder path is not root-owned and protected"); return; }
        void *h = dlopen(loadPath, RTLD_NOW | RTLD_LOCAL);
        if (!h) { nvlog("phxdec: dlopen %s FAILED: %s", loadPath, dlerror()); return; }
        int32_t (*reg)(void) = (int32_t (*)(void))dlsym(h, "phxdec_register");
        if (!reg) { nvlog("phxdec: %s has no phxdec_register", loadPath); return; }
        const int32_t st = reg();
        nvlog("phxdec: VCN decoder %s in %s (-> %d, rating 1000, %s)", st ? "NOT registered" : "REGISTERED", me, (int)st, loadPath);
    });
}
