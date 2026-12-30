#include <device/device_types.h>
#include <mach/kmod.h>
#include <libkern/prelink.h>
#include <libkern/c++/OSContainers.h>
#include <libkern/OSKextLibPrivate.h>
#include <libkern/c++/OSKext.h>

extern "C" int ylp_load_tmpfs(void);

int
ylp_load_tmpfs(void)
{
    return OSKext::loadKextWithIdentifier("com.apple.filesystems.tmpfs", false, false);
}
