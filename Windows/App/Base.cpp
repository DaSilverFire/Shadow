#include "Base.hpp"
#include <cstdarg>

namespace win {
bool taking_notes = false;
void note(const char *format, ...) {
    if (!taking_notes)
        return;
    static std::mutex lock;
    static FILE *file = [] {
        if (FILE *f = _wfopen((folderOf(thisFile()) + L"Shadow.log").c_str(), L"w"))
            return f;
        wchar_t folder[MAX_PATH + 1] = {};
        GetTempPathW(MAX_PATH, folder);
        return _wfopen((wstring(folder) + L"Shadow.log").c_str(), L"w");
    }();
    static const double began = now();
    char line[1200];
    va_list list;
    va_start(list, format);
    std::vsnprintf(line, sizeof line, format, list);
    va_end(list);
    const std::lock_guard<std::mutex> hold(lock);
    if (file) {
        std::fprintf(file, "%9.3f  %s\n", now() - began, line);
        std::fflush(file);
    }
}
} // namespace win
