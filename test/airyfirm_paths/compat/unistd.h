#pragma once
#ifdef _WIN32
#include <io.h>
#define unlink _unlink
#define access _access
#ifndef F_OK
#define F_OK 0
#endif
#else
#include_next <unistd.h>
#endif
