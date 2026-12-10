#include "Render/Renderer/GpuDevice.h"

namespace Render
{

// SDL picks the driver; the target adds no properties of its own.
void AddTargetGpuDeviceProperties(SDL_PropertiesID) {}

bool TargetFramesMayWait()
{
    return true;
}

bool TargetUploadsCycleTransferBuffers()
{
    return true;
}

void AdaptTargetShaderBlob(std::vector<Uint8>&) {}

// The device is created at once.
bool PrepareTargetGpuDevice()
{
    return true;
}

} // namespace Render
