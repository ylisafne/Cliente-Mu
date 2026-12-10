#pragma once

namespace Network::Web
{
// The web network library's export with this name (Adapters/WebConnectionManager.cpp): a ConnectionManager_* function or a
// packet sender, with the desktop library's C signature. Null for a name it lacks.
void* FindExport(const char* name);
} // namespace Network::Web
