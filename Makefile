# ======================================================================
# tools
RISCV_ABI = -march=rv32ima_zicsr_zifencei -mabi=ilp32

CROSS = riscv32-unknown-elf
CCPATH = $(RISCV)/bin

CXX = $(CCPATH)/$(CROSS)-g++
AR  = $(CCPATH)/$(CROSS)-ar
OD  = $(CCPATH)/$(CROSS)-objdump
SP  = $(CCPATH)/$(CROSS)-strip

# The soft-float (ilp32) libgcc.a and libc.a/libstdc++.a. $(CXX)'s own
# multilib selection matches the -march string exactly, finds no variant for
# rv32ima_zicsr_zifencei, and falls back to the toolchain's default -- which
# on an rv32imad toolchain is hard-float, so the link fails ("can't link
# double-float modules with soft-float modules"). Ask about plain
# rv32im/ilp32 instead: soft-float, and every instruction in it is in rv32ima.
# This finds .../rv32im/ilp32 on a multilib toolchain and the base
# directories on one built for rv32im alone, so nothing needs editing when
# the toolchain or its version changes.
LIB_ABI     = -march=rv32im -mabi=ilp32
GCC_LIB_DIR = $(abspath $(dir $(shell $(CXX) $(LIB_ABI) -print-libgcc-file-name)))
LIBC_DIR    = $(abspath $(dir $(shell $(CXX) $(LIB_ABI) -print-file-name=libc.a)))
ifneq ($(words $(wildcard $(GCC_LIB_DIR)/libgcc.a $(LIBC_DIR)/libc.a)),2)
$(error no soft-float libgcc.a/libc.a for $(LIB_ABI) under RISCV=$(RISCV) -- is $(CXX) a riscv32 cross compiler?)
endif
MULTILIB_LDFLAGS = -L$(GCC_LIB_DIR) -L$(LIBC_DIR)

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
LIBC_SRC = $(LIBC)/crt0.c $(LIBC)/uart.c $(LIBC)/syscalls.c

# ======================================================================
# flags

# There is no real command line on this board (see elibc/crt0.c), so the
# GAP kernels' -g <scale> flag is baked in at build time instead. Override
# per build, e.g.: make bc FAKE_SCALE=12
FAKE_SCALE ?= 10

CXX_FLAGS = -Wall -O3 -fno-builtin $(RISCV_ABI) -mstrict-align -fno-inline-small-functions -fno-exceptions -fno-rtti -DFAKE_SCALE=$(FAKE_SCALE)

# Jul/15/2026, by Claude: -n <trials> / -i <iters> are opt-in build-time
# overrides, same mechanism as FAKE_SCALE above (see elibc/crt0.c). Only
# defined (and only appended to argv at runtime) if you actually pass them,
# e.g.: make bc FAKE_TRIALS=5 FAKE_ITERS=3
ifdef FAKE_TRIALS
CXX_FLAGS += -DFAKE_TRIALS=$(FAKE_TRIALS)
endif
ifdef FAKE_ITERS
CXX_FLAGS += -DFAKE_ITERS=$(FAKE_ITERS)
endif

XCFLAGS =


# ======================================================================
# rules
#
#   make                 build every kernel
#   make <kernel>        build one, e.g. `make bc FAKE_SCALE=14 FAKE_TRIALS=10 FAKE_ITERS=10`
#   make clean           remove build/
#
# Each kernel <k> produces exactly three files:
#     build/<k>/<k>.elf   build/<k>/<k>.map   build/<k>/<k>.objdump
# Objects and libelibc.a go to build/obj/<k>/ and are deleted once <k>.elf is
# linked. A kernel is always rebuilt from scratch: FAKE_SCALE/TRIALS/ITERS are
# compiled into crt0.o and make cannot see a changed variable, so reusing any
# object could silently keep the previous run's argv.
KERNELS = bc bfs cc cc_sv pr pr_spmv sssp tc   # converter is a file tool, not a kernel

.PHONY: all clean FORCE $(KERNELS)
all: $(KERNELS)

clean:
	rm -rf build

# Link with $(CXX) rather than raw $(LD): g++ as the linker driver adds
# -lstdc++/-lc/-lgcc in the correct order (from the directories in
# MULTILIB_LDFLAGS). -nostartfiles skips g++'s own startup object; the entry
# point is elibc/crt0.c via link.ld's ENTRY(crt0).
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
#
# $(1) = kernel name
define KERNEL_RULES
$(1): build/$(1)/$(1).elf

build/$(1)/$(1).elf: FORCE
	@rm -rf build/obj/$(1)
	@mkdir -p build/obj/$(1) build/$(1)
	$$(CXX) $$(CXX_FLAGS) -c src/$(1).cc -o build/obj/$(1)/$(1).o
	$$(foreach s,$$(LIBC_SRC),$$(CXX) $$(CXX_FLAGS) -c $$(s) -o build/obj/$(1)/$$(notdir $$(s:.c=.o)) &&) true
	$$(AR) r build/obj/$(1)/libelibc.a $$(addprefix build/obj/$(1)/,$$(notdir $$(LIBC_SRC:.c=.o)))
	$$(CXX) $$(CXX_FLAGS) -nostartfiles -Wl,-Map=build/$(1)/$(1).map $$(MULTILIB_LDFLAGS) -Wl,-Tlink.ld build/obj/$(1)/$(1).o -Lbuild/obj/$(1) -Wl,--whole-archive -lelibc -Wl,--no-whole-archive -o $$@
	$$(OD) -d $$@ > build/$(1)/$(1).objdump
	$$(SP) -g $$@
	rm -rf build/obj/$(1)
	-@rmdir build/obj 2>/dev/null || true
endef

$(foreach k,$(KERNELS),$(eval $(call KERNEL_RULES,$(k))))

# Testing
# include test/test.mk

# Benchmark Automation
# include benchmark/bench.mk
