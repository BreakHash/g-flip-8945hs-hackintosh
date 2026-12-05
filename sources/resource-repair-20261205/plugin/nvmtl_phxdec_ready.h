// The existing native QueryInfo ABI exposes live VCN readiness through the
// accelerator connection already permitted to GPU clients. No debug sysctl,
// state file, firmware initialization or GPU submission is needed here.
#include <assert.h>
#include <stdbool.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include "../phxbringup/PhxNativeABI.h"

static bool nvmtl_phxdec_ready(io_service_t accelerator)
{
    io_connect_t connection = IO_OBJECT_NULL;
    if (!accelerator || IOServiceOpen(accelerator, mach_task_self(), PHXN_UC_TYPE, &connection) != KERN_SUCCESS)
        return false;
    const uint64_t input[] = {PHXN_ABI_VERSION, PHXN_HELLO_F_MINOR};
    uint64_t output[4] = {0};
    uint32_t count = 4;
    kern_return_t kr = IOConnectCallScalarMethod(connection, PHXN_SEL_HELLO, input, 2, output, &count);
    struct phxn_info info = {0};
    size_t size = sizeof(info);
    if (kr == KERN_SUCCESS && count == 4 &&
        output[0] == (PHXN_ABI_VERSION | ((uint64_t)PHXN_ABI_MINOR << 16)) && output[1] == 48)
        kr = IOConnectCallStructMethod(connection, PHXN_SEL_QUERYINFO, NULL, 0, &info, &size);
    else
        kr = KERN_FAILURE;
    IOServiceClose(connection);
    return kr == KERN_SUCCESS && size == sizeof(info) &&
           info.abi_version == PHXN_ABI_VERSION && info.kext_build == 48 &&
           info.reserved[2] == PHXN_ABI_MINOR &&
           (info.flags & (PHXN_INFO_VCN | PHXN_INFO_HUNG)) == PHXN_INFO_VCN;
}
