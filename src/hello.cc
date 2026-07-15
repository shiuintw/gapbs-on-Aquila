// Bring-up / regression smoke test for the Aquila toolchain: crt0 + elibc
// + link.ld + UART + the real newlib/libstdc++ stack. Exercises the same
// feature set the GAP kernels' command_line.h uses -- printf, getopt(),
// std::string, std::vector, std::cout -- on a small, fast-to-flash binary,
// so toolchain-level regressions can be caught without waiting on a full
// (~1.3MB) kernel build/upload. All checks below are confirmed working.
#include <getopt.h>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
    printf("Hello from Aquila RISC-V!\n");
    printf("1 + 2 = %d\n", 1 + 2);

    // getopt(), same as command_line.h's ParseArgs()
    signed char c_opt;
    int scale = -1;
    while ((c_opt = getopt(argc, argv, "g:")) != -1) {
        if (c_opt == 'g')
            scale = atoi(optarg);
    }
    printf("getopt: scale = %d\n", scale);

    // std::string
    std::string name = "aquila";
    printf("std::string: name = %s, len = %d\n", name.c_str(), (int) name.length());

    // std::vector, some allocation via _sbrk
    std::vector<int> v;
    for (int i = 0; i < 10; i++)
        v.push_back(i * i);
    printf("std::vector: v[5] = %d, size = %d\n", v[5], (int) v.size());

    // std::cout / iostream
    std::cout << "std::cout: hello " << name << " scale=" << scale << std::endl;

    printf("All checks done.\n");

    while (1) ;
    return 0;
}
