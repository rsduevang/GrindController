#pragma once
#include <stdint.h>
#include <stdio.h>

namespace grind {
enum class Language : uint8_t { Danish = 0, English = 1 };

struct Text {
    const char *settings, *language, *waterFirst, *beansFirst, *recipe;
    const char *tare, *confirm, *start, *stop, *water, *coffee;
    const char *timed, *byWeight, *ready, *grinding, *done;
    const char *scaleFault, *timeout, *cupMissing, *noFlow, *saveFailed;
    char decimal;
};

inline const Text& strings(Language lang) {
    static const Text da = {
        "Indstillinger", "Sprog", "Vand først", "Bønner først", "Opskrift",
        "Nulstil vægt", "Bekræft", "Start", "Stop", "Vand", "Kaffe",
        "Efter tid", "Efter vægt", "Klar", "Kværner", "Færdig",
        "Vægtfejl", "Tiden er gået", "Kop mangler", "Ingen kaffe", "Kan ikke gemme", ','
    };
    static const Text en = {
        "Settings", "Language", "Water first", "Beans first", "Recipe",
        "Tare", "Confirm", "Start", "Stop", "Water", "Coffee",
        "By time", "By weight", "Ready", "Grinding", "Done",
        "Scale error", "Time limit", "Cup missing", "No flow", "Save failed", '.'
    };
    return lang == Language::English ? en : da;
}

// Input is an already rounded, nonnegative display value in tenths of a gram.
inline bool formatGrams(char* out, size_t capacity, uint32_t tenths, Language lang) {
    const int n = snprintf(out, capacity, "%lu%c%u g",
        static_cast<unsigned long>(tenths / 10), strings(lang).decimal,
        static_cast<unsigned>(tenths % 10));
    return n >= 0 && static_cast<size_t>(n) < capacity;
}

// Pass an open Preferences namespace. The caller handles encoder events and drawing.
class LanguageMenu {
    Language saved = Language::Danish;
    Language choice = Language::Danish;
    bool configured = false;
public:
    template<class Store> void load(Store& prefs) {
        const uint8_t code = prefs.getUChar("language", 255);
        configured = code <= 1;
        saved = choice = code == 1 ? Language::English : Language::Danish;
    }
    bool needsSelection() const { return !configured; }
    Language active() const { return saved; }
    const char* label() const { return choice == Language::English ? "English" : "Dansk"; }
    const Text& preview() const { return strings(choice); }
    void turn() {
        choice = choice == Language::Danish ? Language::English : Language::Danish;
    }
    void cancel() { choice = saved; }
    template<class Store> bool confirm(Store& prefs) {
        if (configured && choice == saved) return true;
        if (prefs.putUChar("language", static_cast<uint8_t>(choice)) != 1) return false;
        saved = choice;
        configured = true;
        return true;
    }
};
} // namespace grind
