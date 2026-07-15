# ======================================================================
# tools
RISCV_ABI = -march=rv32ima_zicsr_zifencei -mabi=ilp32

CROSS = riscv32-unknown-elf
CCPATH = $(RISCV)/bin

CXX = $(CCPATH)/$(CROSS)-g++
AR  = $(CCPATH)/$(CROSS)-ar
OD  = $(CCPATH)/$(CROSS)-objdump
SP  = $(CCPATH)/$(CROSS)-strip

GCCVERSION = $(shell $(CXX) -dumpfullversion)

# Jul/15/2026, by Claude: $(CXX)'s automatic multilib selection does not
# find the soft-float (ilp32) build of libc.a/libgcc.a/libstdc++.a for our
# exact -march string on this toolchain -- it falls back to a hardware-float
# default and the link fails ("can't link double-float modules with
# soft-float modules"). rv32im/ilp32 is the multilib directory that actually
# matches our ABI (confirmed working via a manual link test of bc.cc against
# real newlib+libstdc++). Adjust MULTILIB_DIR if your toolchain names this
# directory differently.
MULTILIB_DIR = rv32im/ilp32
MULTILIB_LDFLAGS = -L$(RISCV)/lib/gcc/$(CROSS)/$(GCCVERSION)/$(MULTILIB_DIR) \
                   -L$(RISCV)/$(CROSS)/lib/$(MULTILIB_DIR)

# elibc
# Jul/15/2026, by Claude: LIBC_OBJS trimmed to crt0/uart/syscalls. stdio.o/
# stdlib.o/string.o/time.o are no longer built here -- the kernels now link
# against the toolchain's real newlib + libstdc++ (see the %.elf rule
# below) instead of elibc's own minimal printf/malloc/etc, so the upstream
# GAP benchmark source can use std::string/std::cout/<chrono>/getopt
# unmodified. elibc/stdio.*, stdlib.*, string.*, time.* are left in place
# (unused) rather than deleted, in case a minimal elibc-only build is
# wanted again later.
LIBC = elibc
LIBC_OBJS = $(LIBC)/crt0.o $(LIBC)/uart.o $(LIBC)/syscalls.o

# ======================================================================
# flags

# There is no real command line on this board (see elibc/crt0.c), so the
# GAP kernels' -g <scale> flag is baked in at build time instead. Override
# per build, e.g.: make bc.elf FAKE_SCALE=12
FAKE_SCALE ?= 10

CXX_FLAGS = -Wall -O3 -fno-builtin $(RISCV_ABI) -mstrict-align -fno-inline-small-functions -fno-exceptions -fno-rtti -DFAKE_SCALE=$(FAKE_SCALE)

# Jul/15/2026, by Claude: -n <trials> / -i <iters> are opt-in build-time
# overrides, same mechanism as FAKE_SCALE above (see elibc/crt0.c). Only
# defined (and only appended to argv at runtime) if you actually pass them,
# e.g.: make bc.elf FAKE_TRIALS=5 FAKE_ITERS=3
ifdef FAKE_TRIALS
CXX_FLAGS += -DFAKE_TRIALS=$(FAKE_TRIALS)
endif
ifdef FAKE_ITERS
CXX_FLAGS += -DFAKE_ITERS=$(FAKE_ITERS)
endif

XCFLAGS =

# Jul/15/2026, by Claude: -Map=... must go through -Wl, now that $(CXX) is
# the linker driver (see the %.elf rule) instead of raw ld.
LDFLAGS = -Wl,-Map=$*.map

OCFLAGS = -O binary

ODFLAGS = -d

# ======================================================================
# rules
KERNELS = bc.elf bfs.elf cc.elf cc_sv.elf pr.elf pr_spmv.elf sssp.elf tc.elf
SUITE = $(KERNELS) # w/o converter

.PHONY: all
all: $(SUITE)

# Jul/15/2026, by Claude: link with $(CXX) instead of raw $(LD). g++ as the
# linker driver auto-selects the right multilib directory (once pointed at
# it via MULTILIB_LDFLAGS) and auto-adds -lstdc++/-lc/-lgcc in the correct
# order. -nostartfiles skips g++'s own default startup object -- we keep
# our own entry point via elibc/crt0.o and link.ld's ENTRY(crt0).
#
# Jul/15/2026, by Claude: --whole-archive/--no-whole-archive around -lelibc.
# Root cause of the silent runtime hang: ld resolves archive members in
# command-line order and does not re-scan an archive once passed. Any
# newlib-internal reference to _write/_read/_sbrk/etc. that only becomes
# undefined *after* -lelibc has already been scanned (e.g. via _write_r,
# pulled in later from libc.a) falls through to libgloss's own ecall-based
# syscall stubs instead of ours -- those assume a semihosting host is
# listening on the other end of the ecall, which doesn't exist on real
# hardware, so execution just hangs with zero output. --whole-archive
# forces every object in libelibc.a to be linked unconditionally, so our
# _write/_read/_sbrk/etc. are always defined before ld ever needs to look
# elsewhere. Confirmed via nm/objdump: without this flag, _write resolved
# to libgloss's `li a7,64; ecall` stub; with it, it resolves to our own
# outbyte()-based implementation.
%.elf: %.o libelibc.a
	$(CXX) $(CXX_FLAGS) -nostartfiles $(LDFLAGS) $(MULTILIB_LDFLAGS) -Wl,-Tlink.ld $< -L. -Wl,--whole-archive -lelibc -Wl,--no-whole-archive -o $@
	$(OD) $(ODFLAGS) $@ > $*.objdump
	$(SP) -g $@

%.o: src/%.cc src/*.h
	$(CXX) $(CXX_FLAGS) -c $< -o $@

%.o: %.c
	$(CXX) $(CXX_FLAGS) -c $< -o $@

libelibc.a : $(LIBC_OBJS)
	$(AR) r libelibc.a $(LIBC_OBJS)
	rm $^

# Testing
# include test/test.mk

# Benchmark Automation
# include benchmark/bench.mk

.PHONY: clean
clean:
	rm -f $(SUITE) test/out/* *.elf *.objdump *.map libelibc.a
