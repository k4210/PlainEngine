#include "log.h"

#if LOG_ENABLED

#include <array>
#include <cassert>
#include <cstddef>
#include <string_view>
#include <unordered_map>

namespace PlainEngine
{
    namespace
    {
        std::unordered_map<StringId, LogPriority>& GetMinimumPriorities()
        {
            static std::unordered_map<StringId, LogPriority> minimumPriorities;
            return minimumPriorities;
        }
    }

    void LogSettings::SetMinimalPriorityUnsafe(StringId channel, LogPriority priority)
    {
        GetMinimumPriorities()[channel] = priority;
    }

    LogPriority LogSettings::MinimalPriority(StringId channel)
    {
        const auto& minimumPriorities = GetMinimumPriorities();
        const auto setting = minimumPriorities.find(channel);
        return setting == minimumPriorities.end()
            ? LogPriority::log
            : setting->second;
    }

    std::size_t ApplyTruncationMarker(
        std::array<char, kLogBufferSize>& buffer,
        std::size_t startOffset,
        std::size_t available)
    {
        const std::string_view kTruncationMarker{"..."};

        const std::size_t markerSize = available < kTruncationMarker.size()
            ? available
            : kTruncationMarker.size();
        const std::size_t markerStart = startOffset + available - markerSize;

        for (std::size_t index = 0; index < markerSize; ++index)
        {
            buffer[markerStart + index] = kTruncationMarker[index];
        }

        return startOffset + available;
    }

    std::size_t AppendLogPrefix(
        StringId channel,
        LogPriority priority,
        std::array<char, kLogBufferSize>& buffer)
    {
        const char* priorityName = "Log";
        switch (priority)
        {
        case LogPriority::log:
            break;
        case LogPriority::info:
            priorityName = "Info";
            break;
        case LogPriority::warning:
            priorityName = "Warning";
            break;
        case LogPriority::error:
            priorityName = "Error";
            break;
        case LogPriority::breakExecution:
            priorityName = "Break";
            break;
        }

        std::size_t length = 0;
        const auto appendText = [&buffer, &length](
            std::string_view text, char before, char after)
        {
            const std::size_t decorationSize =
                (before != '\0') + (after != '\0');
            assert(length + text.size() + decorationSize < buffer.size());

            if (before != '\0')
            {
                buffer[length++] = before;
            }
            for (const char character : text)
            {
                buffer[length++] = character;
            }
            if (after != '\0')
            {
                buffer[length++] = after;
            }
        };

        appendText(priorityName, '[', ']');
        if (channel)
        {
            appendText(channel.view(), '[', ']');
        }
        buffer[length++] = ' ';
        return length;
    }
}

#endif
