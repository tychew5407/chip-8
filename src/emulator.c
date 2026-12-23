/* File: emulator.c
 * ------------------
 * Implements the CHIP-8 emulator cycle: fetching, decoding, and executing.
 */

#include <time.h>
#include <stdio.h>
#include <errno.h>
#include <inttypes.h>
#include "chip-8.h"

/* DEFINITIONS */
#define INSTRUCTIONS_PER_SEC 700
#define NANOSECS_PER_SEC 1000000000
#define NANOSECS_PER_INSTRUCTION (NANOSECS_PER_SEC / INSTRUCTIONS_PER_SEC)

#define NUM_INSTRUCTION_CATEGORIES 16

// Bitmasks for decoding instructions
#define NIBBLE_SIZE 4
#define NIBBLE_1 0xF000
#define NIBBLE_2 0x0F00
#define NIBBLE_3 0x00F0
#define NIBBLE_4 0x000F
#define BYTE_2 (NIBBLE_3 | NIBBLE_4)
#define MEM_ADDR (NIBBLE_2 | BYTE_2)

// Instruction codes
#define CLEAR_SCREEN 0x00E0

/* CHIP-8 instructions fall into categories based on its first nibble.
 * `category_handler` functions are functions that handle further 
 * decoding and execution.
 */
typedef void (*category_handler)(chip_8 *c, uint16_t instruction);

/* FUNCTION PROTOTYPES */
static bool fetch(chip_8 *c, uint16_t *instruction);
static void execute(chip_8 *c, uint16_t instruction);

// Instruction category handler functions
static void handler_0(chip_8 *c, uint16_t instruction);
static void handler_1(chip_8 *c, uint16_t instruction);
static void handler_2(chip_8 *c, uint16_t instruction);
static void handler_3(chip_8 *c, uint16_t instruction);
static void handler_4(chip_8 *c, uint16_t instruction);
static void handler_5(chip_8 *c, uint16_t instruction);
static void handler_6(chip_8 *c, uint16_t instruction);
static void handler_7(chip_8 *c, uint16_t instruction);
static void handler_8(chip_8 *c, uint16_t instruction);
static void handler_9(chip_8 *c, uint16_t instruction);
static void handler_A(chip_8 *c, uint16_t instruction);
static void handler_B(chip_8 *c, uint16_t instruction);
static void handler_C(chip_8 *c, uint16_t instruction);
static void handler_D(chip_8 *c, uint16_t instruction);
static void handler_E(chip_8 *c, uint16_t instruction);
static void handler_F(chip_8 *c, uint16_t instruction);

// Instruction decoding helper functions
static uint8_t get_instruction_category(uint16_t instruction);
static uint8_t get_register_x(uint16_t instruction);
static uint8_t get_register_y(uint16_t instruction);
static uint8_t get_4_bit_num(uint16_t instruction);
static uint8_t get_8_bit_num(uint16_t instruction);
static uint16_t get_mem_addr(uint16_t instruction);

/* GLOBAL VARIABLES */

// Indexed via the value of the instruction's first nibble (0-F)
static const category_handler category_handlers[NUM_INSTRUCTION_CATEGORIES] = {
    handler_0, handler_1, handler_2, handler_3,
    handler_4, handler_5, handler_6, handler_7,
    handler_8, handler_9, handler_A, handler_B,
    handler_C, handler_D, handler_E, handler_F,
};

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

/* Helper function that populates `instruction` with the
 * 16-bit instruction pointed at by `c`'s program counter, then
 * increments the PC by 2. Returns true if successful, and false
 * otherwise (if program counter runs out of bounds).
 */
static bool fetch(chip_8 *c, uint16_t *instruction) {
    if (!read_memory(c, (uint8_t *)instruction, INSTRUCTION_BYTES, c->program_counter)) {
        return false;
    }

    c->program_counter += INSTRUCTION_BYTES;
    return true;
}

/* Helper function that decodes and executes the instruction
 * associated with the CHIP-8 `instruction`.
 */
static void execute(chip_8 *c, uint16_t instruction) {
    category_handlers[get_instruction_category(instruction)](c, instruction);
}

/* INSTRUCTION CATEGORY HANDLER FUNCTIONS */

static void handler_0(chip_8 *c, uint16_t instruction) {}
static void handler_1(chip_8 *c, uint16_t instruction) {}
static void handler_2(chip_8 *c, uint16_t instruction) {}
static void handler_3(chip_8 *c, uint16_t instruction) {}
static void handler_4(chip_8 *c, uint16_t instruction) {}
static void handler_5(chip_8 *c, uint16_t instruction) {}
static void handler_6(chip_8 *c, uint16_t instruction) {}
static void handler_7(chip_8 *c, uint16_t instruction) {}
static void handler_8(chip_8 *c, uint16_t instruction) {}
static void handler_9(chip_8 *c, uint16_t instruction) {}
static void handler_A(chip_8 *c, uint16_t instruction) {}
static void handler_B(chip_8 *c, uint16_t instruction) {}
static void handler_C(chip_8 *c, uint16_t instruction) {}
static void handler_D(chip_8 *c, uint16_t instruction) {}
static void handler_E(chip_8 *c, uint16_t instruction) {}
static void handler_F(chip_8 *c, uint16_t instruction) {}

// static void handler_0(chip_8 *c, uint16_t instruction) {
//     /* Instruction is either 0NNN or 00E0:
//      * - 0NNN (execute machine language routine) is a no-op for this emulator.
//      * - 00E0 will clear screen.
//      */
// 
//     if (instruction == CLEAR_SCREEN) {
//         clear_display(c);
//     }
// }
// 
// static void handler_1(chip_8 *c, uint16_t instruction) {
//     /* 1NNN represents the jump instruction, setting
//      * `c`'s PC to 0xNNN.
//      */
// 
//     c->program_counter = get_mem_addr(instruction);
// }
// 
// static void handler_6(chip_8 *c, uint16_t instruction) {
//     // 6XNN sets the register VX to the value NN.
//     c->registers[get_register_x(instruction)] = get_8_bit_num(instruction);
// }
// 
// static void handler_7(chip_8 *c, uint16_t instruction) {
//     // 7XNN adds the value NN to register VX.
//     c->registers[get_register_x(instruction)] = get_8_bit_num(instruction);
// }
// 
// static void handler_A(chip_8 *c, uint16_t instruction) {
//     // ANNN sets register I to the value NNN.
//     c->index_register = get_mem_addr(instruction);
// }

/* DECODING HELPER FUNCTIONS */

/* Returns the instruction category (0-F) given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t get_instruction_category(uint16_t instruction) {
    return instruction >> (NIBBLE_SIZE * 3);
}

/* Returns the label of register X given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t get_register_x(uint16_t instruction) {
    return (instruction & NIBBLE_2) >> (NIBBLE_SIZE * 2);
}

/* Returns the label of register Y given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t get_register_y(uint16_t instruction) {
    return (instruction & NIBBLE_3) >> NIBBLE_SIZE;
}

/* Returns the value of 4-bit number N given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t get_4_bit_num(uint16_t instruction) {
    return instruction & NIBBLE_4;
}

/* Returns the value of 8-bit number NN given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t get_8_bit_num(uint16_t instruction) {
    return instruction & BYTE_2;
}

// Returns the memory address NNN of given CHIP-8 instruction `instruction`.
static uint16_t get_mem_addr(uint16_t instruction) {
    return instruction & MEM_ADDR;
}
