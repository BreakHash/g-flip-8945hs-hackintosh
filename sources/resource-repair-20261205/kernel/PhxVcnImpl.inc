// SPDX-License-Identifier: MIT
// VCN/MMHUB sequences adapted from QiRanChenk/nullarc, builds 38-47
// (96b2f8f), in turn from Vermilion and Linux amdgpu. This port preserves
// current main's lifecycle locking, strict retirement and DMA quarantine.
// Included after the PhxBringup class and its existing implementation.
namespace PhxVcnReg {
static constexpr uint32_t Power = 0x7E02;
static constexpr uint32_t BaseLo = 0x7EEA, BaseHi = 0x7EEB, Size = 0x7EEC;
static constexpr uint32_t Enable = 0x7E85, Rptr = 0x7EAC, Wptr = 0x7EAD;
static constexpr uint32_t L2 = 0x1A700, L2Flush = 0x1A701, L2Three = 0x1A702;
static constexpr uint32_t FaultCtl = 0x1A709, FaultLo = 0x1A70F, FaultHi = 0x1A710;
static constexpr uint32_t Identity = 0x1A712, L2Four = 0x1A718, L2Five = 0x1A71E;
static constexpr uint32_t Ctx = 0x1A740, Sem = 0x1A762, Req = 0x1A774, Ack = 0x1A786;
static constexpr uint32_t Range = 0x1A787 + 2 * 17, CtxBase = 0x1A7AB;
static constexpr uint32_t CtxStart = 0x1A7CB, CtxEnd = 0x1A7EB;
static constexpr uint32_t SysDefaultLo = 0x1A8D8, SysDefaultHi = 0x1A8D9, L1 = 0x1A8F3;
static constexpr uint32_t GcFault = 0x2824, GcDefaultLo = 0x282B, GcDefaultHi = 0x282C;
}

static bool phxVcnRegister(PhxBringup *service) {
    if (!gVcnServiceLock)
        return false;
    IOLockLock(gVcnServiceLock);
    if (gVcnControlsClosing || (gVcnService && gVcnService != service)) {
        IOLockUnlock(gVcnServiceLock);
        return false;
    }
    if (!gVcnService) {
        gVcnService = service;
        sysctl_register_oid(&sysctl__debug_phxvcn);
        sysctl_register_oid(&sysctl__debug_phxvcn_stat);
        sysctl_register_oid(&sysctl__debug_phxvcn_ready);
        sysctl_register_oid(&sysctl__debug_phxmmvm);
        sysctl_register_oid(&sysctl__debug_phxmmvm_stat);
    }
    IOLockUnlock(gVcnServiceLock);
    return true;
}

static bool phxVcnDetach(PhxBringup *service) {
    if (!gVcnServiceLock)
        return false;
    IOLockLock(gVcnServiceLock);
    const bool wasRegistered = gVcnService == service;
    if (wasRegistered) {
        gVcnService = nullptr;
        gVcnControlsClosing = true;
    }
    IOLockUnlock(gVcnServiceLock);
    return wasRegistered;
}

static void phxVcnUnregister() {
    // No lifecycle writer lock here: a callback may have retained the service
    // just before detach and be waiting for a lifecycle reader lock.
    sysctl_unregister_oid(&sysctl__debug_phxvcn);
    sysctl_unregister_oid(&sysctl__debug_phxvcn_stat);
    sysctl_unregister_oid(&sysctl__debug_phxvcn_ready);
    sysctl_unregister_oid(&sysctl__debug_phxmmvm);
    sysctl_unregister_oid(&sysctl__debug_phxmmvm_stat);
    IOLockLock(gVcnServiceLock);
    gVcnControlsClosing = false;
    IOLockUnlock(gVcnServiceLock);
}

