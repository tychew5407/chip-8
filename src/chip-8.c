/* File: chip-8.c
 * ---------------
 * Implements features for CHIP-8 specs.
 */

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <string.h>
#include <assert.h>
#include "chip-8.h"

/* DEFINITIONS */
#define BYTE_SIZE 8
#define NIBBLE_SIZE 4

#define FLAG_REGISTER 0xF

#define NUM_DIGITS 16
#define DIGIT_HEIGHT 5
#define DIGIT_BYTES (DIGIT_HEIGHT * NUM_DIGITS)
#define FONT_ADDR 0x050
#define PROGRAM_ADDR 0x200
#define MAX_PROGRAM_SIZE (MEMORY_SIZE - PROGRAM_ADDR)

// For printing displays
#define EMPTY_BOX "\u2591"
#define FILLED_BOX "\u2588"

// Instructions
#define NUM_INSTRUCTION_CATEGORIES 16

// Bitmasks for decoding instructions
#define NIBBLE_1 0xF000
#define NIBBLE_2 0x0F00
#define NIBBLE_3 0x00F0
#define NIBBLE_4 0x000F
#define BYTE_2 (NIBBLE_3 | NIBBLE_4)
#define MEM_ADDR (NIBBLE_2 | BYTE_2)

// Hardcoded instruction codes
#define CLEAR_SCREEN 0x00E0

/* CHIP-8 instructions fall into categories based on its first nibble.
 * `category_handler` functions are functions that handle further 
 * decoding and execution.
 */
typedef void (*category_handler)(chip_8 *c, uint16_t instruction);

/* HELPER FUNCTION PROTOTYPES */
static void init_font(chip_8 *c);
static bool load_program(chip_8 *c, const char *filename);
static bool read_memory(const chip_8 *c, uint8_t buf[], const size_t n, const uint16_t addr);
static bool write_memory(chip_8 *c, const uint16_t addr, const uint8_t byte);
static void clear_display(chip_8 *c);
static void print_display(chip_8 *c);

/* Instruction category handler functions,
 * listed in order of the associated instruction's
 * first nibble, ascending (0-F).
 */
static void op_misc_0(chip_8 *c, uint16_t instruction);
static void op_jump(chip_8 *c, uint16_t instruction);
static void op_call(chip_8 *c, uint16_t instruction);
static void op_skip_NN_eq(chip_8 *c, uint16_t instruction);
static void op_skip_NN_neq(chip_8 *c, uint16_t instruction);
static void op_skip_XY_eq(chip_8 *c, uint16_t instruction);
static void op_set(chip_8 *c, uint16_t instruction);
static void op_add(chip_8 *c, uint16_t instruction);
static void op_logic(chip_8 *c, uint16_t instruction);
static void op_skip_XY_neq(chip_8 *c, uint16_t instruction);
static void op_set_index(chip_8 *c, uint16_t instruction);
static void op_jump_offset(chip_8 *c, uint16_t instruction);
static void op_random(chip_8 *c, uint16_t instruction);
static void op_display(chip_8 *c, uint16_t instruction);
static void op_skip_key(chip_8 *c, uint16_t instruction);
static void op_misc_F(chip_8 *c, uint16_t instruction);

// Instruction decoding helper functions
static uint8_t get_instruction_category(uint16_t instruction);
static uint8_t *get_register_x_val(chip_8 *c, uint16_t instruction);
static uint8_t *get_register_y_val(chip_8 *c, uint16_t instruction);
static uint8_t get_4_bit_num(uint16_t instruction);
static uint8_t get_8_bit_num(uint16_t instruction);
static uint16_t get_mem_addr(uint16_t instruction);

/* GLOBAL VARIABLES */

/* Sprite data for built-in font. Each digit is
 * 4 pixels wide and 5 pixels tall.
 */
static const uint8_t DIGIT_SPRITES[DIGIT_BYTES] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F
};

// Indexed via the value of the instruction's first nibble (0-F)
static const category_handler category_handlers[NUM_INSTRUCTION_CATEGORIES] = {
    op_misc_0, op_jump, op_call, op_skip_NN_eq,
    op_skip_NN_neq, op_skip_XY_eq, op_set, op_add,
    op_logic, op_skip_XY_neq, op_set_index, op_jump_offset,
    op_random, op_display, op_skip_key, op_misc_F
};

