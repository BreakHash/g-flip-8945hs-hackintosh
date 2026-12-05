// SPDX-License-Identifier: MIT
// Phoenix VCN 4.0.2 packet/layout helpers. No MMIO or kernel dependencies.
#ifndef PHX_VCN_H
#define PHX_VCN_H
#include <stdint.h>
#include "PhxRange.h"
#include "PhxNativeABI.h"

static constexpr uint64_t kPhxVcnStage = 0x900000ull;
static constexpr uint64_t kPhxVcnRamStage = 0x980000ull;
static constexpr uint64_t kPhxVcnArea = PHX_VRAM_FWBUF_OFF + 0xA00000ull;
static constexpr uint64_t kPhxVcnAreaSize = 0xB1000ull;
static constexpr uint32_t kPhxVcnRingDw = 0x400u;

inline bool phxVcnLayoutFits(uint64_t aperture, uint64_t ringOff) {
    return ringOff == kPhxVcnArea && !(ringOff & 0xFFF) &&
        phxRangeFits(kPhxVcnArea, kPhxVcnAreaSize, aperture) &&
        phxRangeFits(kPhxVcnArea - PHX_VRAM_FWBUF_OFF, kPhxVcnAreaSize, PHX_VRAM_FWBUF_SIZE) &&
        kPhxVcnArea >= PHX_VRAM_BOOT_FB_CAP &&
        kPhxVcnArea + kPhxVcnAreaSize <= PHX_VRAM_TMR_OFF;
}

inline bool phxVcnIbGroup(uint32_t first, uint32_t next) {
    const bool firstVcn = first == PHX_AMDGPU_HW_IP_VCN_ENC;
    const bool nextVcn = next == PHX_AMDGPU_HW_IP_VCN_ENC;
    const bool supported = next == PHX_AMDGPU_HW_IP_GFX || next == PHX_AMDGPU_HW_IP_COMPUTE || nextVcn;
    return supported && firstVcn == nextVcn;
}

// Linux vcn_v2_0_enc_ring_emit_ib/fence/end: a 32-bit fence and 64-dword frames.
// Reject sequence wrap rather than retiring uncompleted work across a 32-bit fence wrap.
inline uint32_t phxVcnFrame(uint32_t *out, uint32_t capacity, uint32_t vmid,
                            const uint64_t *va, const uint32_t *dw, uint32_t n,
                            uint64_t fenceMc, uint64_t seq) {
    if (!out || !va || !dw || n == 0 || n > PHXN_MAX_IBS || vmid < 8 || vmid > 15 ||
        seq == 0 || seq >= UINT32_MAX || (fenceMc & 3) || !phxRangeFits(fenceMc, 4, 1ull << 48))
        return 0;
    const uint32_t need = (n * 5u + 6u + 63u) & ~63u;
    if (need > capacity || need + 64u > kPhxVcnRingDw)
        return 0;
    for (uint32_t i = 0; i < n; i++)
        if ((va[i] & 3) || va[i] >= (1ull << 48) || dw[i] == 0 || dw[i] > 0xFFFFFu)
            return 0;
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        out[k++] = 2;
        out[k++] = vmid;
        out[k++] = static_cast<uint32_t>(va[i]);
        out[k++] = static_cast<uint32_t>(va[i] >> 32);
        out[k++] = dw[i];
    }
    out[k++] = 3;
    out[k++] = static_cast<uint32_t>(fenceMc);
    out[k++] = static_cast<uint32_t>(fenceMc >> 32);
    out[k++] = static_cast<uint32_t>(seq);
    out[k++] = 4;
    out[k++] = 1;
    while (k < need) out[k++] = 0;
    return need;
}
#endif
