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
#include <time.h>
#include <stdlib.h>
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

#define REGISTER_DIGITS 3 // in base 10; a register's max value goes up to 255 (3 digits)
#define NO_KEY NUM_KEYS

// For printing displays
#define EMPTY_BOX "\u2591"
#define FILLED_BOX "\u2588"

// Instructions/Configurations
#define NUM_INSTRUCTION_CATEGORIES 16
#define SET_ON_SHIFT 1 // On shift instructions, set the value of VX to the value of VY
#define USE_BXNN 0 // TODO: make configurable by emulator
#define FX0A_WAIT_RELEASE 1 // On FX0A, resume execution only when the key is released
#define BITWISE_RESET_VF 1 // On bitwise ops, reset VF to 0
#define MEMORY_INCREMENT 1 // On storing/loading memory, increment I
#define SHIFTING_SET_VY 1 

// Bitmasks for decoding instructions
#define NIBBLE_1 0xF000
#define NIBBLE_2 0x0F00
#define NIBBLE_3 0x00F0
#define NIBBLE_4 0x000F
#define BYTE_2 (NIBBLE_3 | NIBBLE_4)
#define MEM_ADDR (NIBBLE_2 | BYTE_2)

// Hardcoded instruction codes/suffixes
#define CLEAR_SCREEN 0x00E0 // 0 instructions
#define RETURN 0x00EE

#define IF_PRESSED 0x9E // E instructions
#define IF_NOT_PRESSED 0xA1

#define SET_X_TO_DT 0x07 // F instructions
#define SET_DT_TO_X 0x15
#define SET_ST_TO_X 0x18
#define ADD_TO_INDEX 0x1E
#define GET_KEY 0x0A
#define FONT_CH 0x29
#define CONVERT_DEC 0x33
#define STORE_MEM 0x55
#define LOAD_MEM 0x65

/* CHIP-8 instructions fall into categories based on its first nibble.
 * `category_handler` functions are functions that handle further 
 * decoding and execution.
 */
typedef void (*category_handler)(chip_8 *c, uint16_t instruction);

/* HELPER FUNCTION PROTOTYPES */
static bool load_program(chip_8 *c, const char *filename);
static bool read_memory(const chip_8 *c, uint8_t buf[], const size_t n, const uint16_t addr);
static bool write_memory(chip_8 *c, const uint16_t addr, const uint8_t bytes[], const size_t n_bytes);
static void clear_display(chip_8 *c);
static bool push_stack(chip_8 *c);
static bool pop_stack(chip_8 *c);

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

// Error reporting functions
static void throw_invalid_instruction(uint16_t instruction); // TODO: exit/handle memory + stack overflow errors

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

// For instruction FX0A: key waiting to be released if configured. 
static uint8_t waiting_key = NO_KEY;

/* FUNCTION DEFINITIONS */

bool init_chip_8(chip_8 *c, const char *filename) {
    srand(time(NULL));

    c->program_counter = PROGRAM_ADDR;
    c->stack_pointer = 0;
    c->index_register = 0;
    c->delay_timer = 0;
    c->sound_timer = 0;
    memset(c->keys, 0, NUM_KEYS);

    clear_display(c);
    write_memory(c, FONT_ADDR, DIGIT_SPRITES, DIGIT_BYTES);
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
        fprintf(stderr, "Out of bounds error for read_memory\n");
        exit(EXIT_FAILURE);
        return false;
    }

    for (size_t i = 0; i < n; i++) {
        buf[i] = c->memory[addr + i];
    }

    return true;
}

/* Writes to `c`'s memory at address `addr` with `n_bytes` bytes of
 * `bytes`.
 *
 * Returns true if successful, and false otherwise (if addr is out
 * of bounds).
 */
static bool write_memory(chip_8 *c, const uint16_t addr, const uint8_t bytes[], const size_t n_bytes) {
    if (addr + n_bytes > MEMORY_SIZE) {
        // Out of bounds, return false
        fprintf(stderr, "Out of bounds error for write_memory\n");
        exit(EXIT_FAILURE);
        return false;
    }

    for (size_t i = 0; i < n_bytes; i++) {
        c->memory[addr + i] = bytes[i];
    }

    return true;
}

// Clears `c`'s display.
static void clear_display(chip_8 *c) {
    memset(c->display, 0, DISPLAY_WIDTH * DISPLAY_HEIGHT);
}

/* Helper function to push the current PC onto the stack. Returns true
 * if successful, and false if stack overflow occurs. 
 */
static bool push_stack(chip_8 *c) {
    if (c->stack_pointer >= STACK_CAPACITY) {
        return false;
    }

    c->stack[c->stack_pointer] = c->program_counter;
    c->stack_pointer++;
    return true;
}

/* Helper function to pop from `c`'s stack. Returns true if successful,
 * and false if stack underflow occurs.
 */