/* FUNCTION DEFINITIONS */

bool init_chip_8(chip_8 *c, const char *filename) {
    c->program_counter = PROGRAM_ADDR;
    c->stack_pointer = 0;
    c->index_register = 0;
    memset(c->keys, 0, NUM_KEYS);

    clear_display(c);
    init_font(c);
    return load_program(c, filename);
}

bool fetch(chip_8 *c, uint16_t *instruction) {
    uint8_t buf[INSTRUCTION_BYTES]; // MSB, LSB; since instructions are stored in big-endian
    if (!read_memory(c, buf, INSTRUCTION_BYTES, c->program_counter)) {
        return false;
    }
    (*instruction) = buf[1] | (buf[0] << BYTE_SIZE);
    c->program_counter += INSTRUCTION_BYTES;
    return true;
}

void execute(chip_8 *c, uint16_t instruction) {
    category_handlers[get_instruction_category(instruction)](c, instruction);
}

/* Reads `n` bytes from `c`'s memory at address `addr` into `buf`.
 * Returns true if successful, and false otherwise (if addr + n is
 * out of bounds).
 */
static bool read_memory(const chip_8 *c, uint8_t buf[], const size_t n, const uint16_t addr) {
    if (addr + n > MEMORY_SIZE) {
        // Out of bounds, return false
        return false;
    }

    for (size_t i = 0; i < n; i++) {
        buf[i] = c->memory[addr + i];
    }

    return true;
}

/* Writes to `c`'s memory at address `addr` with byte `byte`.
 * Returns true if successful, and false otherwise (if addr is out
 * of bounds).
 */
static bool write_memory(chip_8 *c, const uint16_t addr, const uint8_t byte) {
    if (addr >= MEMORY_SIZE) {
        // Out of bounds, return false
        return false;
    }

    c->memory[addr] = byte;
    return true;
}

// Clears `c`'s display.
static void clear_display(chip_8 *c) {
    memset(c->display, 0, DISPLAY_WIDTH * DISPLAY_HEIGHT);
    print_display(c);
}

// Helper function to print the display as ASCII chars on the terminal.
static void print_display(chip_8 *c) {
    printf("\033[2J\033[H");
    fflush(stdout);
    for (int y = 0; y < DISPLAY_HEIGHT; y++) {
        for (int x = 0; x < DISPLAY_WIDTH; x++) {
            if (c->display[x][y]) {
                printf(FILLED_BOX);
            } else {
                printf(EMPTY_BOX);
            }
        }
        printf("\n");
    }
    printf("\n");
    fflush(stdout);
}

// Writes the built-in font sprite information into memory
static void init_font(chip_8 *c) {
    for (int i = 0; i < DIGIT_BYTES; i++) {
        write_memory(c, FONT_ADDR + i, DIGIT_SPRITES[i]);
    }
}

// Loads program to memory
static bool load_program(chip_8 *c, const char *filename) {
    FILE *program_file = fopen(filename, "rb");
    
    if (!program_file) {
        perror("fopen");
        return false;
    }

    size_t read_bytes = fread(c->memory + PROGRAM_ADDR, 1, MAX_PROGRAM_SIZE, program_file);

    if (ferror(program_file)) {
        perror("fread"); 
        fclose(program_file);
        return false;
    }

    bool too_large = (read_bytes == MAX_PROGRAM_SIZE) && fgetc(program_file) != EOF;

    if (too_large) {
        fprintf(stderr, "load_program: %s is too large to load into memory.\n", filename);
        fclose(program_file);
        return false;
    }

    if (fclose(program_file) == EOF) {
        perror("fclose");
        return false;
    }

    return true;
}

/* INSTRUCTION CATEGORY HANDLER FUNCTIONS:
 * listed in order of the associated instruction's
 * first nibble, ascending (0-F).
 */
