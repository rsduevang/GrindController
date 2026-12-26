#include "src/ota_policy.h"
#include <cassert>

int main() {
    grind::Version v;
    assert(grind::parseVersion("0.0.2", v));
    assert(!grind::parseVersion("0.01.2", v));
    assert(!grind::parseVersion("0.0.2-rc", v));
    assert(!grind::parseVersion("0.0.999999999999", v));
    assert(grind::upgradeAllowed("0.0.10", "0.0.2", "0.0.2", 1, 1));
    assert(!grind::upgradeAllowed("0.0.2", "0.0.2", "0.0.2", 1, 1));
    assert(!grind::upgradeAllowed("0.0.1", "0.0.2", "0.0.2", 1, 1));
    assert(!grind::upgradeAllowed("0.0.3", "0.0.2", "0.0.4", 1, 1));
    assert(!grind::upgradeAllowed("0.0.3", "0.0.2", "0.0.2", 1, 2));
    assert(grind::validHttpsUrl("https://192.168.1.1:8443/s3.bin"));
    assert(!grind::validHttpsUrl("http://example.org/s3.bin"));
    assert(!grind::validHttpsUrl("https://username:secret@example.org/s3.bin"));
    assert(!grind::validHttpsUrl("https:///s3.bin"));
    assert(!grind::validHttpsUrl("https://example.org/s3.bin#fragment"));
}