static bool pop_stack(chip_8 *c) {
    if (c->stack_pointer == 0) {
        return false;
    }

    c->stack_pointer -= 1;
    c->program_counter = c->stack[c->stack_pointer];
    return true;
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
    } else if (instruction == RETURN && !pop_stack(c)) {
        fprintf(stderr, "Stack underflow occurred!\n");
    }

}

static void op_jump(chip_8 *c, uint16_t instruction) {
    /* 1NNN represents the jump instruction, setting
     * `c`'s PC to 0xNNN.
     */

    c->program_counter = get_mem_addr(instruction);
}

static void op_call(chip_8 *c, uint16_t instruction) {
    /* 2NNN calls the subroutine at memory location NNN,
     * pushing the current `c`'s PC onto its stack and setting
     * it to NNN.
     */
    if (!push_stack(c)) {
        fprintf(stderr, "Stack overflow occurred!\n");
        return;
    }

    op_jump(c, instruction);
}

static void op_skip_NN_eq(chip_8 *c, uint16_t instruction) {
    /* 3XNN skips one instruction if the value in register VX
     * is equal to NN.
     */
    if (*get_register_x_val(c, instruction) == get_8_bit_num(instruction)) {
        c->program_counter += INSTRUCTION_BYTES;
    }
}

static void op_skip_NN_neq(chip_8 *c, uint16_t instruction) {
    /* 4XNN skips one instruction if the value in register VX
     * is *not* equal to NN.
     */
    if (*get_register_x_val(c, instruction) != get_8_bit_num(instruction)) {
        c->program_counter += INSTRUCTION_BYTES;
    }
}

static void op_skip_XY_eq(chip_8 *c, uint16_t instruction) {
    /* 5XY0 skips one instruction if the value in register VX
     * is equal to the value in register VY.
     */
    if (*get_register_x_val(c, instruction) == *get_register_y_val(c, instruction)) {
        c->program_counter += INSTRUCTION_BYTES;
    }
}

static void op_set(chip_8 *c, uint16_t instruction) {
    // 6XNN sets the register VX to the value NN.
    *get_register_x_val(c, instruction) = get_8_bit_num(instruction);
}

static void op_add(chip_8 *c, uint16_t instruction) {
    // 7XNN adds the value NN to register VX.
    *get_register_x_val(c, instruction) += get_8_bit_num(instruction);
}

static void op_logic(chip_8 *c, uint16_t instruction) {
    /* 8XYN does the appropriate arithmetic/logical operation
     * depending on N.
     */
    uint8_t *register_x = get_register_x_val(c, instruction);
    uint8_t *register_y = get_register_y_val(c, instruction);

    switch (get_4_bit_num(instruction)) {
        case 0: // Set 
            *register_x = *register_y;
            break;

        case 1: // Binary OR
            if (BITWISE_RESET_VF) {
                c->registers[FLAG_REGISTER] = 0;
            }
            *register_x |= *register_y;
            break;

        case 2: // Binary AND
            if (BITWISE_RESET_VF) {
                c->registers[FLAG_REGISTER] = 0;
            }
            *register_x &= *register_y;
            break;

        case 3: // Logical XOR
            if (BITWISE_RESET_VF) {
                c->registers[FLAG_REGISTER] = 0;
            }
            *register_x ^= *register_y;
            break;

        case 4: { // Add
            uint16_t sum = *register_x + *register_y;
            *register_x = sum;
            c->registers[FLAG_REGISTER] = sum > UINT8_MAX;
            break;
        }

        case 5: { // Subtract (VX - VY)
            int16_t diff = *register_x - *register_y;
            *register_x = diff;
            c->registers[FLAG_REGISTER] = diff >= 0;
            break;
        }

        case 6: { // Bitshift right
            if (SET_ON_SHIFT) {
                *register_x = *register_y;
            }
            uint8_t flag_val = *register_x & 1;
            *register_x >>= 1;
            c->registers[FLAG_REGISTER] = flag_val;
            break;
        }

        case 7: { // Subtract (VY - VX)
            int16_t diff = *register_y - *register_x;
            *register_x = diff;
            c->registers[FLAG_REGISTER] = diff >= 0;
            break;
        }

        case 0xE: // Bitshift left
            if (SET_ON_SHIFT) {
                *register_x = *register_y;
            }
            uint8_t flag_val = (*register_x & (1 << (BYTE_SIZE - 1))) >> (BYTE_SIZE - 1);
            *register_x <<= 1;
            c->registers[FLAG_REGISTER] = flag_val;
            break;

        default:
            throw_invalid_instruction(instruction);
    }
}

static void op_skip_XY_neq(chip_8 *c, uint16_t instruction) {
    /* 9XY0 skips one instruction if the value in register VX
     * is *not* equal to the value in register VY.
     */
    if (*get_register_x_val(c, instruction) != *get_register_y_val(c, instruction)) {
        c->program_counter += INSTRUCTION_BYTES;
    }
}

static void op_set_index(chip_8 *c, uint16_t instruction) {
    // ANNN sets register I to the value NNN.
    c->index_register = get_mem_addr(instruction);
}

