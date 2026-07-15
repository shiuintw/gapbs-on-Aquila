// =============================================================================
//  Program : crt0.c
//  Author  : Chun-Jen Tsai
//  Date    : Jan/14/2020
// =============================================================================
//  This is the entry point of the application code. Must be located at
//  the beginning of the text section in the linker script.
// -----------------------------------------------------------------------------
//  Revision information:
//
//  Jul/15/2026, by Claude:
//     Added extern "C" to crt0() so its symbol name is not C++ mangled.
//     This file is compiled as C++ (via g++), so without extern "C" the
//     linker script's ENTRY(crt0) cannot find the symbol, causing crt0.o
//     to never be pulled in from libelibc.a and the entry point to
//     silently default to the start of code_ram with no real startup code.
//
//  Jul/15/2026, by Claude:
//     Re-added a fixed, compiled-in argc/argv for main(), since there is
//     no real command line on this board but the GAP kernels' -g <scale>
//     flag needs *some* argv to parse via getopt(). Defaults to "-g 10";
//     override at build time with `make <kernel>.elf FAKE_SCALE=<N>` (see
//     Makefile). Built as a local variable inside crt0(), not file-scope
//     static, per your CoreMark-Pro crt0.c pattern.
//
//  Jul/15/2026, by Claude:
//     Re-added the .init_array constructor-running loop (removed earlier
//     on suspicion of causing a runtime hang -- disproved, since that test
//     never used any C++ global constructors in the first place). Now
//     genuinely needed: std::cout hung with zero output because libstdc++'s
//     static std::ios_base::Init object was never constructed without this.
//
//  Jul/15/2026, by Claude:
//     argv is now built from a fixed-size array + running argc, so more
//     GAP command-line flags can be added as build-time overrides without
//     touching command_line.h. -g <FAKE_SCALE> is always present (same as
//     before, still defaults to 10). -n <FAKE_TRIALS> and -i <FAKE_ITERS>
//     are each only added if their macro is actually -D'd on the make
//     command line (see Makefile); if you don't pass them, they're simply
//     never #define'd, so the #ifdef blocks are skipped and argv comes out
//     byte-for-byte the same as before this change ("kernel" "-g" "10").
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

#define SET_STACK_POINTER 1 // Set sp according to the linker script.

extern int main(int argc, char **argv);

// There is no real command line on this board, so the GAP kernels' -g
// <scale> flag is baked in at build time instead. Override per build,
// e.g.: make bc.elf FAKE_SCALE=12
#ifndef FAKE_SCALE
#define FAKE_SCALE 10
#endif
#define XSTR(x) #x
#define STR(x) XSTR(x)

#if SET_STACK_POINTER
extern unsigned int __stack_top; /* declared in the linker script */
extern unsigned int __stack_size; /* declared in the linker script */

unsigned int stack_top = (unsigned int) &__stack_top;
unsigned int sp_store;
#endif

// ---------------------------------------------------------------------------
// Run C++ global constructors from the .init_array table (see link.ld).
// libstdc++ needs this -- e.g. std::cout/cin/cerr are constructed by a
// static std::ios_base::Init object -- but there is no OS loader to call
// it for us on bare metal, so crt0 must do it before main() runs.
// ---------------------------------------------------------------------------
extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

static void run_init_array(void)
{
    for (void (**fp)(void) = __init_array_start; fp < __init_array_end; fp++)
        (*fp)();
}

extern "C" void crt0(void)
{
#if SET_STACK_POINTER
    // Set the stack pointer of the current core. The linker script sets
    // the top address of the stack area of all cores to __stack_top.
    int hart_id;

    // We must save the return address to the boot loader before
    // we assign the sp to __stack_top defined in the linker script.
    asm volatile ("lui t0, %hi(sp_store)");
    asm volatile ("sw sp, %lo(sp_store)(t0)");
    asm volatile ("csrrs %0, mhartid, x0" :"=r"(hart_id): : );
    stack_top -= (hart_id * (unsigned int) &__stack_size);

    asm volatile("lui t0, %hi(stack_top)");
    asm volatile("lw  sp, %lo(stack_top)(t0)");
#endif

    run_init_array();

    char *argv[16];
    int argc = 0;
    argv[argc++] = (char *) "kernel";
    argv[argc++] = (char *) "-g";
    argv[argc++] = (char *) STR(FAKE_SCALE);
#ifdef FAKE_TRIALS
    argv[argc++] = (char *) "-n";
    argv[argc++] = (char *) STR(FAKE_TRIALS);
#endif
#ifdef FAKE_ITERS
    argv[argc++] = (char *) "-i";
    argv[argc++] = (char *) STR(FAKE_ITERS);
#endif
    main(argc, argv);

#if SET_STACK_POINTER
    // Now, we must restore the stack pointer of the boot loader
    // so that we can execute the epilogue of the boot loader properly.
    asm volatile ("lui t0, %hi(sp_store)");
    asm volatile ("lw sp, %lo(sp_store)(t0)");
#endif
}

