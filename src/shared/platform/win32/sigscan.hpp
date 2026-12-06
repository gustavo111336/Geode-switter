#pragma once

#if defined(_WIN32) || defined(GEODE_IS_WINDOWS)
#include <Windows.h>
#include <string>
#include <vector>

namespace gd::sigscan {
    struct Opcode {
        std::string address;
        std::string enabled;
        std::string disabled;
    };

    uintptr_t findPattern(uintptr_t start, const char* pattern);
    uintptr_t findPattern(const char* module, const char* pattern);
}
#else
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gd::sigscan {
    struct Opcode {
        std::string address;
        std::string enabled;
        std::string disabled;
        uintptr_t addr = 0;
        std::vector<uint8_t> onBytes;
        std::vector<uint8_t> offBytes;
    };

    inline uintptr_t findPattern(uintptr_t, const char*) { return 0; }
    inline uintptr_t findPattern(const char*, const char*) { return 0; }
}
#endif
