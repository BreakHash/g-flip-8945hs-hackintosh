/* SPDX-License-Identifier: MIT */
#ifndef NVMTL_HOST_ALIAS_H
#define NVMTL_HOST_ALIAS_H
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdint.h>
#include <stddef.h>

typedef struct nvmtl_host_alias {
    mach_vm_address_t base;
    mach_vm_size_t span;
    size_t offset;
} nvmtl_host_alias;

/* Keep the backing memory object alive without exposing our private mapping.
 * Reusing or unmapping the caller's virtual address must not redirect a late
 * GPU readback into a new allocation at that same address. */
static inline int nvmtl_host_alias_create(const void *bytes, size_t length, nvmtl_host_alias *out)
{
    if (!out || out->base || out->span || !bytes || !length) return 0;
    const mach_vm_address_t address = (mach_vm_address_t)(uintptr_t)bytes;
    const mach_vm_size_t page = vm_page_size;
    if (!page || (page & (page - 1)) || length > UINT64_MAX - address) return 0;
    const mach_vm_size_t offset = address & (page - 1);
    if (length > UINT64_MAX - offset || offset + length > UINT64_MAX - (page - 1)) return 0;
    const mach_vm_size_t span = (offset + length + page - 1) & ~(page - 1);
    mach_vm_address_t alias = 0;
    vm_prot_t current = VM_PROT_NONE, maximum = VM_PROT_NONE;
    kern_return_t result = mach_vm_remap(mach_task_self(), &alias, span, 0, VM_FLAGS_ANYWHERE,
        mach_task_self(), address - offset, FALSE, &current, &maximum, VM_INHERIT_NONE);
    if (result != KERN_SUCCESS) return 0;
    const vm_prot_t needed = VM_PROT_READ | VM_PROT_WRITE;
    if ((maximum & needed) != needed ||
        ((current & needed) != needed && mach_vm_protect(mach_task_self(), alias, span, FALSE, needed) != KERN_SUCCESS)) {
        mach_vm_deallocate(mach_task_self(), alias, span);
        return 0;
    }
    out->base = alias;
    out->span = span;
    out->offset = (size_t)offset;
    return 1;
}

static inline void *nvmtl_host_alias_data(const nvmtl_host_alias *alias)
{
    return alias && alias->base ? (void *)(uintptr_t)(alias->base + alias->offset) : NULL;
}

static inline void nvmtl_host_alias_release(nvmtl_host_alias *alias)
{
    if (!alias) return;
    if (alias->base && alias->span) mach_vm_deallocate(mach_task_self(), alias->base, alias->span);
    alias->base = alias->span = 0;
    alias->offset = 0;
}
#endif