static void op_jump_offset(chip_8 *c, uint16_t instruction) {
    /* BNNN / BXNN jumps to the address NNN plus the value of
     * either register V0 or VX, depending on the configuration.
     */
    uint8_t register_val = (USE_BXNN) ? *get_register_x_val(c, instruction) : c->registers[0];
    c->program_counter = get_mem_addr(instruction) + register_val;
}

static void op_random(chip_8 *c, uint16_t instruction) {
    /* CXNN generates a random number and binary ANDs it with
     * value NN, and puts that value into register VX.
     */
    *get_register_x_val(c, instruction) = (rand() % UINT8_MAX) & get_8_bit_num(instruction);
}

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

    c->registers[FLAG_REGISTER] = 0;

    for (uint8_t y = start_y; y < start_y + pixel_height; y++) {
        if (y >= DISPLAY_HEIGHT) {
            break;
        }

        for (uint8_t x = start_x; x < start_x + BYTE_SIZE; x++) {
            if (x >= DISPLAY_WIDTH) {
                break;
            }

            bool prev = c->display[x][y];
            c->display[x][y] ^= !!(sprite[y - start_y] & (1 << (BYTE_SIZE - 1 - x + start_x)));

            if (prev && !c->display[x][y]) {
                // Pixel got flipped off, so set register VF to 1.
                c->registers[FLAG_REGISTER] = 1;
            }
        }
    }
}

static void op_skip_key(chip_8 *c, uint16_t instruction) {
    /* - EX9E skips one instruction if the key corresponding to
     *   the value in VX is pressed.
     * - EXA1 skips one instruction if the key corresponding to
     *   the value in VX is *not* pressed.
     */
    uint8_t nn = get_8_bit_num(instruction);
    if (nn != IF_PRESSED && nn != IF_NOT_PRESSED) {
        throw_invalid_instruction(instruction);
    }

    c->program_counter += INSTRUCTION_BYTES * (c->keys[*get_register_x_val(c, instruction)] ^ (nn == IF_NOT_PRESSED));
}

static void op_misc_F(chip_8 *c, uint16_t instruction) {
    /* FXNN instructions represent a wide range of miscellaneous
     * operations depending on NN.
     */
    uint8_t *register_x = get_register_x_val(c, instruction);

    switch (get_8_bit_num(instruction)) {
        case SET_X_TO_DT:
            *register_x = c->delay_timer;
            break;

        case SET_DT_TO_X:
            c->delay_timer = *register_x;
            break;

        case SET_ST_TO_X:
            c->sound_timer = *register_x;
            break;

        case ADD_TO_INDEX:
            c->index_register += *register_x;
            if (c->index_register >= MEMORY_SIZE) {
                c->index_register %= MEMORY_SIZE;
                c->registers[FLAG_REGISTER] = 1;
            }
            break;

        case GET_KEY: {
            if (waiting_key == NO_KEY) {
                bool key_found = false;
                for (int i = 0; i < NUM_KEYS; i++) {
                    if (c->keys[i]) {
                        key_found = true;
                        *register_x = i;
                        waiting_key = i;
                        break;
                    }
                }

                if (key_found && !FX0A_WAIT_RELEASE) {
                    waiting_key = NO_KEY;
                    break;
                }
            } else if (!c->keys[waiting_key]) {
                waiting_key = NO_KEY;
                break;
            }

            c->program_counter -= INSTRUCTION_BYTES;
            break;
        }

        case FONT_CH: {
            uint8_t digit = *register_x & ((1 << NIBBLE_SIZE) - 1);
            c->index_register = FONT_ADDR + digit * DIGIT_HEIGHT;
            break;
        }

        case CONVERT_DEC: {
            uint8_t digits[REGISTER_DIGITS] = {0};
            uint8_t val = *register_x;
            
            for (int i = REGISTER_DIGITS - 1; i >= 0; i--) {
                digits[i] = val % 10;
                val /= 10;
            }
            
            write_memory(c, c->index_register, digits, REGISTER_DIGITS);
            break;
        }

        case STORE_MEM: {
            const size_t n_registers = ((instruction & NIBBLE_2) >> (NIBBLE_SIZE * 2)) + 1;
            write_memory(c, c->index_register, c->registers, n_registers);

            if (MEMORY_INCREMENT) {
                c->index_register += n_registers;
            }
            break;
        }

        case LOAD_MEM: {
            const size_t n_registers = ((instruction & NIBBLE_2) >> (NIBBLE_SIZE * 2)) + 1;
            read_memory(c, c->registers, n_registers, c->index_register);

            if (MEMORY_INCREMENT) {
                c->index_register += n_registers;
            }
            break;
        }

        default:
            throw_invalid_instruction(instruction);
            break;

    }
}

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

/* ERROR REPORTING FUNCTIONS */
static void throw_invalid_instruction(uint16_t instruction) {
    fprintf(stderr, "%04x is an invalid instruction!\n", instruction);
    exit(EXIT_FAILURE);
}

