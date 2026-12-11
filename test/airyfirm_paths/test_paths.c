#include <assert.h>
#include <string.h>

#include "../../src/record/airyfirm_paths.h"

int main(void) {
    char clean[96];
    char base[96];
    assert(airyfirm_clean_path("hdz_0042.ts", clean, sizeof(clean)) == 0);
    assert(strcmp(clean, "hdz_0042_no_osd.ts") == 0);
    assert(airyfirm_pair_base(clean, base, sizeof(base)) == 0);
    assert(strcmp(base, "hdz_0042.ts") == 0);
    assert(airyfirm_clean_path("/DCIM/100HDZRO/hdz_0042-Race.ts", clean, sizeof(clean)) == 0);
    assert(strcmp(clean, "/DCIM/100HDZRO/hdz_0042-Race_no_osd.ts") == 0);
    assert(airyfirm_clean_path("20261211-123456.ts", clean, sizeof(clean)) == 0);
    assert(strcmp(clean, "20261211-123456_no_osd.ts") == 0);
    assert(airyfirm_clean_preview("hdz_0042.jpg", clean, sizeof(clean)) == 0);
    assert(strcmp(clean, "hdz_0042_no_osd.jpg") == 0);
    assert(airyfirm_clean_path("hdz_0042.mp4", clean, sizeof(clean)) != 0);
    assert(airyfirm_clean_path("../escape.ts", clean, sizeof(clean)) != 0);
    assert(airyfirm_clean_path("hdz_0042.ts", clean, 8) != 0);
    assert(airyfirm_pair_base("hdz_0042.ts", base, sizeof(base)) != 0);
    return 0;
}
