#include "src/browser_session.h"
#include <cassert>
#include <string>
int main() {
    using namespace grind;
    const std::string hex="000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
    const std::string cookie=std::string(browserCookieName)+hex;
    uint8_t token[32]{};
    assert(readBrowserCookie(cookie.c_str(),token));
    for(unsigned index=0;index<32;++index)assert(token[index]==index);
    assert(readBrowserCookie(("other=x; "+cookie+"; final=y").c_str(),token));
    assert(!readBrowserCookie((cookie+"; "+cookie).c_str(),token));
    assert(!readBrowserCookie(("x"+cookie).c_str(),token));
    assert(!readBrowserCookie((cookie+"x").c_str(),token));
    assert(!readBrowserCookie((cookie.substr(0,cookie.size()-1)+"z").c_str(),token));
    assert(!readBrowserCookie("",token));
    BrowserSession entry;
    entry.issued=1800000000;entry.expires=entry.issued+browserSessionSeconds;
    assert(sessionAlive(entry,entry.issued));
    assert(sessionAlive(entry,entry.expires-1));
    assert(!sessionAlive(entry,entry.issued-1));
    assert(!sessionAlive(entry,entry.expires));
    assert(!sessionAlive(entry,0));
    ++entry.expires;assert(!sessionAlive(entry,entry.issued));
}