struct PhxVcnAccess {
    PhxBringup *service{nullptr};
    PhxVcnAccess() {
        if (!gVcnServiceLock)
            return;
        IOLockLock(gVcnServiceLock);
        service = gVcnService;
        if (service)
            service->retain();
        IOLockUnlock(gVcnServiceLock);
        if (service && !service->beginAccess()) {
            service->release();
            service = nullptr;
        }
    }
    ~PhxVcnAccess() {
        if (service) {
            service->endAccess();
            service->release();
        }
    }
};

static int phxVcnControl(struct sysctl_oid *oidp, struct sysctl_req *req, bool mmvm) {
    PhxVcnAccess access;
    if (!access.service)
        return ENXIO;
    int value = access.service->vcnValue(mmvm);
    const int error = sysctl_handle_int(oidp, &value, 0, req);
    if (error || !req->newptr)
        return error;
    if (!access.service->debugEnabled())
        return EPERM;
    return mmvm ? access.service->mmvmCtl(value) : access.service->vcnCtl(value);
}

static int phxVcnSysctl SYSCTL_HANDLER_ARGS {
    return phxVcnControl(oidp, req, false);
}
static int phxMmvmSysctl SYSCTL_HANDLER_ARGS {
    return phxVcnControl(oidp, req, true);
}
static int phxVcnStatus(struct sysctl_req *req, bool mmvm) {
    PhxVcnAccess access;
    if (!access.service)
        return ENXIO;
    char buffer[512];
    const int length = mmvm ? access.service->mmvmStat(buffer, sizeof buffer)
                            : access.service->vcnStat(buffer, sizeof buffer);
    const size_t count = length < 0 ? 0 : (static_cast<size_t>(length) < sizeof buffer
                        ? static_cast<size_t>(length) : sizeof buffer - 1);
    buffer[count] = 0;
    return SYSCTL_OUT(req, buffer, count + 1);
}
static int phxVcnStatSysctl SYSCTL_HANDLER_ARGS { return phxVcnStatus(req, false); }
static int phxMmvmStatSysctl SYSCTL_HANDLER_ARGS { return phxVcnStatus(req, true); }
static int phxVcnReadySysctl SYSCTL_HANDLER_ARGS {
    PhxVcnAccess access;
    if (!access.service)
        return ENXIO;
    int ready = access.service->vcnSubmitReady() ? 1 : 0;
    return SYSCTL_OUT(req, &ready, sizeof ready);
}

bool PhxBringup::vcnReadyLocked() const {
    return !isStopped() && !isSleeping && vmHealthy() && vcn.on && vcn.mmvmOn && gq[2].ready;
}

bool PhxBringup::vcnSubmitReady() {
    if (!gpuLock)
        return false;
    IOLockLock(gpuLock);
    const bool ready = vcnReadyLocked();
    IOLockUnlock(gpuLock);
    return ready;
}

int PhxBringup::vcnValue(bool mmvm) {
    if (!gpuLock)
        return 0;
    IOLockLock(gpuLock);
    const int value = mmvm ? vcn.mmvmOn : vcn.on;
    IOLockUnlock(gpuLock);
    return value;
}

bool PhxBringup::vcnIdleLocked() const {
    if (!gq[2].ready)
        return true;
    uint32_t oldest;
    return !phxQueueOldest(gq[2], queueFence(gq[2]), oldest) &&
           rreg(PhxVcnReg::Rptr) == rreg(PhxVcnReg::Wptr);
}

bool PhxBringup::vcnPowerDownAllowed() {
    if (!gpuLock)
        return false;
    IOLockLock(gpuLock);
    const bool allowed = !vcn.on && !vcn.mmvmOn && vcnIdleLocked();
    IOLockUnlock(gpuLock);
    return allowed;
}

