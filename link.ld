/*
// =============================================================================
//  Program : coremark.ld
//  Author  : Chun-Jen Tsai
//  Date    : Sep/24/2022
// -----------------------------------------------------------------------------
//  Revision information:
//
//  Jul/15/2026, by Claude:
//     Added the .init_array/.fini_array SECTIONS below (with
//     __init_array_start/__init_array_end symbols) so crt0.c can run C++
//     global constructors -- needed for libstdc++'s static
//     std::ios_base::Init object (std::cout/cin/cerr). This was removed
//     once on suspicion of causing a runtime hang; that was disproved (the
//     test at the time had no C++ global constructors to run in the first
//     place, so removing it changed nothing).
//
//  Jul/15/2026, by Claude:
//     Raised __heap_size from 0x2000 (8KB) to 0x80000 (512KB). 8KB was
//     enough for elibc's own tiny malloc, but real GAP kernels building
//     std::vector/CSRGraph structures for an actual graph need much more;
//     bc.elf exited early (uncaught std::bad_alloc) until this was raised.
// -----------------------------------------------------------------------------
//  Description:
//  This is the linker script of the CoreMark benchmark for DDRx memory.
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
*/

__stack_size = 0x50000;
__heap_size  = 0x4000000;

MEMORY
{
    code_ram   (rx!rw) : ORIGIN = 0x80001000, LENGTH = 0x100000
    data_ram   (rw!x)  : ORIGIN = 0x80101000, LENGTH = 0x4100000
}

ENTRY(crt0)

SECTIONS
{
    .text :
    {
        *(.text*)
    } > code_ram

    .data :
    {
		*(.rela.srodata)
        *(.rela.sdata)
        *(.data)
        *(.data*)
        *(.bss)
        *(.rodata*)
        *(.srodata*)
        *(.sdata*)
        *(.sbss*)
    } > data_ram

    .init_array : ALIGN(4)
    {
        PROVIDE(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE(__init_array_end = .);
    } > data_ram

    .fini_array : ALIGN(4)
    {
        PROVIDE(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE(__fini_array_end = .);
    } > data_ram

    .heap : ALIGN(0x10)
    {
        __heap_start = .;
        . += __heap_size;
    } > data_ram

    .stack : ALIGN(0x10)
    {
        . += __stack_size;
        __stack_top = .;
    } > data_ram
}

