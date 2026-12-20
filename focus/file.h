#ifndef SC_FILE_H
#define SC_FILE_H
#include <errno.h>
#include <stdio.h>
#include <locale.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <wchar.h>
#include <share.h>
#include <sys/stat.h>
typedef wchar_t PathChar;
#else
#ifdef __APPLE__
#include <xlocale.h>
#endif
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
typedef char PathChar;
#endif
#endif
