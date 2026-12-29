/* File: emulator.c
 * ------------------
 * Implements the CHIP-8 emulator cycle: fetching, decoding, and executing.
 */

#include <time.h>
#include <stdio.h>
#include <errno.h>
#include <inttypes.h>
#include <SDL3/SDL.h>
#include "chip-8.h"

/* DEFINITIONS */
#define INSTRUCTIONS_PER_SEC 700
#define NANOSECS_PER_SEC 1000000000
#define NANOSECS_PER_INSTRUCTION (NANOSECS_PER_SEC / INSTRUCTIONS_PER_SEC)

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
        
        while (true) {
            uint16_t cur_instruction;

            if (!fetch(&cur_device, &cur_instruction)) {
                fprintf(stderr, "Program counter went out of bounds in RAM! Exiting current program.\n");
                break;
            }
            
            printf("Current instruction: %" PRIu16 "\n", cur_instruction);

            execute(&cur_device, cur_instruction);

            // Sleep until next CPU cycle
            struct timespec next;

            if (clock_gettime(CLOCK_MONOTONIC, &next) == -1) {
                perror("clock_gettime");
                break;
            }

            next.tv_sec = next.tv_sec + ((next.tv_nsec + NANOSECS_PER_INSTRUCTION) / NANOSECS_PER_SEC);
            next.tv_nsec = (next.tv_nsec + NANOSECS_PER_INSTRUCTION) % NANOSECS_PER_SEC;

            while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR);
        }
    }

    return 0;
}
