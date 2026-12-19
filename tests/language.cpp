#include "../include/Language.h"
#include <cassert>
#include <cstring>

struct Memory {
    uint8_t code = 255;
    bool writable = true;
    unsigned writes = 0;
    uint8_t getUChar(const char*, uint8_t fallback) { return code == 255 ? fallback : code; }
    size_t putUChar(const char*, uint8_t value) {
        if (!writable) return 0;
        ++writes;
        code = value;
        return 1;
    }
};

int main() {
    using namespace grind;
    Memory store;
    LanguageMenu menu;
    menu.load(store);
    assert(menu.needsSelection() && !strcmp(menu.label(), "Dansk"));
    assert(menu.confirm(store) && !menu.needsSelection());
    char out[20];
    assert(formatGrams(out, sizeof out, 372, menu.active()) && !strcmp(out, "37,2 g"));
    assert(!formatGrams(out, 3, 372, menu.active()));
    menu.turn();
    assert(!strcmp(menu.preview().language, "Language"));
    menu.cancel();
    assert(!strcmp(menu.preview().beansFirst, "Bønner først"));
    assert(menu.confirm(store) && store.writes == 1);
    menu.turn();
    store.writable = false;
    assert(!menu.confirm(store) && menu.active() == Language::Danish);
    store.writable = true;
    assert(menu.confirm(store));
    LanguageMenu reboot;
    reboot.load(store);
    assert(!reboot.needsSelection() && reboot.active() == Language::English);
    assert(formatGrams(out, sizeof out, 372, reboot.active()) && !strcmp(out, "37.2 g"));
    reboot.turn();
    assert(reboot.confirm(store) && store.code == 0);
    store.code = 7;
    reboot.load(store);
    assert(reboot.needsSelection() && reboot.active() == Language::Danish);
}
