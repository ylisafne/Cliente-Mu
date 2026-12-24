// The browser's GPU device: WebGPU through XDL_wgpu (cmake/targets/web.cmake), which implements SDL GPU on it.
//
// A browser hands out its WebGPU adapter and device only asynchronously, and a frame of the page must not wait for
// them. So this asks for both before the client starts (PrepareTargetGpuDevice, polled every frame) and gives them to
// XDL_wgpu to adopt when the client creates its device; XDL_wgpu's own request would wait inside the frame.
#include "Render/Renderer/GpuDevice.h"

#include "Core/Utilities/Log/MuLogger.h"

#include <SDL3/SDL_gpu.h>
#include <emscripten/emscripten.h>
#include <XDL_wgpu.h>
#include <webgpu/webgpu.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Render
{
namespace
{
// What the request has got to. Failed is final: the client then starts and its device fails to create.
enum class RequestState
{
    NotStarted,
    WaitingForAdapter,
    WaitingForDevice,
    Ready,
    Failed,
};

// The features XDL_wgpu needs of a device it adopts (its WEBGPU_INTERNAL_GetRequiredFeatures, with SDL's defaults);
// then clip distances, which the game's vertex shaders write (SV_ClipDistance0, a clip one unit in front of the
// camera, inside the near plane) and which many phones' GPUs lack (AdaptTargetShaderBlob drops it there), and those
// XDL_wgpu uses where the browser has them (its WEBGPU_INTERNAL_OptionalFeatures).
constexpr WGPUFeatureName kRequiredFeatures[] = {
    WGPUFeatureName_DepthClipControl,
    WGPUFeatureName_IndirectFirstInstance,
};
constexpr WGPUFeatureName kOptionalFeatures[] = {
    WGPUFeatureName_ClipDistances,
    WGPUFeatureName_Depth32FloatStencil8,         WGPUFeatureName_RG11B10UfloatRenderable,
    WGPUFeatureName_Float32Filterable,            WGPUFeatureName_Float32Blendable,
    WGPUFeatureName_TextureCompressionASTC,       WGPUFeatureName_TextureCompressionASTCSliced3D,
    WGPUFeatureName_TextureCompressionBC,         WGPUFeatureName_TextureCompressionBCSliced3D,
    WGPUFeatureName_TextureFormatsTier1,          WGPUFeatureName_TextureFormatsTier2,
};

// A driver name SDL has none of, so that creating the device fails with SDL's own error when the request failed.
constexpr const char* kNoDriver = "webgpu-unavailable";

struct WebGpuRequest
{
    RequestState state = RequestState::NotStarted;
    WGPUInstance instance = nullptr;
    WGPUAdapter adapter = nullptr;
    WGPUDevice device = nullptr;
    // Whether the device was asked for clip distances (the adapter has them).
    bool clipDistances = false;
};

WebGpuRequest& Request()
{
    static WebGpuRequest request;
    return request;
}

std::string_view ToView(WGPUStringView text)
{
    if (text.data == nullptr)
    {
        return {};
    }
    return text.length == WGPU_STRLEN ? std::string_view(text.data) : std::string_view(text.data, text.length);
}

void Fail(std::string_view what, WGPUStringView message)
{
    mu::log::Get("render")->error("WebGPU: {}: {}", what, ToView(message));
    Request().state = RequestState::Failed;
}

bool Supports(const WGPUSupportedFeatures& supported, WGPUFeatureName feature)
{
    for (size_t index = 0; index < supported.featureCount; ++index)
    {
        if (supported.features[index] == feature)
        {
            return true;
        }
    }
    return false;
}

// The required features and the optional ones the adapter has; empty when it lacks a required one.
std::vector<WGPUFeatureName> PickFeatures(WGPUAdapter adapter)
{
    WGPUSupportedFeatures supported{};
    wgpuAdapterGetFeatures(adapter, &supported);
    std::vector<WGPUFeatureName> features;
    for (const WGPUFeatureName feature : kRequiredFeatures)
    {
        if (!Supports(supported, feature))
        {
            mu::log::Get("render")->error("WebGPU: the adapter lacks required feature {}", static_cast<int>(feature));
            wgpuSupportedFeaturesFreeMembers(supported);
            return {};
        }
        features.push_back(feature);
    }
    for (const WGPUFeatureName feature : kOptionalFeatures)
    {
        if (Supports(supported, feature))
        {
            features.push_back(feature);
        }
    }
    wgpuSupportedFeaturesFreeMembers(supported);
    return features;
}

void OnUncapturedError(const WGPUDevice*, WGPUErrorType type, WGPUStringView message, void*, void*)
{
    mu::log::Get("render")->error("WebGPU error {}: {}", static_cast<int>(type), ToView(message));
}

// clang-format off
// The page's Module.muOnGpuLost (src/web/index.html): the game can't draw again on a lost device, so the page says so
// and offers to reload. Called on the main thread, where the device's callbacks come.
EM_JS_DEPS(mu_page_gpu_lost, "$UTF8ToString");
EM_JS(void, mu_page_gpu_lost, (const char* message, int length), {
    if (typeof Module.muOnGpuLost === 'function') Module.muOnGpuLost(UTF8ToString(message, length));
});
// clang-format on

void OnDeviceLost(const WGPUDevice*, WGPUDeviceLostReason reason, WGPUStringView message, void*, void*)
{
    mu::log::Get("render")->error("WebGPU device lost ({}): {}", static_cast<int>(reason), ToView(message));
    // Destroyed and CallbackCancelled are the client's own shutdown; any other loss is the browser's (its GPU process
    // died or reset) and leaves the game without a device.
    if (reason != WGPUDeviceLostReason_Destroyed && reason != WGPUDeviceLostReason_CallbackCancelled)
    {
        const std::string_view text = ToView(message);
        mu_page_gpu_lost(text.data(), static_cast<int>(text.size()));
    }
}

void OnDevice(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message, void*, void*)
{
    if (status != WGPURequestDeviceStatus_Success || device == nullptr)
    {
        Fail("no device", message);
        return;
    }
    Request().device = device;
    Request().state = RequestState::Ready;
    mu::log::Get("render")->info("WebGPU: device ready");
}

void RequestDevice(WGPUAdapter adapter)
{
    const std::vector<WGPUFeatureName> features = PickFeatures(adapter);
    if (features.empty())
    {
        Request().state = RequestState::Failed;
        return;
    }
    Request().clipDistances =
        std::find(features.begin(), features.end(), WGPUFeatureName_ClipDistances) != features.end();
    if (!Request().clipDistances)
    {
        mu::log::Get("render")->info("WebGPU: no clip distances, the shaders go without their near clip");
    }

    WGPUDeviceDescriptor descriptor = WGPU_DEVICE_DESCRIPTOR_INIT;
    descriptor.requiredFeatureCount = features.size();
    descriptor.requiredFeatures = features.data();
    descriptor.uncapturedErrorCallbackInfo.callback = &OnUncapturedError;
    descriptor.deviceLostCallbackInfo.mode = WGPUCallbackMode_AllowSpontaneous;
    descriptor.deviceLostCallbackInfo.callback = &OnDeviceLost;

    WGPURequestDeviceCallbackInfo callback = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &OnDevice;
    Request().state = RequestState::WaitingForDevice;
    wgpuAdapterRequestDevice(adapter, &descriptor, callback);
}

void OnAdapter(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void*, void*)
{
    if (status != WGPURequestAdapterStatus_Success || adapter == nullptr)
    {
        Fail("no adapter (the browser has no WebGPU, or it is turned off)", message);
        return;
    }
    Request().adapter = adapter;
    RequestDevice(adapter);
}

// ---- Shaders without clip distances --------------------------------------------------------------------------------
// The vertex shaders scripts/shader_wgsl.py writes declare the feature on their first line, output the clip distance
// as a member of their output struct and return that struct from one constructor call, one argument per member:
//     enable clip_distances;
//     struct VertexOutput { ...  @builtin(clip_distances) member_5: array<f32, 1>, }
//     return VertexOutput(_e12, ..., _e17);
// Dropping the three leaves a shader that draws the same, but for geometry nearer than one unit to the camera.
constexpr std::string_view kClipEnable = "enable clip_distances;";
constexpr std::string_view kClipBuiltin = "@builtin(clip_distances)";
constexpr std::string_view kStructKeyword = "struct ";
constexpr std::string_view kReturnPrefix = "return ";

// Removes the line holding `position`, with its line break.
void EraseLineAt(std::string& text, std::size_t position)
{
    const std::size_t begin = text.rfind('\n', position);
    const std::size_t start = begin == std::string::npos ? 0 : begin + 1;
    const std::size_t end = text.find('\n', position);
    text.erase(start, end == std::string::npos ? std::string::npos : end - start + 1);
}

// The struct name and the member's index among the struct's members, of the member declared at `member`.
std::optional<std::pair<std::string, std::size_t>> MemberIndex(const std::string& text, std::size_t member)
{
    const std::size_t structAt = text.rfind(kStructKeyword, member);
    const std::size_t open = structAt == std::string::npos ? std::string::npos : text.find('{', structAt);
    if (open == std::string::npos || open > member)
    {
        return std::nullopt;
    }
    const std::size_t nameStart = structAt + kStructKeyword.size();
    std::string name = text.substr(nameStart, text.find_first_of(" {", nameStart) - nameStart);
    // One member a line, the first on the line after the brace.
    const auto lineBreaks = std::count(text.begin() + static_cast<std::ptrdiff_t>(open),
                                       text.begin() + static_cast<std::ptrdiff_t>(member), '\n');
    if (lineBreaks < 1)
    {
        return std::nullopt;
    }
    return std::make_pair(std::move(name), static_cast<std::size_t>(lineBreaks - 1));
}

// Drops argument `index` of the one "return <name>(a, b, ...);" in `text`.
bool EraseReturnArgument(std::string& text, const std::string& name, std::size_t index)
{
    const std::string call = std::string(kReturnPrefix) + name + "(";
    const std::size_t at = text.find(call);
    const std::size_t open = at == std::string::npos ? std::string::npos : at + call.size();
    const std::size_t close = open == std::string::npos ? std::string::npos : text.find(')', open);
    if (close == std::string::npos)
    {
        return false;
    }
    std::vector<std::string> arguments;
    for (std::size_t start = open; start <= close;)
    {
        const std::size_t comma = std::min(text.find(',', start), close);
        const std::size_t first = text.find_first_not_of(' ', start);
        arguments.push_back(text.substr(first, comma - first));
        start = comma + 1;
    }
    if (index >= arguments.size())
    {
        return false;
    }
    arguments.erase(arguments.begin() + static_cast<std::ptrdiff_t>(index));
    std::string joined;
    for (const std::string& argument : arguments)
    {
        joined += joined.empty() ? argument : ", " + argument;
    }
    text.replace(open, close - open, joined);
    return true;
}

// The shader without its clip distance; false when it is not shaped as the comment above says.
bool DropClipDistances(std::string& text)
{
    const std::size_t member = text.find(kClipBuiltin);
    const std::optional<std::pair<std::string, std::size_t>> owner =
        member == std::string::npos ? std::nullopt : MemberIndex(text, member);
    if (!owner || !EraseReturnArgument(text, owner->first, owner->second))
    {
        return false;
    }
    EraseLineAt(text, text.find(kClipBuiltin));
    EraseLineAt(text, text.find(kClipEnable));
    return true;
}

void StartRequest()
{
    WebGpuRequest& request = Request();
    request.instance = wgpuCreateInstance(nullptr);
    if (request.instance == nullptr)
    {
        mu::log::Get("render")->error("WebGPU: the browser has no WebGPU");
        request.state = RequestState::Failed;
        return;
    }

    WGPURequestAdapterOptions options = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    options.powerPreference = WGPUPowerPreference_HighPerformance;
    WGPURequestAdapterCallbackInfo callback = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &OnAdapter;
    request.state = RequestState::WaitingForAdapter;
    wgpuInstanceRequestAdapter(request.instance, &options, callback);
}
} // namespace

void AddTargetGpuDeviceProperties(SDL_PropertiesID props)
{
    const WebGpuRequest& request = Request();
    if (request.state != RequestState::Ready)
    {
        SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, kNoDriver);
        return;
    }
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_WEBGPU_INSTANCE_POINTER, request.instance);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_WEBGPU_ADAPTER_POINTER, request.adapter);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_WEBGPU_DEVICE_POINTER, request.device);
}

// requestAnimationFrame calls each frame: a wait inside it never ends.
bool TargetFramesMayWait()
{
    return false;
}

// XDL_wgpu maps a transfer buffer on the main thread as a CPU range that UploadToBuffer writes to the queue at
// once; a cycled map clears all of it first, every upload of every frame.
bool TargetUploadsCycleTransferBuffers()
{
    return false;
}

bool PrepareTargetGpuDevice()
{
    WebGpuRequest& request = Request();
    if (request.state == RequestState::NotStarted)
    {
        StartRequest();
    }
    if (request.instance != nullptr)
    {
        wgpuInstanceProcessEvents(request.instance);
    }
    return request.state == RequestState::Ready || request.state == RequestState::Failed;
}

void AdaptTargetShaderBlob(std::vector<Uint8>& blob)
{
    if (Request().clipDistances)
    {
        return;
    }
    std::string text(blob.begin(), blob.end());
    if (text.find(kClipEnable) == std::string::npos)
    {
        return;
    }
    if (!DropClipDistances(text))
    {
        mu::log::Get("render")->error("WebGPU: a shader's clip distance could not be dropped");
        return;
    }
    blob.assign(text.begin(), text.end());
}

} // namespace Render
