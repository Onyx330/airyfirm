#pragma once
#ifdef _WIN32
#include <string.h>
#define strcasecmp _stricmp
#else
#include_next <strings.h>
#endif
