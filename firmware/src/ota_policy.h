#pragma once

#include <cstdint>
#include <cstring>

namespace grind {

struct Version {
    uint32_t parts[3]{};
};

inline bool parseVersion(const char* text, Version& result) {
    if (!text) return false;
    for (unsigned index = 0; index < 3; ++index) {
        if (*text < '0' || *text > '9') return false;
        if (*text == '0' && text[1] >= '0' && text[1] <= '9') return false;
        uint32_t value = 0;
        do {
            if (value > 99999) return false;
            value = value * 10 + static_cast<unsigned>(*text++ - '0');
        } while (*text >= '0' && *text <= '9');
        result.parts[index] = value;
        if (index < 2 && *text++ != '.') return false;
    }
    return *text == '\0';
}

inline int compare(const Version& left, const Version& right) {
    for (unsigned index = 0; index < 3; ++index) {
        if (left.parts[index] < right.parts[index]) return -1;
        if (left.parts[index] > right.parts[index]) return 1;
    }
    return 0;
}

inline bool upgradeAllowed(const char* candidate, const char* current,
                           const char* minimum, uint32_t newSecurityVersion,
                           uint32_t currentSecurityVersion) {
    Version next, running, floor;
    return parseVersion(candidate, next) && parseVersion(current, running) &&
           parseVersion(minimum, floor) && compare(next, running) > 0 &&
           compare(next, floor) >= 0 && newSecurityVersion >= currentSecurityVersion;
}

inline bool validHttpsUrl(const char* url) {
    if (!url || std::strncmp(url, "https://", 8) != 0) return false;
    const char* host = url + 8;
    const char* path = std::strchr(host, '/');
    if (!path || path == host || path[1] == '\0') return false;
    for (const char* p = host; p < path; ++p) {
        if (*p == '@' || *p == '?' || *p == '#' || *p == '\\') return false;
    }
    for (const char* p = host; *p; ++p) {
        if (static_cast<unsigned char>(*p) <= 32 || *p == '#' || *p == '\\') return false;
    }
    return true;
}

} // namespace grind
