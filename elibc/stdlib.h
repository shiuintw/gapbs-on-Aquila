// =============================================================================
//  Program : stdlib.h
//  Author  : Chun-Jen Tsai
//  Date    : Dec/09/2019
// -----------------------------------------------------------------------------
//  Description:
//  This is the minimal stdlib library for aquila.  The malloc()/free() functions
//  are derived from the FreeRTOS project.
// -----------------------------------------------------------------------------
//  Revision information:
//
//  Jul/15/2026, by Claude:
//     Added the C++ global allocation operators (operator new/delete and
//     their array/sized forms), implemented on top of malloc()/free()
//     below, so std::vector/std::string could allocate heap memory without
//     linking libstdc++/libsupc++.
//
//     UNUSED as of this same date: the GAP kernels ended up linking
//     against the toolchain's real newlib + libstdc++ instead (see the
//     Makefile's LIBC_OBJS, which no longer builds stdlib.o at all) --
//     libstdc++ provides its own operator new/delete, so this file's
//     versions are never linked in. Left in place, unused, in case a
//     minimal elibc-only build (no real newlib/libstdc++) is wanted again.
// -----------------------------------------------------------------------------
//  License information:
//
//  This software is released under the BSD-3-Clause Licence,
//  see https://opensource.org/licenses/BSD-3-Clause for details.
//  In the following license statements, "software" refers to the
//  "source code" of the complete hardware/software system.
//
//  Copyright 2019,
//                    Embedded Intelligent Systems Lab (EISL)
//                    Deparment of Computer Science
//                    National Chiao Tung Uniersity
//                    Hsinchu, Taiwan.
//
//  All rights reserved.
//
//  Redistribution and use in source and binary forms, with or without
//  modification, are permitted provided that the following conditions are met:
//
//  1. Redistributions of source code must retain the above copyright notice,
//     this list of conditions and the following disclaimer.
//
//  2. Redistributions in binary form must reproduce the above copyright notice,
//     this list of conditions and the following disclaimer in the documentation
//     and/or other materials provided with the distribution.
//
//  3. Neither the name of the copyright holder nor the names of its contributors
//     may be used to endorse or promote products derived from this software
//     without specific prior written permission.
//
//  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
//  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
//  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
//  ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
//  LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
//  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
//  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
//  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
//  CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
//  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
//  POSSIBILITY OF SUCH DAMAGE.
// =============================================================================
#ifndef __STDLIB__H__
#define __STDLIB__H__
#include <stddef.h>

void *malloc(size_t n);
void free(void *m);
void *calloc(size_t n, size_t sz);

int atoi(char *s);
int abs(int n);

void exit(int status);

#define RAND_MAX 0x7FFF

void srand(unsigned int seed);
int rand(void);

// C++ global allocation operators (needed by std::vector / std::string).
// Declared here, not guarded by __STDLIB__H__'s C-only assumptions, since
// this whole project is always compiled as C++ (see the Makefile).
void *operator new(size_t n);
void *operator new[](size_t n);
void operator delete(void *p) noexcept;
void operator delete[](void *p) noexcept;
void operator delete(void *p, size_t n) noexcept;
void operator delete[](void *p, size_t n) noexcept;
#endif
