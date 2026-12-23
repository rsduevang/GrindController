#pragma once
#include <stdint.h>
#include <stddef.h>
#include <initializer_list>

namespace diag {
constexpr uint32_t magic = 0x47434401; // GC diagnostic protocol 1
constexpr uint8_t ping = 1, pong = 2;
struct Frame {
    uint32_t signature, session, sequence;
    uint8_t kind, reserved[3];
};
static_assert(sizeof(Frame) == 16, "Unexpected frame padding");

inline bool accepts(const Frame &f, bool controller, uint32_t session, uint32_t sequence) {
    if (f.signature != magic || !f.sequence || f.reserved[0] || f.reserved[1] || f.reserved[2])
        return false;
    if (!controller) return f.kind == ping;
    return f.kind == pong && f.session == session && f.sequence == sequence;
}

inline bool memoryTest(volatile uint32_t *p, size_t count) {
    if (!p || !count) return false;
    for (uint32_t pattern : {0x55555555u, 0xaaaaaaaau}) {
        for (size_t i = 0; i < count; ++i) p[i] = pattern ^ i;
        for (size_t i = 0; i < count; ++i)
            if (p[i] != (pattern ^ i)) return false;
    }
    return true;
}
}
