#include "update.h"
#include <assert.h>
#include <stdio.h>
#define HASH "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define META "{\"draft\":false,\"prerelease\":false,\"tag_name\":\"v0.0.6\",\"assets\":[{\"name\":\"test.zip\"},{\"name\":\"A_Casa_Setup.exe\",\"state\":\"uploaded\",\"digest\":\"sha256:"
int main(void) {
    Release r;
    assert(newer("v0.0.6") && newer("0.0.10") && newer("v1.0.0"));
    assert(!newer("v0.0.1") && !newer("v0.0.2") && !newer("v0.0.3") && !newer("v0.0.4") && !newer("v0.0.5") && !newer("v0.0.6-beta") && !newer("v1/../2"));
    assert(release_info(META HASH "\"}]}",&r) && !strcmp(r.hash,HASH) && newer(r.tag));
    assert(!release_info(META "123\"}]}",&r));
    assert(!release_info("{\"draft\":true}",&r));
    assert(!release_info("{\"prerelease\":true}",&r));
    assert(!release_info(META,&r));
    puts("OK: versoes numericas, metadados e digest.");
}
