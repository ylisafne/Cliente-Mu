// The web target's network library adapter (cmake/targets/web.cmake). A browser can load no NativeAOT library and
// open no TCP socket; until the exports are implemented over a WebSocket gateway, there is no source, so the bridge
// reports the library missing and the network stays off.
#include "Dotnet/ManagedSymbols.h"

DotNetBridge::ManagedSymbolSource DotNetBridge::TargetManagedSymbolSource()
{
    return {"no network library (web target, WebSocket transport not implemented yet)", nullptr};
}
