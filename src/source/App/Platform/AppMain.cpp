// The client's entry point on every platform. SDL runs the loop and calls these once each: init, then an event or
// a frame at a time, then quit, even after a failed init. The browser and Android drive it the same way.
//
// The client starts once the target's GPU device is prepared (Render::PrepareTargetGpuDevice): at init on desktop,
// a few frames later in a browser, whose WebGPU device comes asynchronously. Events before then are dropped.
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

#include "App/Platform/ClientMain.h"
#include "Render/Renderer/GpuDevice.h"

#include <string>

namespace
{
std::string g_commandLine;
bool g_clientStarted = false;

SDL_AppResult StartWhenPrepared()
{
    if (!Render::PrepareTargetGpuDevice())
    {
        return SDL_APP_CONTINUE;
    }
    g_clientStarted = true;
    return StartClient(g_commandLine.data()) ? SDL_APP_CONTINUE : SDL_APP_FAILURE;
}
} // namespace

SDL_AppResult SDL_AppInit(void** /*appState*/, int argc, char* argv[])
{
    for (int index = 1; index < argc; ++index)
    {
        if (!g_commandLine.empty())
            g_commandLine += ' ';
        g_commandLine += argv[index];
    }
    return StartWhenPrepared();
}

SDL_AppResult SDL_AppEvent(void* /*appState*/, SDL_Event* event)
{
    if (!g_clientStarted)
    {
        return event->type == SDL_EVENT_QUIT ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
    }
    return HandleClientEvent(*event) ? SDL_APP_CONTINUE : SDL_APP_SUCCESS;
}

SDL_AppResult SDL_AppIterate(void* /*appState*/)
{
    if (!g_clientStarted)
    {
        return StartWhenPrepared();
    }
    return IterateClient() ? SDL_APP_CONTINUE : SDL_APP_SUCCESS;
}

void SDL_AppQuit(void* /*appState*/, SDL_AppResult /*result*/)
{
    // Also after a failed StartClient, which leaves what it got to for ShutdownClient; nothing ran before it.
    if (g_clientStarted)
    {
        ShutdownClient();
    }
}
