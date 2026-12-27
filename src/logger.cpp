#include "logger.h"
#include "raylib.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace
{
    void CustomLog(int level, const char* format, std::va_list args)
    {
        // Ignore known GLTF model warnings
        if (level == LOG_WARNING)
        {
            if (std::strstr(format, "No more than 2 texture coordinates"))
                return;

            if (std::strstr(format, "can only load one skin"))
                return;
        }

        const char* label;

        switch (level)
        {
            case LOG_INFO:
            case LOG_DEBUG:
                return;

            case LOG_TRACE:   label = "TRACE";   break;
            case LOG_WARNING: label = "WARNING"; break;
            case LOG_ERROR:   label = "ERROR";   break;
            case LOG_FATAL:   label = "FATAL";   break;
            default:          label = "LOG";     break;
        }

        std::printf("%s: ", label);
        std::vprintf(format, args);
        std::putchar('\n');
        std::fflush(stdout);
    }
}

void Logger::Init()
{
    SetTraceLogLevel(LOG_TRACE);
    SetTraceLogCallback(CustomLog);
}