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
    assert(encoder.sample(0) == 0); // Halfway through a physical notch.
    assert(encoder.sample(2) == 0);
    assert(encoder.sample(3) == 1);
    assert(encoder.sample(2) == 0);
    assert(encoder.sample(0) == 0);
    assert(encoder.sample(1) == 0);
    assert(encoder.sample(3) == -1);
    for (uint8_t state : {1,0,1,3}) assert(encoder.sample(state) == 0); // Partial reversal.
    encoder.begin(0); // Starting between detents cannot produce a partial step.
    for (uint8_t state : {2,3,1,0,2}) assert(encoder.sample(state) == 0);
    assert(encoder.sample(3) == 1);
    for (uint8_t state : {1,2,3}) assert(encoder.sample(state) == 0); // Lost/invalid edge.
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
    assert(filtered.settle(22400) == 0);
    assert(filtered.settle(30000) == 0);
    // Reversal uses the same filter and must not require another notch.
    assert(filtered.sample(1,40000) == 0);
    assert(filtered.sample(3,45000) == 0);
    assert(filtered.settle(47000) == 0);
    // Queued edges retain their timing; rapid deliberate rotation is counted.
    int movements=0;
    uint32_t timestamp=50000;
    for (unsigned notch=0; notch<10; ++notch) {
        for (uint8_t state : {1,0,2,3}) {
            movements+=filtered.sample(state,timestamp);
            timestamp+=5000;
        }
    }
    movements+=filtered.settle(timestamp);
    assert(movements == 10);
    // Debounce elapsed-time arithmetic remains correct at micros wraparound.
    filtered.begin(3,UINT32_MAX-10000);
    assert(filtered.sample(1,UINT32_MAX-9000) == 0);
    assert(filtered.sample(0,UINT32_MAX-6000) == 0);
    assert(filtered.sample(2,UINT32_MAX-3000) == 0);
    assert(filtered.sample(3,UINT32_MAX-500) == 0);
    assert(filtered.settle(1600) == 1);
    // Recorded five clockwise / five counterclockwise physical notches on the
    // connected OLED/EC11, including short bounces. Identical AB repeats removed.
    const struct { uint32_t micros; uint8_t state; } captured[] = {
        {47221210u,1},{47293073u,0},{47341392u,2},{47352480u,3},
        {48150355u,1},{48198445u,0},{48226255u,2},{48239445u,3},
        {49096308u,1},{49187816u,0},{49210306u,2},{49210311u,0},{49210315u,2},{49223464u,3},
        {50209635u,1},{50292487u,0},{50316089u,2},{50335512u,3},
        {51153074u,1},{51225011u,0},{51253462u,2},{51274892u,3},
        {59648882u,2},{59719449u,0},{59743975u,1},{59779290u,3},
        {60728299u,2},{60790323u,0},{60804907u,1},{60818859u,3},
        {61713004u,2},{61776297u,0},{61800656u,1},{61818595u,3},
        {62839600u,2},{62879865u,0},{62906718u,1},{62906722u,0},{62906735u,1},{62925953u,3},
        {63839030u,2},{63873552u,0},{63905489u,1},{63928529u,3}
    };
    filtered.begin(3,47000000);
    unsigned clockwise=0,counterclockwise=0;
    for (const auto& edge : captured) {
        const int movement=filtered.sample(edge.state,edge.micros);
        if(movement>0)++clockwise;
        if(movement<0)++counterclockwise;
    }
    const int finalMovement=filtered.settle(64000000);
    if(finalMovement>0)++clockwise;
    if(finalMovement<0)++counterclockwise;
    assert(clockwise==5 && counterclockwise==5);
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
