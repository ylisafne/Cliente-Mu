#include "Core/Content/Adapters/ContentPacksHttp.h"

#include "Core/Content/ContentAudit.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <emscripten/emscripten.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <memory>
#include <utility>

namespace
{
constexpr std::string_view kMapPackPrefix = "map";
constexpr std::string_view kMonsterPackPrefix = "monster";
// A music track's pack: "music_" and the track's file name without its extension, in lower case, with any other
// character than a letter or a digit as '_' (MusicPackName, Core/Platform/Audio/MiniAudioBackend.cpp).
constexpr std::string_view kMusicPackPrefix = "music_";
constexpr std::string_view kMusicFolder = "Data/Music";
constexpr char kMapListFormat[] = "Data/Maps/Files/Map%d.json";
constexpr char kMonsterListFile[] = "Data/Maps/Files/Monsters.json";
// The key of a map list's files.
constexpr char kMapListKey[] = "files";
constexpr std::size_t kMapListPathCapacity = 64;

EM_JS_DEPS(mu_content_packs, "$stringToNewUTF8,$UTF8ToString,malloc,free");

// GETs `path` synchronously as text: a string from malloc for the caller to free, or null. For the small list files.
EM_JS(char*, mu_content_pack_list_text, (const char* path), {
    const request = new XMLHttpRequest();
    request.open("GET", UTF8ToString(path), false);
    try {
        request.send(null);
    } catch (error) {
        return 0;
    }
    return request.status === 200 ? stringToNewUTF8(request.responseText) : 0;
});

// clang-format off
// Downloads the files of pack `pack` (`paths`, one per line) and hands each to `content` as it arrives
// (mu_content_add_preloaded). First as the pack's own compressed file, one request for all of them, when the page
// has one (Module.muFetchPack, scripts/web_content_packs.py); then what that did not bring one by one, many at once
// (through the page's cache, Module.muFetchContent, when it has one). A file another pack is downloading already is
// waited for, not asked twice. A file that does not arrive (twice tried, or too slow) counts as arrived: the game
// asks for it itself when it reads it.
EM_JS(void, mu_content_pack_download, (void* content, const char* pack, const char* paths), {
    const parallel = 12;
    const timeoutMs = 30000;
    const name = UTF8ToString(pack);
    const list = UTF8ToString(paths).split("\n").filter(Boolean);
    Module.muPacks = Module.muPacks || new Map();
    Module.muPackFetches = Module.muPackFetches || new Map();
    const state = { total: list.length, arrived: 0 };
    Module.muPacks.set(name, state);
    const fetchOnce = async (path) => {
        const options = typeof AbortSignal !== "undefined" && AbortSignal.timeout ? { signal: AbortSignal.timeout(timeoutMs) } : {};
        if (typeof Module.muFetchContent === "function") {
            return Module.muFetchContent(path, options);
        }
        const response = await fetch(path, options);
        return response.ok ? new Uint8Array(await response.arrayBuffer()) : null;
    };
    const fetchFile = async (path) => {
        for (let attempt = 0; attempt < 2; ++attempt) {
            try {
                const bytes = await fetchOnce(path);
                if (bytes) {
                    return bytes;
                }
            } catch (error) {
            }
        }
        return null;
    };
    const hand = (path, bytes) => {
        const data = _malloc(Math.max(bytes.length, 1));
        if (!data) {
            return;
        }
        HEAPU8.set(bytes, data);
        const stored = stringToNewUTF8(path);
        _mu_content_add_preloaded(content, stored, data, bytes.length);
        _free(stored);
    };
    let rest = list;
    let next = 0;
    const worker = async () => {
        while (next < rest.length) {
            const path = rest[next++];
            let pending = Module.muPackFetches.get(path);
            if (!pending) {
                pending = fetchFile(path).then((bytes) => {
                    if (bytes) {
                        hand(path, bytes);
                    }
                }).finally(() => Module.muPackFetches.delete(path));
                Module.muPackFetches.set(path, pending);
            }
            await pending;
            ++state.arrived;
        }
    };
    const startWorkers = () => {
        for (let index = 0; index < Math.min(parallel, rest.length); ++index) {
            worker();
        }
    };
    if (typeof Module.muFetchPack !== "function") {
        startWorkers();
        return;
    }
    // While the pack downloads its progress stands for the files' (short of all of them until it is unpacked).
    const onProgress = (fraction) => {
        state.arrived = Math.min(list.length - 1, Math.floor(fraction * list.length));
    };
    Module.muFetchPack(name, onProgress).catch(() => null).then((files) => {
        const wanted = new Set(list);
        for (const [path, bytes] of files || []) {
            if (wanted.delete(path)) {
                hand(path, bytes);
            }
        }
        rest = list.filter((path) => wanted.has(path));
        state.arrived = list.length - rest.length;
        startWorkers();
    });
});

// How many files of `pack` have arrived, into `arrived`; returns how many it has, or -1 for a pack never asked for.
EM_JS(int, mu_content_pack_progress, (const char* pack, int* arrived), {
    const state = Module.muPacks ? Module.muPacks.get(UTF8ToString(pack)) : undefined;
    if (!state) {
        return -1;
    }
    HEAP32[arrived >> 2] = state.arrived;
    if (state.arrived >= state.total) {
        Module.muPacks.delete(UTF8ToString(pack));
    }
    return state.total;
});
// clang-format on

std::map<std::string, std::set<std::string>> ReadLists(const char* path)
{
    const std::unique_ptr<char, decltype(&std::free)> text(mu_content_pack_list_text(path), &std::free);
    return text ? Content::Audit::ParseLists(text.get()) : std::map<std::string, std::set<std::string>>{};
}

std::optional<int> NumberAfter(std::string_view text, std::string_view prefix)
{
    if (!text.starts_with(prefix))
    {
        return std::nullopt;
    }
    text.remove_prefix(prefix.size());
    int number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc() || end != text.data() + text.size())
    {
        return std::nullopt;
    }
    return number;
}

