/* S4 PPC: the RAVE device on the Mac (s4_rave.h). QuickDraw 3D RAVE
 * ("QuickDraw(TM) 3D Accelerator") is imported weakly (CMakeLists.txt
 * builds a weak copy of the import library), so the program starts
 * without it and the GfxEngine falls back to software, as the original
 * does on a PC without Direct3D. */

#include <Quickdraw.h>
#include <RAVE.h>

#include "s4_rave.h"

/* Unresolved weak imports have a NULL address. */
extern __typeof(QADeviceGetFirstEngine) QADeviceGetFirstEngine __attribute__((weak));

int S4RaveDevice(TQADevice *device, int width, int height)
{
    (void)width;
    (void)height;
    if (QADeviceGetFirstEngine == NULL)
        return 0;
    device->deviceType = kQADeviceGDevice;
    device->device.gDevice = GetMainDevice();
    return device->device.gDevice != NULL;
}