bool PhxBringup::mmhubFlush(uint32_t vmid) {
    using namespace PhxVcnReg;
    if (!vcn.mmvmOn || vmid > 15)
        return !vcn.mmvmOn;
    uint32_t us = 0;
    bool held = false;
    // This deliberate read takes engine 17's semaphore. No diagnostic sweep
    // or status callback ever reads a semaphore register.
    for (; us < 100000; us++) {
        const uint32_t value = rreg(Sem);
        if (value != UINT32_MAX && (value & 1)) { held = true; break; }
        IODelay(1);
    }
    bool done = false;
    if (held) {
        __asm__ __volatile__("mfence" ::: "memory");
        wreg(Req, 0x00F80001u | (1u << vmid));
        for (; us < 100000; us++) {
            const uint32_t value = rreg(Ack);
            if (value != UINT32_MAX && (value & (1u << vmid))) { done = true; break; }
            IODelay(1);
        }
        wreg(Sem, 0);
    }
    vcn.flushes++;
    if (!done) {
        vcn.flushTimeouts++;
        vcn.lastError = 5;
        __atomic_store_n(&vmFaulted, true, __ATOMIC_RELEASE);
        IOLog("PhxBringup: MMHUB VMID %u invalidation failed; DMA resources retained until reboot\n", vmid);
    }
    return done;
}

int PhxBringup::vcnCtl(int value) {
    using namespace PhxVcnReg;
    if (!gpuLock || !mmio || !fbAper || !pci || !debugEnabled())
        return ENXIO;
    IOLockLock(gpuLock);
    int error = 0;
    if (isSleeping || !vmHealthy() || !gpuReady()) {
        error = EIO;
    } else if (value == 0) {
        if (vcn.mmvmOn || !vcnIdleLocked()) error = EBUSY;
        else { gq[2].ready = false; vcn.on = false; }
    } else if (value == 1) {
        uint64_t mc = 0;
        uint32_t rp = 0, wp = 0;
        if (vcn.on || gq[2].ready || vcn.mmvmOn) error = EBUSY;
        else if (pci->configRead16(0) != 0x1002 || pci->configRead16(2) != 0x1900 ||
                 rreg(0x263E) != kGbAddrConfig || !ringMc || ringOff != PHX_VRAM_PSP_RING_OFF ||
                 tmrOff != PHX_VRAM_TMR_OFF || fwBufOff != PHX_VRAM_FWBUF_OFF) error = ENODEV;
        if (!error) {
            const uint32_t power = rreg(Power);
            if (power == UINT32_MAX || (power & 3) != 1) error = ENODEV;
        }
        if (!error) {
            mc = static_cast<uint64_t>(rreg(BaseLo)) | (static_cast<uint64_t>(rreg(BaseHi)) << 32);
            rp = rreg(Rptr); wp = rreg(Wptr);
            if (mc < fbMcBase || !phxVcnLayoutFits(fbAperLen, mc - fbMcBase) ||
                rreg(Size) != kPhxVcnRingDw || !(rreg(Enable) & 4)) error = EINVAL;
            else if (rp != wp || (wp & 63) || wp >= kPhxVcnRingDw || gSeq >= UINT32_MAX - 1) error = EBUSY;
        }
        if (!error) {
            GpuQueue &queue = gq[2];
            bzero(&queue, sizeof queue);
            queue.vcn = true;
            queue.ringOff = static_cast<uint32_t>(mc - fbMcBase);
            queue.ringDw = kPhxVcnRingDw;
            queue.fenceOff = queue.ringOff + 0x1000;
            queue.wptr = queue.doneEnd = wp;
            *reinterpret_cast<volatile uint32_t *>(fbAper->getVirtualAddress() + queue.fenceOff) = static_cast<uint32_t>(gSeq);
            __asm__ __volatile__("sfence" ::: "memory");
            hdpFlush();
            queue.ready = true;
            vcn.on = vcn.touched = true;
            IOLog("PhxBringup: 4K-safe VCN ring adopted at +0x%x\n", queue.ringOff);
        }
    } else if (value == 2) {
        if (!vcn.on || !gq[2].ready || !vcnIdleLocked()) error = EBUSY;
        else {
            GpuQueue &queue = gq[2];
            queue.head = queue.tail; // vcnIdleLocked proved every old entry complete.
            for (uint32_t i = 0; i < 64; i++) ringPut(queue, i, i ? 0u : 1u);
            queue.wptr += 64;
            const uint32_t target = static_cast<uint32_t>(queue.wptr & (queue.ringDw - 1));
            __asm__ __volatile__("sfence" ::: "memory");
            hdpFlush();
            wreg(Wptr, target);
            uint32_t rp = UINT32_MAX;
            for (uint32_t i = 0; i < 2000; i++) {
                rp = rreg(Rptr);
                if (rp == target) break;
                IODelay(10);
            }
            if (rp == target) { queue.doneEnd = queue.wptr; vcn.testsOk++; }
            else {
                vcn.testsFail++;
                __atomic_store_n(&vmFaulted, true, __ATOMIC_RELEASE);
                error = ETIMEDOUT;
            }
        }
    } else error = EINVAL;
    if (error) vcn.lastError = static_cast<uint32_t>(error);
    IOLockUnlock(gpuLock);
    return error;
}

