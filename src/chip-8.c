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
#define NUM_DIGITS 16
#define DIGIT_HEIGHT 5
#define DIGIT_BYTES (DIGIT_HEIGHT * NUM_DIGITS)
#define FONT_ADDR 0x050
#define PROGRAM_ADDR 0x200
#define MAX_PROGRAM_SIZE (MEMORY_SIZE - PROGRAM_ADDR)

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

/* HELPER FUNCTION PROTOTYPES */
static void init_font(chip_8 *c);
static bool load_program(chip_8 *c, const char *filename);

bool init_chip_8(chip_8 *c, const char *filename) {
    c->program_counter = PROGRAM_ADDR;
    c->stack_pointer = 0;
    memset(c->keys, 0, NUM_KEYS);

    clear_display(c);
    init_font(c);
    return load_program(c, filename);
}

bool read_memory(const chip_8 *c, uint8_t buf[], const size_t n, const uint16_t addr) {
    if (addr + n > MEMORY_SIZE) {
        // Out of bounds, return false
        return false;
    }

    for (size_t i = 0; i < n; i++) {
        buf[i] = c->memory[addr + i];
    }

    return true;
}

bool write_memory(chip_8 *c, const uint16_t addr, const uint8_t byte) {
    if (addr >= MEMORY_SIZE) {
        // Out of bounds, return false
        return false;
    }

    c->memory[addr] = byte;
    return true;
}

void clear_display(chip_8 *c) {
    memset(c->display, 0, DISPLAY_WIDTH * DISPLAY_HEIGHT);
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
