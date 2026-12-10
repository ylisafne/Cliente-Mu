#pragma once

#include <SDL3/SDL_properties.h>

#include <SDL3/SDL_stdinc.h>

#include <string_view>
#include <vector>

namespace Render
{

// Fills the properties SDL_CreateGPUDeviceWithProperties gets: every shipped shader format, the debug mode, the
// target's own properties, and then config.ini's [Render] Backend as the driver name unless it is empty or "default".
void FillGpuDeviceProperties(SDL_PropertiesID props, std::string_view configBackend, bool debugMode);

// The target's own device properties, from the adapter its CMake picks (MU_TARGET_ADAPTERS).
void AddTargetGpuDeviceProperties(SDL_PropertiesID props);

// Whether the target's frames may block on the GPU. False where the host calls each frame and a wait inside it
// fails (a browser's requestAnimationFrame): the swapchain is acquired without waiting, the texture uploader grows
// past its ceiling, and shutdown doesn't wait for the GPU to go idle.
bool TargetFramesMayWait();

// Whether a per-frame upload maps its transfer buffer cycled (a fresh instance, so frames in flight keep reading the
// last one). False where an upload copies the mapped bytes as it is recorded (the browser's WebGPU: the mapped range is
// the CPU's own and is written to the queue at once): there cycling only clears the whole buffer and makes new ones.
bool TargetUploadsCycleTransferBuffers();

// Gets ready what the target needs before the client creates its GPU device; true once that is done, whether it
// worked or not (a device that can't be had then fails to create, as it would anywhere). Called again every frame
// until then: a browser's WebGPU device only comes asynchronously, so the client starts a few frames later there.
bool PrepareTargetGpuDevice();

// Fits a shader blob of the device's format to what the target's device can do, before it is created. Most targets
// leave it as it is; the browser's drops what a WebGPU device without an optional feature cannot compile.
void AdaptTargetShaderBlob(std::vector<Uint8>& blob);

} // namespace Render
