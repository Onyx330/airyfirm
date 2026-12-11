#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#ifdef AIRYFIRM_TEST_DIRENT_STUB
#include <dirent.h>
/* TinyCC's Windows headers declare POSIX directory calls but do not ship
 * implementations. This test exercises candidate and delete, not scan. */
DIR *opendir(const char *path) { (void)path; return NULL; }
struct dirent *readdir(DIR *dir) { (void)dir; return NULL; }
int closedir(DIR *dir) { (void)dir; return 0; }
#endif
#endif

#include "../../src/record/rolling.h"

static void create(const char *path) {
    FILE *fp = fopen(path, "wb");
    assert(fp != NULL);
    assert(fclose(fp) == 0);
}

int main(void) {
    assert(rolling_is_candidate("hdz_0042_no_osd.ts"));
    assert(rolling_is_candidate("hdz_0042-Race_no_osd.ts"));
    assert(rolling_is_candidate("20261211-123456_no_osd.ts"));
    assert(!rolling_is_candidate("hdz_0042_no_osd_no_osd.ts"));
    assert(!rolling_is_candidate("hot_hdz_0042_no_osd.ts"));

#ifdef _WIN32
    char dir[96];
    assert(snprintf(dir, sizeof(dir), "airyfirm-roll-%lu", (unsigned long)GetCurrentProcessId()) < (int)sizeof(dir));
    assert(CreateDirectoryA(dir, NULL));
#else
    char dir[] = "/tmp/airyfirm-roll-XXXXXX";
    assert(mkdtemp(dir) != NULL);
#endif
    char prefix[96], video[128], preview[128], foreign[128];
    assert(snprintf(prefix, sizeof(prefix), "%s/", dir) < (int)sizeof(prefix));
    assert(snprintf(video, sizeof(video), "%shdz_0042_no_osd.ts", prefix) < (int)sizeof(video));
    assert(snprintf(preview, sizeof(preview), "%shdz_0042_no_osd.jpg", prefix) < (int)sizeof(preview));
    assert(snprintf(foreign, sizeof(foreign), "%sforeign.ts", prefix) < (int)sizeof(foreign));
    create(video);
    create(preview);
    create(foreign);
    assert(rolling_delete_clip(prefix, "hdz_0042_no_osd.ts") == 0);
    assert(access(video, F_OK) != 0);
    assert(access(preview, F_OK) != 0);
    assert(access(foreign, F_OK) == 0);
    assert(rolling_delete_clip(prefix, "foreign.ts") != 0);
    assert(unlink(foreign) == 0);
    assert(rmdir(dir) == 0);
    return 0;
}
