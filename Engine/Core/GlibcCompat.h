// Force-included on Linux/glibc builds (see CMakeLists.txt): keeps the binary loadable on older
// distributions (glibc >= 2.34: Debian 12, Ubuntu 22.04, Mint 21) when built on a newer system.
#pragma once
#include <features.h>
#if defined(__GLIBC__) && defined(__x86_64__)
// glibc 2.38+ redirects strtol/sscanf to __isoc23_* variants under _GNU_SOURCE; use the classic ones.
#undef __GLIBC_USE_C23_STRTOL
#define __GLIBC_USE_C23_STRTOL 0
#undef __GLIBC_USE_C2X_STRTOL
#define __GLIBC_USE_C2X_STRTOL 0
// fmodf gained a new symbol version in glibc 2.38; bind to the original one.
__asm__(".symver fmodf,fmodf@GLIBC_2.2.5");
#endif
