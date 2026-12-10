// The browser's content: the files beside the page on the web server, each fetched when the game first reads it.
//
// The game reads its content synchronously (Core/Content), from the main thread and from worker threads alike, so a
// read here is a synchronous request. Which files exist, and their sizes, come from the manifest the build writes
// beside the page (scripts/web_content_manifest.py): the folder listings and sizes Content asks for are answered from
// it without a request.
//
// One request at a time is slow over the internet, so the page downloads the files the game needs first, many at
// once, before the game starts (src/web/index.html, Module.muPreloaded). Opening the storage moves them into the
// game's memory, where reads find them; every other read is a request.
#include "Core/Content/ContentSource.h"

#include "Core/Content/Adapters/ContentPacksHttp.h"
#include "Core/Content/ContentStore.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <emscripten/emscripten.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace
{
// The manifest's name, beside the page. Each line is "<size>\t<path>", the path relative with '/'.
constexpr char kManifestFile[] = "content-manifest.txt";
// What a failed request returns instead of a length.
constexpr int kRequestFailed = -1;

// GETs `url` synchronously into `destination`, at most `capacity` bytes. The length, or kRequestFailed. A worker
// thread could ask for an ArrayBuffer; the main thread can't with a synchronous request, so the body is read as text
// of one byte per character, gathered into one array and copied into memory at once (memory that can grow makes
// each single access a call). On the page's thread the page keeps the file for the next visit (Module.muNoteRead,
// src/web/index.html).
EM_JS(int, mu_content_fetch, (const char* url, void* destination, double capacity), {
    const path = UTF8ToString(url);
    const request = new XMLHttpRequest();
    request.open("GET", path, false);
    request.overrideMimeType("text/plain; charset=x-user-defined");
    try {
        request.send(null);
    } catch (error) {
        return -1;
    }
    if (request.status !== 200) {
        return -1;
    }
    const text = request.responseText;
    const bytes = new Uint8Array(text.length);
    for (let index = 0; index < text.length; ++index) {
        bytes[index] = text.charCodeAt(index) & 0xff;
    }
    HEAPU8.set(bytes.subarray(0, Math.min(bytes.length, capacity)), destination);
    if (typeof Module !== "undefined" && typeof Module.muNoteRead === "function") {
        Module.muNoteRead(path, bytes);
    }
    return text.length;
});

// GETs `url` synchronously as text: a string from malloc for the caller to free, or null.
EM_JS(char*, mu_content_fetch_text, (const char* url), {
    const request = new XMLHttpRequest();
    request.open("GET", UTF8ToString(url), false);
    try {
        request.send(null);
    } catch (error) {
        return 0;
    }
    return request.status === 200 ? stringToNewUTF8(request.responseText) : 0;
});

// The content's files and folders, from the manifest. Only read after it is made, so any thread may use it.
// The preloaded files change, under their mutex.
struct HttpContent
{
    std::map<std::string, Uint64, std::less<>> files;
    std::map<std::string, std::set<std::string>, std::less<>> folders;
    // The stored path of each file by its lower case spelling, as the pack lists name files.
    std::map<std::string, std::string, std::less<>> byLowerCase;

    struct Preloaded
    {
        std::unique_ptr<Uint8, decltype(&std::free)> data;
        Uint64 length;
    };
    std::mutex preloadedMutex;
    std::map<std::string, Preloaded, std::less<>> preloaded;

    bool HoldsPreloaded(std::string_view path)
    {
        const std::lock_guard lock(preloadedMutex);
        return preloaded.contains(path);
    }

    // Copies the preloaded file at `path` into `destination`, which holds `length` bytes, its size in the manifest.
    // A large file leaves the store, as the game reads it once; a small one stays, as some (the UI's theme files) are
    // read again and again. False when there is none, or it is not `length` bytes.
    bool ReadPreloaded(std::string_view path, void* destination, Uint64 length)
    {
        constexpr Uint64 kKeptSize = 64 * 1024;
        const std::lock_guard lock(preloadedMutex);
        const auto found = preloaded.find(path);
        if (found == preloaded.end() || found->second.length != length)
        {
            return false;
        }
        std::memcpy(destination, found->second.data.get(), static_cast<std::size_t>(length));
        if (length > kKeptSize)
        {
            preloaded.erase(found);
        }
        return true;
    }
};

EM_JS_DEPS(mu_content_preloaded, "$stringToNewUTF8,malloc,free");

// clang-format off
// Moves the page's downloaded files (a Map from path to Uint8Array) into `content`, each copied into memory from
// malloc, and lets the page's copies go. Nothing on a thread without the page's Module, or when it downloaded none.
EM_JS(void, mu_content_take_preloaded, (void* content), {
    if (typeof Module === 'undefined' || !Module.muPreloaded) {
        return;
    }
    const files = Module.muPreloaded;
    Module.muPreloaded = null;
    for (const [path, bytes] of files) {
        const data = _malloc(Math.max(bytes.length, 1));
        if (!data) {
            break;
        }
        HEAPU8.set(bytes, data);
        const name = stringToNewUTF8(path);
        _mu_content_add_preloaded(content, name, data, bytes.length);
        _free(name);
    }
});
// clang-format on

std::string_view Normalized(std::string_view path)
{
    while (path.starts_with("./"))
    {
        path.remove_prefix(2);
    }
    while (path.starts_with('/'))
    {
        path.remove_prefix(1);
    }
    while (path.ends_with('/'))
    {
        path.remove_suffix(1);
    }
    return path == "." ? std::string_view() : path;
}

// Adds `path` and every folder above it.
void AddFile(HttpContent& content, std::string_view path, Uint64 size)
{
    content.files.emplace(std::string(path), size);
    std::string lowerCase(path);
    for (char& c : lowerCase)
    {
        c = static_cast<char>(SDL_tolower(static_cast<unsigned char>(c)));
    }
    content.byLowerCase.emplace(std::move(lowerCase), std::string(path));
    std::string_view child = path;
    while (true)
    {
        const std::size_t slash = child.rfind('/');
        const std::string_view folder = slash == std::string_view::npos ? std::string_view() : child.substr(0, slash);
        const std::string_view name = slash == std::string_view::npos ? child : child.substr(slash + 1);
        const bool folderKnown = content.folders.contains(folder);
        content.folders[std::string(folder)].emplace(name);
        if (folder.empty() || folderKnown)
        {
            return;
        }
        child = folder;
    }
}

bool ParseManifest(std::string_view text, HttpContent& content)
{
    content.folders[std::string()];
    while (!text.empty())
    {
        const std::size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (line.ends_with('\r'))
        {
            line.remove_suffix(1);
        }
        const std::size_t tab = line.find('\t');
        if (line.empty() || tab == std::string_view::npos)
        {
            continue;
        }
        Uint64 size = 0;
        const auto [end_of_number, error] = std::from_chars(line.data(), line.data() + tab, size);
        const std::string_view path = Normalized(line.substr(tab + 1));
        if (error != std::errc() || end_of_number != line.data() + tab || path.empty())
        {
            return SDL_SetError("%s: unreadable line \"%.*s\"", kManifestFile, static_cast<int>(line.size()),
                                line.data());
        }
        AddFile(content, path, size);
    }
    return true;
}

HttpContent& ContentOf(void* userdata)
{
    return *static_cast<HttpContent*>(userdata);
}

bool SDLCALL Close(void* userdata)
{
    Content::SetPackSource({});
    delete &ContentOf(userdata);
    return true;
}

bool SDLCALL Enumerate(void* userdata, const char* path, SDL_EnumerateDirectoryCallback callback, void* callbackData)
{
    const HttpContent& content = ContentOf(userdata);
    const auto folder = content.folders.find(Normalized(path));
    if (folder == content.folders.end())
    {
        return SDL_SetError("%s: no such folder", path);
    }
    for (const std::string& name : folder->second)
    {
        if (callback(callbackData, path, name.c_str()) != SDL_ENUM_CONTINUE)
        {
            break;
        }
    }
    return true;
}

bool SDLCALL Info(void* userdata, const char* path, SDL_PathInfo* info)
{
    const HttpContent& content = ContentOf(userdata);
    const std::string_view normalized = Normalized(path);
    *info = {};
    if (const auto file = content.files.find(normalized); file != content.files.end())
    {
        info->type = SDL_PATHTYPE_FILE;
        info->size = file->second;
        return true;
    }
    if (content.folders.contains(normalized))
    {
        info->type = SDL_PATHTYPE_DIRECTORY;
        return true;
    }
    return SDL_SetError("%s: not found", path);
}

bool SDLCALL ReadFile(void* userdata, const char* path, void* destination, Uint64 length)
{
    const HttpContent& content = ContentOf(userdata);
    const auto file = content.files.find(Normalized(path));
    if (file == content.files.end())
    {
        return SDL_SetError("%s: not found", path);
    }
    if (ContentOf(userdata).ReadPreloaded(file->first, destination, length))
    {
        return true;
    }
    const int read = mu_content_fetch(file->first.c_str(), destination, static_cast<double>(length));
    if (read == kRequestFailed)
    {
        return SDL_SetError("%s: the request failed", path);
    }
    if (static_cast<Uint64>(read) != length)
    {
        return SDL_SetError("%s: %d bytes, the manifest says %llu", path, read,
                            static_cast<unsigned long long>(length));
    }
    return true;
}
} // namespace

