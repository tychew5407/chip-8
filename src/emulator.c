/* File: emulator.c
 * ------------------
 * Implements the CHIP-8 emulator cycle: fetching, decoding, and executing.
 */

#include <time.h>
#include <stdio.h>
#include "chip-8.h"

/* DEFINITIONS */
#define INSTRUCTIONS_PER_SEC 700

int main(int argc, char *argv[]) {
    if (argc == 1) {
        fprintf(stderr, "Specify a CHIP-8 program to execute!\n");
        return 1;
    }
    
    for (int i = 1; i < argc; i++) {
        chip_8 cur_device;
        if (!init_chip_8(&cur_device, argv[i])) {
            continue;
        }

    }

    return 0;
}
