// =============================================================================
//  Program : syscalls.c
//  Author  : Claude
//  Date    : Jul/15/2026
// -----------------------------------------------------------------------------
//  Description:
//  Minimal newlib syscall stubs for Aquila bare-metal. These let the
//  toolchain's own newlib (libc) and libstdc++ work as-is, so that the
//  upstream GAP benchmark source (which uses std::string/std::cout/
//  <chrono>/getopt) does not need to be modified at all -- only these
//  low-level hooks need to exist. stdout/stderr are routed to the
//  existing UART driver (elibc/uart.c); there is no filesystem, so
//  anything file-related just reports "not supported".
// -----------------------------------------------------------------------------
//  Revision information:
//
//  Jul/15/2026, by Claude:
//     Added __dso_handle. Normally provided by crtbegin.o, which we skip
//     via -nostartfiles. libstdc++'s global constructors (e.g. std::cin's,
//     pulled in whenever a translation unit uses <iostream>) reference it
//     when registering their destructor with __cxa_atexit. Confirmed via
//     a manual link test that this was the only actually-missing symbol
//     once the multilib -L paths were correct (see bc.cc link experiment).
//
//  Jul/15/2026, by Claude:
//     Added _gettimeofday(). libstdc++'s <chrono> calls this internally
//     (via clock_gettime); we never defined it, so it fell through to
//     libgloss's own ecall-based semihosting stub (confirmed via objdump:
//     `li a7,403; ecall`, syscall 403 = clock_gettime64), which hangs on
//     real hardware with no host to service the ecall -- this was bc.elf's
//     silent-hang cause, one layer past the _write shadowing bug fixed via
//     --whole-archive in the Makefile (that fix only helps for symbols we
//     actually define; _gettimeofday was never defined at all, so it
//     needed its own implementation). Ported from elibc/time.c's clock(),
//     which already reads the mcycle/mcycleh CSR pair the same way.
//
//  Jul/15/2026, by Claude:
//     _sbrk() now prints how many bytes of __heap_size were actually used
//     right before it fails, instead of silently returning -1. bc.elf at
//     -g 14 still exited (uncaught bad_alloc) even after __heap_size was
//     raised to 2MB, which is a lot more than a 16K-vertex graph should
//     plausibly need -- this is to find out the real number instead of
//     continuing to guess link.ld sizes.
// -----------------------------------------------------------------------------
//  License information:
//
//  This software is released under the BSD-3-Clause Licence,
//  see https://opensource.org/licenses/BSD-3-Clause for details.
//  In the following license statements, "software" refers to the
//  "source code" of the complete hardware/software system.
//
//  Copyright 2026,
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

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include "uart.h"
#include "time.h"   // elibc's own -- just for the CPU_FREQ_HZ constant

// Declared in link.ld; mark the top of the heap newlib's malloc may use.
extern unsigned int __heap_start;
extern unsigned int __heap_size;

// See revision note above.
void *__dso_handle = 0;

extern "C" {

int _write(int fd, char *buf, int len)
{
    (void) fd;
    for (int i = 0; i < len; i++)
        outbyte((unsigned char) buf[i]);
    return len;
}

int _read(int fd, char *buf, int len)
{
    (void) fd;
    if (len <= 0)
        return 0;
    buf[0] = (char) inbyte();
    return 1;
}

int _close(int fd)
{
    (void) fd;
    return 0;
}

int _fstat(int fd, struct stat *st)
{
    (void) fd;
    st->st_mode = S_IFCHR;  // treat every fd as a character device
    return 0;
}

int _isatty(int fd)
{
    (void) fd;
    return 1;
}

int _lseek(int fd, int offset, int whence)
{
    (void) fd; (void) offset; (void) whence;
    return 0;
}

int _open(const char *path, int flags, ...)
{
    (void) path; (void) flags;
    errno = ENOSYS;  // no filesystem on this target
    return -1;
}

int _kill(int pid, int sig)
{
    (void) pid; (void) sig;
    errno = EINVAL;
    return -1;
}

int _getpid(void)
{
    return 1;
}

// Simple bump allocator backing newlib's malloc(), using the same
// __heap_start/__heap_size region elibc/stdlib.c's malloc() used to.
void *_sbrk(int incr)
{
    static unsigned char *heap_end = 0;
    unsigned char *prev_heap_end;
    unsigned char *heap_limit;

    if (heap_end == 0)
        heap_end = (unsigned char *) &__heap_start;
    prev_heap_end = heap_end;
    heap_limit = (unsigned char *) &__heap_start + (unsigned long) &__heap_size;
    if (heap_end + incr > heap_limit)
    {
        printf("_sbrk: heap exhausted -- used %u of %u bytes, requested %d more\n",
               (unsigned int) (heap_end - (unsigned char *) &__heap_start),
               (unsigned int) (unsigned long) &__heap_size, incr);
        return (void *) -1;  // heap exhausted
    }
    heap_end += incr;
    return (void *) prev_heap_end;
}

// Backs <chrono> (via newlib's clock_gettime -> _gettimeofday). Reads the
// same mcycle/mcycleh CSR pair as elibc/time.c's clock().
int _gettimeofday(struct timeval *tv, void *tz)
{
    (void) tz;
    unsigned int cycles, cyclesh;
    long long sys_cycles;

    asm volatile ("csrrs %0, mcycle, x0" : "=r" (cycles));
    asm volatile ("csrrs %0, mcycleh, x0" : "=r" (cyclesh));
    sys_cycles = ((long long) cyclesh << 32) + cycles;

    tv->tv_sec  = (long) (sys_cycles / CPU_FREQ_HZ);
    tv->tv_usec = (long) ((sys_cycles % CPU_FREQ_HZ) * 1000000LL / CPU_FREQ_HZ);
    return 0;
}

void _exit(int status)
{
    printf("\n-----------------------------------------------------------------------\n");
    printf("Program exit with a status code %d\n", status);
    printf("Press <reset> on the FPGA board to reboot the cpu ...\n\n");
    while (1) ;
}

}  // extern "C"