int PhxBringup::mmvmCtl(int value) {
    using namespace PhxVcnReg;
    if (!gpuLock || !mmio || !debugEnabled() || (value != 0 && value != 1))
        return EINVAL;
    IOLockLock(gpuLock);
    int error = 0;
    if (!vmHealthy() || isSleeping) error = EIO;
    else if (value == 1 && !vcn.mmvmOn) {
        if (!vcn.on || !gq[2].ready || !vcnIdleLocked()) error = EBUSY;
        else if (rreg(L1) != 0x501) error = ENOTSUP; // unknown firmware translation mode
        else {
            if (!vcn.dummy) {
                IOBufferMemoryDescriptor *dummy = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(
                    kernel_task, kIODirectionInOut | kIOMemoryPhysicallyContiguous, 4096, 0x00007FFFFFFFF000ull);
                if (!dummy || dummy->prepare() != kIOReturnSuccess) {
                    OSSafeReleaseNULL(dummy);
                    error = ENOMEM;
                } else {
                    bzero(dummy->getBytesNoCopy(), 4096);
                    vcn.dummy = dummy;
                }
            }
            const uint64_t physical = vcn.dummy ? vcn.dummy->getPhysicalSegment(0, nullptr, kIOMemoryMapperNone) : 0;
            if (!physical || (physical & 4095)) error = ENOMEM;
            if (!error) {
                vcn.savedCount = 0;
                static_assert(21u + 7u * kNumUserVmids <= 96u, "MMHUB snapshot capacity");
                auto save = [&](uint32_t reg) {
                    const uint32_t index = vcn.savedCount++;
                    vcn.savedRegisters[index] = reg;
                    vcn.savedValues[index] = rreg(reg);
                };
                const uint32_t fixed[] = {L2, L2Three, L2Four, L2Five, L1, FaultCtl, SysDefaultLo, SysDefaultHi,
                    FaultLo, FaultHi, Range, Range + 1, GcFault, GcDefaultLo, GcDefaultHi};
                for (uint32_t reg : fixed) save(reg);
                for (uint32_t i = 0; i < 6; i++) save(Identity + i);
                for (uint32_t id = kFirstUserVmid; id < kFirstUserVmid + kNumUserVmids; id++) {
                    save(Ctx + id);
                    const uint32_t tables[] = {CtxBase, CtxStart, CtxEnd};
                    for (uint32_t reg : tables) { save(reg + 2 * id); save(reg + 2 * id + 1); }
                }
                vcn.touched = true;
                // Only engine 17 is owned by this port. Other engines' semaphore
                // and range registers, and display context 0, remain untouched.
                wreg(Sem, 0);
                wreg(Range, UINT32_MAX); wreg(Range + 1, 0x1F);
                wreg(SysDefaultLo, static_cast<uint32_t>(physical >> 12));
                wreg(SysDefaultHi, static_cast<uint32_t>(physical >> 44));
                wreg(FaultLo, static_cast<uint32_t>(physical >> 12));
                wreg(FaultHi, static_cast<uint32_t>(physical >> 44));
                wreg(Identity, UINT32_MAX); wreg(Identity + 1, 0xF);
                for (uint32_t i = 2; i < 6; i++) wreg(Identity + i, 0);
                wreg(FaultCtl, 0x000E0000);
                for (uint32_t id = kFirstUserVmid; id < kFirstUserVmid + kNumUserVmids; id++) {
                    wreg(CtxStart + 2 * id, 0); wreg(CtxStart + 2 * id + 1, 0);
                    wreg(CtxEnd + 2 * id, UINT32_MAX); wreg(CtxEnd + 2 * id + 1, 0xF);
                    if (hwv[id - kFirstUserVmid].ctx) {
                        const VmCtx &context = vm[hwv[id - kFirstUserVmid].ctx - 1];
                        wreg(CtxBase + 2 * id, static_cast<uint32_t>(context.phys | 1));
                        wreg(CtxBase + 2 * id + 1, static_cast<uint32_t>(context.phys >> 32));
                        wreg(Ctx + id, 0x01FFFE07);
                    }
                }
                wreg(L2Three, 0x80130009); wreg(L2Four, 1); wreg(L2Five, 0x3FE0);
                wreg(L2, 0x00080E01); wreg(L2Flush, 3); wreg(L1, 0x1859);
                wreg(GcDefaultLo, static_cast<uint32_t>(physical >> 12));
                wreg(GcDefaultHi, static_cast<uint32_t>(physical >> 44));
                wreg(GcFault, rreg(GcFault) | 0x1FFE);
                vcn.mmvmOn = true;
                if (rreg(L1) != 0x1859 || rreg(L2) != 0x00080E01 || rreg(L2Three) != 0x80130009)
                    error = EIO;
                if (!mmhubFlush(0)) error = ETIMEDOUT;
                for (uint32_t i = 0; i < kNumUserVmids && !error; i++)
                    if (hwv[i].ctx && !mmhubFlush(kFirstUserVmid + i)) error = ETIMEDOUT;
                if (!vmFlushTlb(0)) error = ETIMEDOUT;
                if (error) __atomic_store_n(&vmFaulted, true, __ATOMIC_RELEASE);
            }
        }
    } else if (value == 0 && vcn.mmvmOn) {
        if (!vcnIdleLocked()) error = EBUSY;
        else {
            for (uint32_t id = kFirstUserVmid; id < kFirstUserVmid + kNumUserVmids; id++)
                wreg(Ctx + id, 0x01FFFE00);
            for (uint32_t i = vcn.savedCount; i > 0; i--)
                wreg(vcn.savedRegisters[i - 1], vcn.savedValues[i - 1]);
            wreg(L2Flush, 3);
            vcn.mmvmOn = false;
            // The default page and all other DMA-visible memory remain pinned.
        }
    }
    if (error) vcn.lastError = static_cast<uint32_t>(error);
    IOLockUnlock(gpuLock);
    return error;
}

