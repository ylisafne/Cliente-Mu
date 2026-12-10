#include "Core/Utilities/Log/TargetLogSinks.h"

#include <spdlog/sinks/base_sink.h>

#include <cstdio>
#include <memory>
#include <mutex>
#include <string_view>

namespace
{
// The client's progress trail (CErrorReport) is logged by "core".
constexpr std::string_view kProgressLogger = "core";

// The browser's MuError.log is in the page's memory, where nobody reads it. So the progress trail and every error go
// to stderr too, which the page shows in the browser's console (and on the page with ?log, or under its loader while
// the game starts). Not the rest: a console line costs the page far more than a file line, and data warnings come by
// the thousand at start.
class BrowserConsoleSink final : public spdlog::sinks::base_sink<std::mutex>
{
protected:
    void sink_it_(const spdlog::details::log_msg& msg) override
    {
        if (msg.level < spdlog::level::err && std::string_view(msg.logger_name.data(), msg.logger_name.size()) !=
                                                   kProgressLogger)
        {
            return;
        }
        spdlog::memory_buf_t formatted;
        formatter_->format(msg, formatted);
        std::fwrite(formatted.data(), 1, formatted.size(), stderr);
        std::fflush(stderr);
    }

    void flush_() override
    {
        std::fflush(stderr);
    }
};
} // namespace

namespace mu::log
{
std::vector<spdlog::sink_ptr> TargetLogSinks()
{
    return {std::make_shared<BrowserConsoleSink>()};
}
} // namespace mu::log
