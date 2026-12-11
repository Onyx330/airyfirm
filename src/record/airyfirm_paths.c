#include "airyfirm_paths.h"

#include <string.h>

static int copy_stem(const char *input, size_t stem_len, const char *ending,
                     char *out, size_t out_size) {
    size_t ending_len = strlen(ending);
    if (out == NULL || out_size <= ending_len ||
        stem_len > out_size - ending_len - 1)
        return -1;
    memcpy(out, input, stem_len);
    memcpy(out + stem_len, ending, ending_len + 1);
    return 0;
}

static int variant_path(const char *base, const char *extension,
                        const char *ending, char *out, size_t out_size) {
    if (base == NULL || out == NULL || base == out)
        return -1;
    const char *slash = strrchr(base, '/');
    const char *name = slash ? slash + 1 : base;
    const char *dot = strrchr(name, '.');
    if (name[0] == '\0' || dot == NULL || strcmp(dot, extension) != 0 ||
        strstr(base, "..") != NULL || strchr(base, '\\') != NULL)
        return -1;
    size_t stem_len = (size_t)(dot - base);
    if (stem_len == (size_t)(name - base))
        return -1;
    return copy_stem(base, stem_len, ending, out, out_size);
}

int airyfirm_clean_path(const char *base, char *out, size_t out_size) {
    return variant_path(base, ".ts", "_no_osd.ts", out, out_size);
}

int airyfirm_clean_preview(const char *base, char *out, size_t out_size) {
    return variant_path(base, ".jpg", "_no_osd.jpg", out, out_size);
}

int airyfirm_pair_base(const char *clean, char *out, size_t out_size) {
    static const char suffix[] = "_no_osd.ts";
    if (clean == NULL || out == NULL || clean == out)
        return -1;
    const char *slash = strrchr(clean, '/');
    const char *name = slash ? slash + 1 : clean;
    size_t len = strlen(clean);
    size_t suffix_len = sizeof(suffix) - 1;
    if (len <= suffix_len || strstr(clean, "..") != NULL ||
        strchr(clean, '\\') != NULL ||
        strcmp(clean + len - suffix_len, suffix) != 0 ||
        len - suffix_len <= (size_t)(name - clean))
        return -1;
    return copy_stem(clean, len - suffix_len, ".ts", out, out_size);
}
