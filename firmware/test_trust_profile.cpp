#include "src/trust_profile.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
    const char* hash="5705037a8c35f39f22330067955675ffd2ac0224988a05d57d5783d00cbf626c";
    char output[4096],repeat[4096];
    assert(grind::buildTrustProfile("AQIDBA==",hash,output,sizeof(output)));
    assert(grind::buildTrustProfile("AQIDBA==",hash,repeat,sizeof(repeat)));
    assert(std::strcmp(output,repeat)==0);
    FILE* file=std::fopen("/tmp/grind-trust-profile.mobileconfig","wb");
    assert(file);
    assert(std::fwrite(output,1,std::strlen(output),file)==std::strlen(output));
    std::fclose(file);
    assert(!grind::buildTrustProfile("AQIDBA==",hash,output,32));
    assert(!grind::buildTrustProfile("AQIDBA==","short",output,sizeof(output)));
    assert(!grind::buildTrustProfile("</data><key>PayloadType</key>",hash,output,sizeof(output)));
    assert(!grind::buildTrustProfile("",hash,output,sizeof(output)));
    assert(!grind::buildTrustProfile("AQIDBA==",hash,nullptr,0));
}
