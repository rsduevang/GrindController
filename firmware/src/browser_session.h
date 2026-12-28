#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace grind {
constexpr int64_t browserSessionSeconds=30LL*24*60*60;
constexpr const char* browserCookieName="__Host-gc_owner=";
struct BrowserSession { int64_t issued=0,expires=0; uint8_t digest[32]{}; };
struct BrowserSessions { uint32_t schema=1; uint8_t ownerDigest[32]{}; BrowserSession entries[8]{}; };
inline bool sessionClockReady(int64_t now) { return now>=1735689600 && now<4102444800LL; }
inline bool sessionAlive(const BrowserSession& entry,int64_t now) {
    return sessionClockReady(now) && entry.issued<=now && now<entry.expires &&
        entry.issued>=1735689600 && entry.expires-entry.issued==browserSessionSeconds;
}
inline bool readBrowserCookie(const char* header,uint8_t token[32]) {
    if(!header || !token)return false;
    bool found=false;
    while(*header) {
        while(*header==' ' || *header=='\t')++header;
        const char* end=std::strchr(header,';');
        if(!end)end=header+std::strlen(header);
        const size_t prefix=std::strlen(browserCookieName);
        if(static_cast<size_t>(end-header)>=prefix && !std::strncmp(header,browserCookieName,prefix)) {
            if(found || end-header!=static_cast<int>(prefix+64))return false;
            constexpr char hex[]="0123456789abcdef";
            for(unsigned index=0;index<32;++index) {
                const char* high=std::strchr(hex,header[prefix+index*2]);
                const char* low=std::strchr(hex,header[prefix+index*2+1]);
                if(!high || !low)return false;
                token[index]=static_cast<uint8_t>(((high-hex)<<4)|(low-hex));
            }
            found=true;
        }
        if(!*end)break;
        header=end+1;
    }
    return found;
}
} // namespace grind
