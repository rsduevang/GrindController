#pragma once
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace grind {
// Only public certificate bytes and their fingerprint enter this builder.
inline bool buildTrustProfile(const char* caBase64, const char* sha256, char* output, size_t capacity) {
    if (!caBase64 || !sha256 || !output || !capacity || !*caBase64 || std::strlen(sha256)!=64) return false;
    for (const char* p=sha256;*p;++p)
        if (!std::strchr("0123456789abcdefABCDEF",*p)) return false;
    for (const char* p=caBase64;*p;++p)
        if (!std::strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=",*p)) return false;
    // Stable custom UUIDs (version 8), distinct for the profile and certificate.
    char profileUuid[37], certificateUuid[37];
    for (unsigned index=0;index<2;++index) {
        const char* hex=sha256+index*32;
        std::snprintf(index?certificateUuid:profileUuid,37,"%.8s-%.4s-8%.3s-8%.3s-%.12s",
            hex,hex+8,hex+13,hex+17,hex+20);
    }
    const int length=std::snprintf(output,capacity,
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">"
        "<plist version=\"1.0\"><dict>"
        "<key>PayloadType</key><string>Configuration</string>"
        "<key>PayloadVersion</key><integer>1</integer>"
        "<key>PayloadIdentifier</key><string>local.grindcontroller.https.trust</string>"
        "<key>PayloadUUID</key><string>%s</string>"
        "<key>PayloadDisplayName</key><string>GrindController Local HTTPS</string>"
        "<key>PayloadDescription</key><string>Public certificate for this controller. Verify its fingerprint with the OLED before enabling trust.</string>"
        "<key>PayloadContent</key><array><dict>"
        "<key>PayloadType</key><string>com.apple.security.root</string>"
        "<key>PayloadVersion</key><integer>1</integer>"
        "<key>PayloadIdentifier</key><string>local.grindcontroller.https.ca</string>"
        "<key>PayloadUUID</key><string>%s</string>"
        "<key>PayloadDisplayName</key><string>GrindController Local CA</string>"
        "<key>PayloadCertificateFileName</key><string>GrindController-Local-CA.cer</string>"
        "<key>PayloadContent</key><data>%s</data>"
        "</dict></array></dict></plist>",profileUuid,certificateUuid,caBase64);
    return length>0 && static_cast<size_t>(length)<capacity;
}
} // namespace grind
