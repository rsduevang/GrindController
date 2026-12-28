#pragma once
#include <cstdint>

namespace grind {
enum class UiView { text, qrNormal, qrSetup, accessNormal, accessSetup, hotspot, networkS3, networkC3, versions, certificate };
struct UiFrame { UiView view = UiView::text; char lines[5][96]{}; };
void startMenu();
void serviceMenu();
void traceEncoder();
void menuFrame(UiFrame& frame);
bool uiAllowsUpdate();
const char* menuScreenName();
unsigned menuSelection();
const char* normalBrowserUrl();
const char* ownerCaCertificate();
const char* ownerCaFingerprint();
bool installOwnerCertificate(const char* certificate, const char* ca);
bool signOutAllBrowsers();
} // namespace grind