IOReturn PhxBringup::gpuSubmitVcn(uint32_t handle, const uint64_t *va, const uint32_t *dw,
                                 uint32_t count, uint64_t *seqOut) {
    if (!gpuLock || !seqOut)
        return kIOReturnBadArgument;
    IOLockLock(gpuLock);
    if (!vcnReadyLocked() || !vmCtx(handle)) {
        IOLockUnlock(gpuLock);
        return kIOReturnNotReady;
    }
    GpuQueue &queue = gq[2];
    uint32_t packet[384];
    // Validate before touching the queue or publishing a new global sequence.
    uint32_t size = phxVcnFrame(packet, 384, 8, va, dw, count, fbMcBase + queue.fenceOff, gSeq + 1);
    if (!size) { IOLockUnlock(gpuLock); return kIOReturnBadArgument; }
    for (uint32_t spin = 0;; spin++) {
        const uint64_t done = queueFence(queue);
        while (queue.head != queue.tail && queue.fseq[queue.head & 63] <= done) {
            queue.doneEnd = queue.fend[queue.head & 63];
            queue.head++;
        }
        if (queue.tail - queue.head < 63 && queue.wptr + size - queue.doneEnd <= queue.ringDw - 64)
            break;
        if (spin >= 40000) { IOLockUnlock(gpuLock); return kIOReturnBusy; }
        IODelay(50);
    }
    const uint32_t id = vmBind(handle);
    if (!id) {
        const IOReturn error = vmHealthy() ? kIOReturnBusy : kIOReturnTimeout;
        IOLockUnlock(gpuLock);
        return error;
    }
    if (!vm[handle - 1].usedVcn) {
        vm[handle - 1].usedVcn = true;
        if (!mmhubFlush(id)) { IOLockUnlock(gpuLock); return kIOReturnTimeout; }
    }
    const uint64_t seq = gSeq + 1;
    size = phxVcnFrame(packet, 384, id, va, dw, count, fbMcBase + queue.fenceOff, seq);
    if (!size) { IOLockUnlock(gpuLock); return kIOReturnBadArgument; }
    for (uint32_t i = 0; i < size; i++) ringPut(queue, i, packet[i]);
    queue.wptr += size;
    const uint32_t slot = queue.tail & 63;
    queue.fseq[slot] = seq; queue.fend[slot] = queue.wptr;
    queue.fvmid[slot] = id; queue.fbinding[slot] = hwv[id - kFirstUserVmid].binding;
    queue.tail++;
    // Every retirement reader holds gpuLock: no premature completion window.
    gSeq = seq;
    hwv[id - kFirstUserVmid].lastSeq = seq;
    __asm__ __volatile__("sfence" ::: "memory");
    (void)*reinterpret_cast<volatile uint32_t *>(fbAper->getVirtualAddress() + queue.ringOff);
    hdpFlush();
    wreg(PhxVcnReg::Wptr, static_cast<uint32_t>(queue.wptr & (queue.ringDw - 1)));
    vcn.submits++;
    IOLockUnlock(gpuLock);
    *seqOut = seq;
    return kIOReturnSuccess;
}

