#include "stdafx.h"
#ifdef KJH_ADD_INGAMESHOP_UI_SYSTEM
#include "ShopScriptText.h"

#include "Core/Content/ContentStore.h"
#include "GameShop/ShopListManager/Include.h"

#include <climits>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace GameShop::ScriptText
{
namespace
{
constexpr std::string_view kUtf8Mark = "\xEF\xBB\xBF";
constexpr std::string_view kUtf16LittleEndianMark = "\xFF\xFE";
constexpr wchar_t kByteOrderMark = 0xFEFF;
constexpr std::uint16_t kLineFeed = 0x000A;
constexpr std::uint16_t kCarriageReturn = 0x000D;
constexpr std::uint16_t kHighSurrogateFirst = 0xD800;
constexpr std::uint16_t kHighSurrogateLast = 0xDBFF;
constexpr std::uint16_t kLowSurrogateFirst = 0xDC00;
constexpr std::uint16_t kLowSurrogateLast = 0xDFFF;
constexpr char32_t kFirstSupplementaryCodePoint = 0x10000;
constexpr int kSurrogateBits = 10;

FILE_ENCODE DetectEncoding(std::string_view bytes)
{
    if (bytes.substr(0, kUtf8Mark.size()) == kUtf8Mark)
    {
        return FE_UTF8;
    }
    if (bytes.substr(0, kUtf16LittleEndianMark.size()) == kUtf16LittleEndianMark)
    {
        return FE_UNICODE;
    }
    return FE_ANSI;
}

std::uint16_t CodeUnitAt(std::string_view bytes, std::size_t index)
{
    return static_cast<std::uint16_t>(static_cast<unsigned char>(bytes[index]) |
                                      (static_cast<unsigned char>(bytes[index + 1]) << CHAR_BIT));
}

// UTF-16LE code units to wchar_t: as they are where wchar_t is 16 bits, joined into code points
// where it is 32.
std::wstring DecodeUtf16(std::string_view bytes)
{
    std::wstring text;
    for (std::size_t index = 0; index + 1 < bytes.size(); index += 2)
    {
        const std::uint16_t unit = CodeUnitAt(bytes, index);
#if WCHAR_MAX > 0xFFFF
        const bool hasNext = index + 3 < bytes.size();
        if (unit >= kHighSurrogateFirst && unit <= kHighSurrogateLast && hasNext)
        {
            const std::uint16_t low = CodeUnitAt(bytes, index + 2);
            if (low >= kLowSurrogateFirst && low <= kLowSurrogateLast)
            {
                const char32_t high = static_cast<char32_t>(unit - kHighSurrogateFirst) << kSurrogateBits;
                text.push_back(static_cast<wchar_t>(kFirstSupplementaryCodePoint + high + (low - kLowSurrogateFirst)));
                index += 2;
                continue;
            }
        }
#endif
        text.push_back(static_cast<wchar_t>(unit));
    }
    return text;
}

// FE_UTF8 as UTF-8, FE_ANSI in the system's code page (the shipped scripts are CP949).
std::wstring DecodeNarrow(std::string_view bytes, FILE_ENCODE encode)
{
    if (bytes.empty())
    {
        return {};
    }
    const UINT codePage = encode == FE_UTF8 ? CP_UTF8 : CP_ACP;
    const int length = static_cast<int>(bytes.size());
    const int wideLength = MultiByteToWideChar(codePage, 0, bytes.data(), length, nullptr, 0);
    if (wideLength <= 0)
    {
        return {};
    }
    std::wstring text(static_cast<std::size_t>(wideLength), L'\0');
    MultiByteToWideChar(codePage, 0, bytes.data(), length, text.data(), wideLength);
    return text;
}

std::vector<std::wstring> Utf16Lines(std::string_view bytes)
{
    std::vector<std::wstring> lines;
    std::size_t start = 0;
    while (start < bytes.size())
    {
        std::size_t end = start;
        while (end + 1 < bytes.size() && CodeUnitAt(bytes, end) != kLineFeed)
        {
            end += 2;
        }
        const std::size_t next = end + 2;
        if (end >= 2 + start && CodeUnitAt(bytes, end - 2) == kCarriageReturn)
        {
            end -= 2;
        }
        lines.push_back(DecodeUtf16(bytes.substr(start, end - start)));
        start = next;
    }
    return lines;
}

std::vector<std::wstring> NarrowLines(std::string_view bytes, FILE_ENCODE encode)
{
    std::vector<std::wstring> lines;
    std::size_t start = 0;
    while (start < bytes.size())
    {
        std::size_t end = bytes.find('\n', start);
        if (end == std::string_view::npos)
        {
            end = bytes.size();
        }
        std::string_view line = bytes.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        lines.push_back(DecodeNarrow(line, encode));
        start = end + 1;
    }
    return lines;
}
} // namespace

std::optional<std::string> Read(const std::wstring& path)
{
    return Content::ReadFile(std::filesystem::path(path));
}

bool Exists(const std::wstring& path)
{
    return Content::Probe(std::filesystem::path(path)) == Content::Found::File;
}

std::vector<std::wstring> Lines(const std::string& bytes)
{
    const FILE_ENCODE encode = DetectEncoding(bytes);
    std::vector<std::wstring> lines = encode == FE_UNICODE ? Utf16Lines(bytes) : NarrowLines(bytes, encode);

    // The byte order mark opens the first line; it is no part of the row.
    if (!lines.empty() && !lines.front().empty() && lines.front().front() == kByteOrderMark)
    {
        lines.front().erase(0, 1);
    }
    return lines;
}
} // namespace GameShop::ScriptText
#endif // KJH_ADD_INGAMESHOP_UI_SYSTEM
