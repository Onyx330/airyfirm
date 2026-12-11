#pragma once

#include <stddef.h>

/* A future clean stream uses the already allocated base stem. The caller must
 * reserve both paths before opening either muxer. This helper only constructs
 * names; it must never be mistaken for a second video path. */
int airyfirm_clean_path(const char *base, char *out, size_t out_size);
int airyfirm_clean_preview(const char *base, char *out, size_t out_size);
int airyfirm_pair_base(const char *clean, char *out, size_t out_size);
