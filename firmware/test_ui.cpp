#include "src/ui_model.h"
#include <cassert>
#include <initializer_list>

int main() {
    using namespace grind;
    DebouncedPush button;
    assert(button.sample(false,0) == Push::none);
    assert(button.sample(true,10) == Push::none);
    assert(button.sample(false,20) == Push::none); // Contact bounce is not a click.
    assert(button.sample(true,50) == Push::none);
    assert(button.sample(true,80) == Push::none);
    assert(button.sample(true,2080) == Push::hold);
    assert(button.sample(false,2100) == Push::none);
    assert(button.sample(false,2130) == Push::none); // Hold release cannot select Settings.
    assert(button.sample(true,2200) == Push::none);
    assert(button.sample(true,2230) == Push::none);
    assert(button.sample(false,2300) == Push::none);
    assert(button.sample(false,2330) == Push::click);
    DebouncedPush bootHeld;
    bootHeld.sample(true,0);
    assert(bootHeld.sample(true,3000) == Push::none);
    bootHeld.sample(false,3010);
    assert(bootHeld.sample(false,3040) == Push::none);
    Quadrature encoder;
    for (uint8_t state : {1,3,1}) assert(encoder.sample(state) == 0);
    assert(encoder.sample(0) == 1); // First physical notch, with bounce cancelled.
    assert(encoder.sample(2) == 0);
    assert(encoder.sample(3) == 1);
    assert(encoder.sample(2) == 0);
    assert(encoder.sample(0) == -1);
    assert(encoder.sample(1) == 0);
    assert(encoder.sample(3) == -1);
    DebouncedQuadrature filtered;
    filtered.begin(3,0);
    // A false complete cycle within a contact-bounce burst must not move.
    for (unsigned repeat=0; repeat<3; ++repeat) {
        const uint32_t start=1000+repeat*500;
        assert(filtered.sample(1,start) == 0);
        assert(filtered.sample(0,start+100) == 0);
        assert(filtered.sample(2,start+200) == 0);
        assert(filtered.sample(3,start+300) == 0);
    }
    assert(filtered.settle(5000) == 0);
    // A slow notch with bounce at both edges emits exactly once.
    assert(filtered.sample(1,10000) == 0);
    assert(filtered.sample(3,10100) == 0);
    assert(filtered.sample(1,10400) == 0);
    assert(filtered.settle(12400) == 0);
    assert(filtered.sample(0,20000) == 0);
    assert(filtered.sample(1,20100) == 0);
    assert(filtered.sample(0,20400) == 0);
    assert(filtered.settle(22400) == 1);
    assert(filtered.settle(30000) == 0);
    // Reversal uses the same filter and must not require another notch.
    assert(filtered.sample(1,40000) == 0);
    assert(filtered.sample(3,45000) == 0);
    assert(filtered.settle(47000) == -1);
    // Queued edges retain their timing; rapid deliberate rotation is counted.
    int movements=0;
    uint32_t timestamp=50000;
    for (unsigned notch=0; notch<10; ++notch) {
        const uint8_t middle=notch%2 ? 2 : 1;
        const uint8_t end=notch%2 ? 3 : 0;
        movements+=filtered.sample(middle,timestamp);
        movements+=filtered.sample(end,timestamp+5000);
        timestamp+=10000;
    }
    movements+=filtered.settle(timestamp);
    assert(movements == 10);
    // Debounce elapsed-time arithmetic remains correct at micros wraparound.
    filtered.begin(3,UINT32_MAX-4000);
    assert(filtered.sample(1,UINT32_MAX-3000) == 0);
    assert(filtered.sample(0,UINT32_MAX-500) == 0);
    assert(filtered.settle(1600) == 1);
    UiPreferences preferences;
    assert(preferences.valid()); preferences.ratioTenths = 0; assert(!preferences.valid());
    uint32_t target = 0;
    assert(brewTarget(5000,600,0,true,target) && target == 300);
    assert(brewTarget(372,600,0,false,target) && target == 6200);
    assert(brewTarget(5000,600,-10,true,target) && target == 270);
    assert(brewTarget(5000,600,15,true,target) && target == 345);
    assert(!brewTarget(5000,0,0,true,target));
    assert(!brewTarget(5000,600,-100,false,target));
    assert(!brewTarget(UINT32_MAX,1,0,false,target));
}
