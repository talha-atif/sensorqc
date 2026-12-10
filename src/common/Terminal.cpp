#include "common/Terminal.hpp"

#include <cstdlib>
#include <string_view>

#ifndef _WIN32
#include <unistd.h>  // isatty, STDOUT_FILENO (POSIX)
#endif

namespace sensorqc {

bool stdoutIsStyledTerminal() noexcept {
#ifdef _WIN32
    return false;
#else
    if (std::getenv("NO_COLOR") != nullptr) {
        return false;
    }
    if (const char* term = std::getenv("TERM");
        term != nullptr && std::string_view(term) == "dumb") {
        return false;
    }
    return isatty(STDOUT_FILENO) != 0;
#endif
}

}  // namespace sensorqc
