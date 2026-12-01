/* SPDX-License-Identifier: MIT
 * The single reviewed PSP slot for the G-FLIP 4K bootstrap. Public ABI stays 1.12.
 */
#pragma once
#include "PhxNativeABI.h"
#include "PhxRange.h"

static_assert(PHX_VRAM_PSP_RING_OFF >= PHX_VRAM_BOOT_FB_CAP, "PSP must follow the GOP reservation");
static_assert(PHX_VRAM_PSP_RING_OFF + PHX_PSP_FENCE_REL + 0x1000 <= 0x2400000ull,
              "PSP must end before GART tables");
static_assert(PHX_VRAM_FWBUF_OFF + PHX_VRAM_FWBUF_SIZE <= PHX_VRAM_TMR_OFF,
              "Firmware staging must not overlap TMR");
static inline bool phxPspRingFits(uint64_t offset, uint64_t aperture) {
    return offset == PHX_VRAM_PSP_RING_OFF &&
           phxRangeFits(offset, PHX_PSP_FENCE_REL + 0x1000, PHX_VRAM_FWBUF_OFF) &&
           phxRangeFits(PHX_VRAM_FWBUF_OFF, PHX_VRAM_FWBUF_SIZE, aperture) &&
           phxRangeFits(PHX_VRAM_TMR_OFF, PHX_VRAM_TMR_CAP, aperture);
}