static void op_misc_0(chip_8 *c, uint16_t instruction) {
    /* Instruction is either 0NNN, 00E0, or 00EE:
     * - 0NNN (execute machine language routine) is a no-op for this emulator.
     * - 00E0 will clear screen.
     * - 00EE returns, setting PC to the stack's popped value.
     */

    if (instruction == CLEAR_SCREEN) {
        clear_display(c);
        return;
    }

    // TODO: implement 00EE
}

static void op_jump(chip_8 *c, uint16_t instruction) {
    /* 1NNN represents the jump instruction, setting
     * `c`'s PC to 0xNNN.
     */

    c->program_counter = get_mem_addr(instruction);
}

static void op_call(chip_8 *c, uint16_t instruction) {}
static void op_skip_NN_eq(chip_8 *c, uint16_t instruction) {}
static void op_skip_NN_neq(chip_8 *c, uint16_t instruction) {}
static void op_skip_XY_eq(chip_8 *c, uint16_t instruction) {}

static void op_set(chip_8 *c, uint16_t instruction) {
    // 6XNN sets the register VX to the value NN.
    *get_register_x_val(c, instruction) = get_8_bit_num(instruction);
}

static void op_add(chip_8 *c, uint16_t instruction) {
    // 7XNN adds the value NN to register VX.
    *get_register_x_val(c, instruction) += get_8_bit_num(instruction);
}

static void op_logic(chip_8 *c, uint16_t instruction) {}
static void op_skip_XY_neq(chip_8 *c, uint16_t instruction) {}

static void op_set_index(chip_8 *c, uint16_t instruction) {
    // ANNN sets register I to the value NNN.
    c->index_register = get_mem_addr(instruction);
}

static void op_jump_offset(chip_8 *c, uint16_t instruction) {}
static void op_random(chip_8 *c, uint16_t instruction) {}

static void op_display(chip_8 *c, uint16_t instruction) {
    /* DXYN sets `c->display` to reflect a new drawn sprite
     * N pixels tall from memory location held in
     * `c->index_register` at the X-coord held in register
     * VX and Y-coord held in register VY. Starting positions
     * wrap while drawings do not wrap. If any pixels are
     * flipped off as a result, register VF is set to 1.
     */
    const uint8_t pixel_height = get_4_bit_num(instruction);
    uint8_t sprite[pixel_height];

    if (!read_memory(c, sprite, pixel_height, c->index_register)) {
        fprintf(stderr, "(`read_memory` called from `op_display`; returning without displaying...)\n");
        return;
    }
    
    const uint8_t start_x = *(get_register_x_val(c, instruction)) % DISPLAY_WIDTH;
    const uint8_t start_y = *(get_register_y_val(c, instruction)) % DISPLAY_HEIGHT;

    for (uint8_t y = start_y; y < start_y + pixel_height; y++) {
        if (y >= DISPLAY_HEIGHT) {
            break;
        }

        for (uint8_t x = start_x; x < start_x + BYTE_SIZE; x++) {
            if (x >= DISPLAY_WIDTH) {
                break;
            }
            
            c->display[x][y] ^= sprite[y - start_y] & (1 << (BYTE_SIZE - 1 - x + start_x));

            if (!c->display[x][y]) {
                // Pixel got flipped off, so set register VF to 1.
                c->registers[FLAG_REGISTER] = 1;
            }
        }
    }

    print_display(c);
}

static void op_skip_key(chip_8 *c, uint16_t instruction) {}
static void op_misc_F(chip_8 *c, uint16_t instruction) {}

/* DECODING HELPER FUNCTIONS */

/* Returns the instruction category (0-F) given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t get_instruction_category(uint16_t instruction) {
    return (instruction & NIBBLE_1) >> (NIBBLE_SIZE * 3);
}

/* Returns a pointer to the value of register X given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t *get_register_x_val(chip_8 *c, uint16_t instruction) {
    return &(c->registers[(instruction & NIBBLE_2) >> (NIBBLE_SIZE * 2)]);
}

/* Returns a pointer to the value of register Y given a CHIP-8 instruction
 * `instruction`.
 */
static uint8_t *get_register_y_val(chip_8 *c, uint16_t instruction) {
    return &(c->registers[(instruction & NIBBLE_3) >> NIBBLE_SIZE]);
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
