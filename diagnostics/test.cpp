#include "src/checks.h"
#include <cassert>
int main() {
    using namespace diag;
    uint32_t mem[64];
    assert(memoryTest(mem, 64) && !memoryTest(nullptr, 64));
    Frame f{magic, 123, 42, ping, {}};
    assert(accepts(f, false, 0, 0) && !accepts(f, true, 123, 42));
    f.kind = pong;
    assert(accepts(f, true, 123, 42) && !accepts(f, false, 0, 0));
    assert(!accepts(f, true, 123, 41) && !accepts(f, true, 12, 42));
    f.signature++;
    assert(!accepts(f, true, 123, 42));
    f = {magic, 1, 0, ping, {}};
    assert(!accepts(f, false, 0, 0));
}
