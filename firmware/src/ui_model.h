#pragma once
#include <cstdint>

namespace grind {
enum class Push { none, click, hold };
class DebouncedPush {
    bool initialized = false, raw = false, stable = false, armed = false, held = false;
    uint32_t changed = 0, pressed = 0;
public:
    Push sample(bool down, uint32_t now, bool enabled = true) {
        if (!initialized) { initialized = true; raw = stable = down; changed = now; armed = !down; }
        if (down != raw) { raw = down; changed = now; }
        if (!enabled) { armed = false; held = true; }
        if (stable != raw && static_cast<uint32_t>(now - changed) >= 30) {
            stable = raw;
            if (stable) { pressed = now; held = false; }
            else {
                const bool click = armed && !held;
                armed = true; held = false;
                if (enabled && click) return Push::click;
            }
        }
        if (enabled && !stable && !raw) armed = true;
        if (enabled && stable && armed && !held && static_cast<uint32_t>(now - pressed) >= 2000) {
            held = true;
            return Push::hold;
        }
        return Push::none;
    }
};

class Quadrature {
    uint8_t previous = 3;
    int quarters = 0;
    bool armed = true;
public:
    void begin(uint8_t state) { previous = state & 3; quarters = 0; armed = previous == 3; }
    int sample(uint8_t state) {
        constexpr int8_t delta[] = {0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
        state &= 3;
        const uint8_t before = previous;
        previous = state;
        if ((before ^ state) == 3 || !armed) {
            quarters = 0; armed = state == 3; return 0;
        }
        quarters += delta[(before << 2) | state];
        // Captured physical notches return to 11 after all four transitions.
        // Emit only at that detent: partial travel/reversal cannot move a menu.
        if (state == 3) {
            const int movement = quarters == 4 ? 1 : quarters == -4 ? -1 : 0;
            quarters = 0;
            return movement;
        }
        return 0;
    }
};

// Mechanical contacts and separate GPIO reads can briefly report a false AB
// state. Preserve edge timestamps so a delayed task still debounces the actual
// signal timing, rather than treating an entire queued burst as stable input.
class DebouncedQuadrature {
    Quadrature decoder;
    uint8_t raw = 3, stable = 3;
    uint32_t changed = 0;
public:
    void begin(uint8_t state, uint32_t now) {
        raw = stable = state & 3; changed = now; decoder.begin(stable);
    }
    int settle(uint32_t now) {
        if (stable == raw || static_cast<uint32_t>(now - changed) < 2000) return 0;
        stable = raw;
        return decoder.sample(stable);
    }
    int sample(uint8_t state, uint32_t now) {
        const int movement = settle(now);
        state &= 3;
        if (state != raw) { raw = state; changed = now; }
        return movement;
    }
};

struct UiPreferences {
    uint32_t schema = 1;
    uint16_t ratioTenths = 600;
    uint8_t lighter = 10, stronger = 10, language = 1;
    bool valid() const {
        return schema == 1 && ratioTenths >= 100 && ratioTenths <= 2000 && ratioTenths % 5 == 0 &&
               lighter <= 50 && stronger <= 50 && language <= 1;
    }
};

// Whole-number arithmetic keeps ratio/strength precision until the displayed
// tenth of a gram. Invalid inputs and unrepresentable outputs fail explicitly.
inline bool brewTarget(uint32_t inputTenths, uint16_t ratioTenths, int adjustment,
                       bool waterFirst, uint32_t& resultTenths) {
    if (!ratioTenths || adjustment <= -100 || adjustment > 100) return false;
    const uint64_t ratio = static_cast<uint64_t>(ratioTenths) * (100 + adjustment);
    const uint64_t numerator = waterFirst ? static_cast<uint64_t>(inputTenths) * ratio : static_cast<uint64_t>(inputTenths) * 1000000;
    const uint64_t denominator = waterFirst ? 1000000 : ratio;
    const uint64_t result = (numerator + denominator / 2) / denominator;
    if (result > UINT32_MAX) return false;
    resultTenths = static_cast<uint32_t>(result);
    return true;
}
} // namespace grind