// Called by mu_content_take_preloaded: keeps `data`, from malloc, as the file at `path`.
extern "C" EMSCRIPTEN_KEEPALIVE void mu_content_add_preloaded(void* content, const char* path, Uint8* data,
                                                              double length)
{
    HttpContent& httpContent = *static_cast<HttpContent*>(content);
    const std::lock_guard lock(httpContent.preloadedMutex);
    httpContent.preloaded.insert_or_assign(
        std::string(Normalized(path)),
        HttpContent::Preloaded{{data, &std::free}, static_cast<Uint64>(length)});
}

namespace
{
// Packs (ContentPacksHttp.h) that download into `content`'s preloaded files.
Content::PackSource MakePackSource(HttpContent& content)
{
    auto packs = std::make_shared<Content::Http::Packs>(
        [&content](std::string_view listed) -> std::optional<std::string> {
            const auto found = content.byLowerCase.find(listed);
            return found == content.byLowerCase.end() ? std::nullopt : std::optional<std::string>(found->second);
        },
        [&content](std::string_view stored) { return content.HoldsPreloaded(stored); },
        [&content](std::string_view folder) {
            std::vector<std::string> files;
            if (const auto found = content.folders.find(folder); found != content.folders.end())
            {
                for (const std::string& name : found->second)
                {
                    files.push_back(std::string(folder) + '/' + name);
                }
            }
            return files;
        },
        &content);
    return [packs](std::string_view pack) { return packs->Request(pack); };
}
} // namespace

namespace Content
{
// The client folder means nothing here: the content is the page's.
SDL_Storage* OpenTargetStorage(const std::string&)
{
    const std::unique_ptr<char, decltype(&std::free)> manifest(mu_content_fetch_text(kManifestFile), &std::free);
    if (!manifest)
    {
        SDL_SetError("%s: not found beside the page", kManifestFile);
        return nullptr;
    }
    auto content = std::make_unique<HttpContent>();
    if (!ParseManifest(manifest.get(), *content))
    {
        return nullptr;
    }
    mu_content_take_preloaded(content.get());
    SDL_Log("Content: %zu files downloaded by the page before the game started", content->preloaded.size());

    SDL_StorageInterface storage;
    SDL_INIT_INTERFACE(&storage);
    storage.close = &::Close;
    storage.enumerate = &::Enumerate;
    storage.info = &::Info;
    storage.read_file = &::ReadFile;
    SDL_Storage* opened = SDL_OpenStorage(&storage, content.get());
    if (opened != nullptr)
    {
        SetPackSource(MakePackSource(*content.release()));
    }
    return opened;
}
} // namespace Content
