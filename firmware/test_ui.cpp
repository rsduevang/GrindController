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