int PhxBringup::vcnStat(char *buffer, size_t size) {
    IOLockLock(gpuLock);
    uint32_t oldest = 0;
    const bool pending = gq[2].ready && phxQueueOldest(gq[2], queueFence(gq[2]), oldest);
    const int length = snprintf(buffer, size,
        "vcn %d queue %d ready %d; tests ok %u fail %u; submits %llu; pending %d seq %llu; last err %u; vm healthy %d",
        vcn.on, gq[2].ready, vcnReadyLocked(), vcn.testsOk, vcn.testsFail,
        static_cast<unsigned long long>(vcn.submits), pending,
        static_cast<unsigned long long>(pending ? gq[2].fseq[oldest] : 0), vcn.lastError, vmHealthy());
    IOLockUnlock(gpuLock);
    return length;
}

int PhxBringup::mmvmStat(char *buffer, size_t size) {
    IOLockLock(gpuLock);
    const int length = snprintf(buffer, size,
        "mmvm %d; flushes %llu timeouts %llu; saved registers %u; default page pinned %d; vm healthy %d",
        vcn.mmvmOn, static_cast<unsigned long long>(vcn.flushes),
        static_cast<unsigned long long>(vcn.flushTimeouts), vcn.savedCount, vcn.dummy != nullptr, vmHealthy());
    IOLockUnlock(gpuLock);
    return length;
}