// A music file's name as its pack names it (kMusicPackPrefix).
std::string MusicTrackOf(std::string_view storedPath)
{
    const std::size_t start = storedPath.find_last_of('/') + 1;
    const std::size_t end = std::min(storedPath.find_last_of('.'), storedPath.size());
    std::string track;
    for (std::size_t i = start; i < end; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(storedPath[i]);
        track += SDL_isalnum(c) ? static_cast<char>(SDL_tolower(c)) : '_';
    }
    return track;
}

std::string LowerCase(std::string_view text)
{
    std::string lower(text);
    for (char& c : lower)
    {
        c = static_cast<char>(SDL_tolower(static_cast<unsigned char>(c)));
    }
    return lower;
}

std::string JoinLines(const std::vector<std::string>& lines)
{
    std::string joined;
    for (const std::string& line : lines)
    {
        joined += line;
        joined += '\n';
    }
    return joined;
}
} // namespace

namespace Content::Http
{
Packs::Packs(StoredPath storedPath, Held held, FilesIn filesIn, void* content)
    : m_storedPath(std::move(storedPath)), m_held(std::move(held)), m_filesIn(std::move(filesIn)), m_content(content)
{
}

PackStatus Packs::Request(std::string_view pack)
{
    if (const auto ready = m_ready.find(pack); ready != m_ready.end())
    {
        // A track's file leaves memory once the game has read it (ContentSourceHttp.cpp): the next time it plays it
        // comes again, from the page's cache, instead of with a request that stops the game while it waits.
        if (!pack.starts_with(kMusicPackPrefix) || MissingFilesOf(pack).empty())
        {
            return {};
        }
        m_ready.erase(ready);
    }
    const std::string name(pack);
    if (!m_downloading.contains(pack))
    {
        const std::vector<std::string> files = MissingFilesOf(pack);
        if (files.empty())
        {
            m_ready.insert(name);
            return {};
        }
        SDL_Log("Content: downloading pack %s, %zu files", name.c_str(), files.size());
        mu_content_pack_download(m_content, name.c_str(), JoinLines(files).c_str());
        m_downloading.insert(name);
        return {.state = PackStatus::State::Pending, .progress = 0.0f};
    }
    int arrived = 0;
    const int total = mu_content_pack_progress(name.c_str(), &arrived);
    if (total > 0 && arrived < total)
    {
        return {.state = PackStatus::State::Pending, .progress = static_cast<float>(arrived) / total};
    }
    SDL_Log("Content: pack %s arrived", name.c_str());
    m_downloading.erase(name);
    m_ready.insert(name);
    return {};
}

std::vector<std::string> Packs::MissingFilesOf(std::string_view pack)
{
    std::vector<std::string> missing;
    for (const std::string& listed : ListedFilesOf(pack))
    {
        std::optional<std::string> stored = m_storedPath(listed);
        if (stored && !m_held(*stored))
        {
            missing.push_back(std::move(*stored));
        }
    }
    return missing;
}

std::set<std::string> Packs::ListedFilesOf(std::string_view pack)
{
    if (const std::optional<int> map = NumberAfter(pack, kMapPackPrefix))
    {
        char path[kMapListPathCapacity];
        SDL_snprintf(path, sizeof(path), kMapListFormat, *map);
        std::map<std::string, std::set<std::string>> lists = ReadLists(path);
        return std::move(lists[kMapListKey]);
    }
    if (const std::optional<int> monster = NumberAfter(pack, kMonsterPackPrefix))
    {
        const auto& lists = MonsterLists();
        const auto found = lists.find(std::to_string(*monster));
        return found == lists.end() ? std::set<std::string>{} : found->second;
    }
    if (pack.starts_with(kMusicPackPrefix))
    {
        return MusicFilesOf(pack.substr(kMusicPackPrefix.size()));
    }
    // Any other pack: its files are not in the lists, the game reads them itself.
    return {};
}

std::set<std::string> Packs::MusicFilesOf(std::string_view track)
{
    std::set<std::string> files;
    for (const std::string& stored : m_filesIn(kMusicFolder))
    {
        if (MusicTrackOf(stored) == track)
        {
            files.insert(LowerCase(stored));
        }
    }
    return files;
}

const std::map<std::string, std::set<std::string>>& Packs::MonsterLists()
{
    if (!m_monsterLists)
    {
        m_monsterLists = ReadLists(kMonsterListFile);
    }
    return *m_monsterLists;
}
} // namespace Content::Http
