// The web target's network library adapter (cmake/targets/web.cmake). A browser can load no NativeAOT library and
// open no TCP socket, so the exports are built in (Network/Web): the same functions, over a WebSocket relay.
#include "Dotnet/ManagedSymbols.h"

#include "Network/Web/WebConnectionManager.h"

DotNetBridge::ManagedSymbolSource DotNetBridge::TargetManagedSymbolSource()
{
    return {"built-in web network library (WebSocket relay)", &Network::Web::FindExport};
}
