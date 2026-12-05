![GAP logo](https://scottbeamer.net/images/gap-logo-horiz.svg)

GAP Benchmark Suite [![Build Status](https://github.com/sbeamer/gapbs/actions/workflows/c-cpp.yml/badge.svg)](https://github.com/sbeamer/gapbs/actions/workflows/c-cpp.yml)
===================

This is the reference implementation for the [GAP](http://gap.cs.berkeley.edu/) [Benchmark Suite](http://gap.cs.berkeley.edu/benchmark.html). It is designed to be a portable high-performance baseline that only requires a compiler with support for C++11. It uses OpenMP for parallelism, but it can be compiled without OpenMP to run serially. The details of the benchmark can be found in the [specification](http://arxiv.org/abs/1508.03619).

The GAP Benchmark Suite is intended to help graph processing research by standardizing evaluations. Fewer differences between graph processing evaluations will make it easier to compare different research efforts and quantify improvements. The benchmark not only specifies graph kernels, input graphs, and evaluation methodologies, but it also provides an optimized baseline implementation (this repo). These baseline implementations are representative of state-of-the-art performance, and thus new contributions should outperform them to demonstrate an improvement.


Aquila Port (Bare-Metal)
------------------------

This fork ports GAPBS to run bare-metal on [Aquila](https://github.com/eisl-nctu/aquila) (a RISC-V FPGA processor from NYCU's EISL lab) — no OS, no real command line. The upstream kernel source under `src/` is untouched; all changes are confined to the startup path, the syscall layer, the linker script, and the Makefile.

This port was built with Claude (Claude Code / vibe coding) as a pair-programming assistant: Claude proposed the changes, wrote the code, and explained the reasoning, but every version was flashed to real FPGA hardware and verified by me before being trusted, and I had to go back and fix a few things Claude itself broke along the way (see the revision logs in each file for details).

**Main changes:**
+ `elibc/crt0.c` — custom entry point: sets up the stack pointer, runs `.init_array` (needed for libstdc++'s global constructors, e.g. `std::cout`, to initialize), and builds a fake `argv[]` for the GAP kernels' `getopt()` parsing. Since there's no real command line on the board, `-g` (graph scale), `-n` (trials), and `-i` (iterations) are instead baked in at compile time via macros — see "Building" below.
+ `elibc/syscalls.c` — the minimal newlib syscall stubs (`_write`/`_read`/`_sbrk`/`_gettimeofday`/`_exit`, etc.), routing I/O through the board's UART; `_sbrk` is a simple bump allocator backing the heap; also adds `__dso_handle` for libstdc++'s static destructors.
+ `link.ld` — Aquila's memory layout, `.init_array`/`.fini_array` sections (required for C++ global constructors), and configurable stack/heap sizes.
+ `Makefile` — cross-compiles with `riscv32-unknown-elf-g++`, and wraps `-lelibc` in `--whole-archive` to stop symbols like `_write`/`_gettimeofday` from being resolved by libgloss's built-in semihosting stubs instead (those assume a host is listening on the other end of the `ecall`, which hangs silently with no output on real hardware).
+ `src/hello.cc` — a new, small bring-up/regression test covering `printf`/`getopt`/`std::string`/`std::vector`/`std::cout`, used to quickly sanity-check the toolchain without reflashing an entire ~1.3MB kernel binary.

The original `malloc`/`operator new`/etc. in `elibc/stdlib.c`/`.h` are currently **dead code, not compiled in** — left in place in case a minimal build that doesn't depend on newlib is wanted again later.

**Building:**

```sh
# Point RISCV at your toolchain root first; the Makefile runs $(RISCV)/bin/riscv32-unknown-elf-*
export RISCV=/path/to/riscv-toolchain

# Build all eight kernels (defaults to -g 10 and each kernel's own trial count)
make

# Build a single kernel, overriding GAP's command-line args at compile time
make bc FAKE_SCALE=12 FAKE_TRIALS=5 FAKE_ITERS=3

# Remove build/
make clean
```

Every kernel produces exactly three files:

```
build/<kernel>/<kernel>.elf   build/<kernel>/<kernel>.map   build/<kernel>/<kernel>.objdump
```

Kernels: `bc bfs cc cc_sv pr pr_spmv sssp tc` (`converter` is a graph-file tool, not a kernel, and needs a filesystem). Objects and `libelibc.a` are compiled into `build/obj/<kernel>/` and deleted once the ELF is linked, and a kernel is always rebuilt from scratch: the `FAKE_*` values are compiled into `crt0.o`, so reusing an object from an earlier build could silently keep the earlier arguments.

`FAKE_SCALE`/`FAKE_TRIALS`/`FAKE_ITERS` map to GAP's own `-g`/`-n`/`-i`. `FAKE_TRIALS` and `FAKE_ITERS` are left out of `argv` entirely if not set, so the kernel falls back to its own built-in defaults. The other GAP flags (`-u`/`-k`/`-m`/`-r`, etc.) don't have compile-time overrides yet.

**Toolchain:** a `riscv32-unknown-elf` GCC with soft-float (`ilp32`) newlib and libstdc++. The Makefile asks the compiler where its `rv32im/ilp32` libraries are, so a multilib toolchain and one built for `rv32im` alone both work; it stops with an error if `$(RISCV)` holds neither. Developed with GCC 15.1.0; 14.2.0 also builds.

**Reproducibility:** an ELF is fully determined by the commit, the compiler version and the `FAKE_*` values: the same three give a byte-identical ELF wherever the repository is checked out. Record the compiler (`readelf -p .comment <elf>`) with any result.

**Known limitations:**
+ No real command line — all arguments are baked into `argv[]` at compile time, so changing them requires a rebuild.
+ No filesystem, so `-f` (load graph from file) is not supported.
+ The heap is a non-reclaiming bump allocator; `free()`/`delete` don't actually return memory for the next `_sbrk()` call (though newlib's malloc keeps its own free list, so memory can still be reused within a single run).


Kernels Included
----------------
+ Breadth-First Search (BFS) - direction optimizing
+ Single-Source Shortest Paths (SSSP) - delta stepping
+ PageRank (PR) - iterative method in pull direction, Gauss-Seidel & Jacobi
+ Connected Components (CC) - Afforest & Shiloach-Vishkin
+ Betweenness Centrality (BC) - Brandes
+ Triangle Counting (TC) - order invariant with possible degree relabelling


Quick Start
-----------

Build the project:

    $ make

Override the default C++ compiler:

    $ CXX=g++-13 make

Test the build:

    $ make test

Run BFS on 1,024 vertices for 1 iteration:

    $ ./bfs -g 10 -n 1

Additional command line flags can be found with `-h`


Graph Loading
-------------

All of the binaries use the same command-line options for loading graphs:
+ `-g 20` generates a Kronecker graph with 2^20 vertices (Graph500 specifications)
+ `-u 20` generates a uniform random graph with 2^20 vertices (degree 16)
+ `-f graph.el` loads graph from file graph.el
+ `-sf graph.el` symmetrizes graph loaded from file graph.el

The graph loading infrastructure understands the following formats:
+ `.el` plain-text edge-list with an edge per line as _node1_ _node2_
+ `.wel` plain-text weighted edge-list with an edge per line as _node1_ _node2_ _weight_
+ `.gr` [9th DIMACS Implementation Challenge](http://www.dis.uniroma1.it/challenge9/download.shtml) format
+ `.graph` Metis format (used in [10th DIMACS Implementation Challenge](http://www.cc.gatech.edu/dimacs10/index.shtml))
+ `.mtx` [Matrix Market](http://math.nist.gov/MatrixMarket/formats.html) format
+ `.sg` serialized pre-built graph (use `converter` to make)
+ `.wsg` weighted serialized pre-built graph (use `converter` to make)


Executing the Benchmark
-----------------------

We provide a simple makefile-based approach to automate executing the benchmark which includes fetching and building the input graphs. Using these makefiles is not a requirement of the benchmark, but we provide them as a starting point. For example, a user could save disk space by storing the input graphs in fewer formats at the expense of longer loading and conversion times. Anything that complies with the rules in the [specification](http://arxiv.org/abs/1508.03619) is allowed by the benchmark.

__*Warning:*__ A full run of this benchmark can be demanding and should probably not be done on a laptop. Building the input graphs requires about 275 GB of disk space and 64 GB of RAM. Depending on your filesystem and internet bandwidth, building the graphs can take up to 8 hours. Once the input graphs are built, you can delete `gapbs/benchmark/graphs/raw` to free up some disk space. Executing the benchmark itself will require only a few hours.

Build the input graphs:
    
    $ make bench-graphs

Execute the benchmark suite:

    $ make bench-run

Spack
-----
The GAP Benchmark Suite is also included in the [Spack](https://spack.io) package manager. To install:

    $ spack install gapbs


How to Cite
-----------

Please cite this code by the benchmark specification:

> Scott Beamer, Krste Asanović, David Patterson. [*The GAP Benchmark Suite*](http://arxiv.org/abs/1508.03619). arXiv:1508.03619 [cs.DC], 2015.


To Learn More
-------------
The [specification](http://arxiv.org/abs/1508.03619) (above) provides the most detailed description of the benchmark and the reference implementation. The benchmark kernels were selected by a thorough methodology including an extensive literature search [2] and a detailed workload characterization [3]. In 2020, the leading shared-memory graph frameworks competed according to the GAP Benchmark specifications [1].

1. Ariful Azad, Mohsen Mahmoudi Aznaveh, Scott Beamer, et al. [*Evaluation of Graph Analytics Frameworks Using the GAP Benchmark Suite*](https://ieeexplore.ieee.org/document/9251247). International Symposium on Workload Characterization (IISWC), October 2020.

2. Scott Beamer. [*Understanding and Improving Graph Algorithm Performance*](https://www2.eecs.berkeley.edu/Pubs/TechRpts/2016/EECS-2016-153.html). PhD Thesis, University of California Berkeley, September 2016. _SPEC Kaivalya Dixit Distinguished Dissertation Award_.

3. Scott Beamer, Krste Asanović, David Patterson. [*Locality Exists in Graph Processing: Workload Characterization on an Ivy Bridge Server*](https://ieeexplore.ieee.org/document/7314147). International Symposium on Workload Characterization (IISWC), October 2015. _Best Paper Award_.
