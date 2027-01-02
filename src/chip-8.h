/* File: chip-8.h
 * ---------------
 * This file defines the CHIP-8 features.
 */

#ifndef CHIP_8_H
#define CHIP_8_H

#include <stdint.h>
#include <stdbool.h>

/* DEFINITIONS */
#define NUM_REGISTERS 16
#define MEMORY_SIZE (4 * 1024)
#define STACK_CAPACITY 16
#define NUM_KEYS 16
#define DISPLAY_WIDTH 64
#define DISPLAY_HEIGHT 32
#define INSTRUCTION_BYTES 2
#define TIMER_HZ 60 // timer decrements 60 times/sec

typedef struct {
    uint8_t registers[NUM_REGISTERS]; // 16 8-bit registers (0x00-0xFF), labeled V0 to VF.
    uint16_t index_register;          // Special 16-bit register used for storing memory addresses (0x000-0xFFF)
    uint16_t program_counter;         // Special 16-bit register used for storing the address of the next instruction to execute.
                                      
    uint8_t memory[MEMORY_SIZE];      /* 4KB bytes of memory, addressed from 0x000-0xFFF. It is segmented into three parts:
                                       *   - 0x000-0x1FF: reserved for the CHIP-8 interpreter, not used for the emulator
                                       *   - 0x050-0x09F: storage for built-in characters (0-F), for read-only memory
                                       *   - 0x200-0xFFF: instructions + other storage
                                       */

    uint16_t stack[STACK_CAPACITY];   // Stack that can hold 16 PCs
    uint8_t stack_pointer;            // Index of the current location of the stack
                                      
    bool display[DISPLAY_WIDTH][DISPLAY_HEIGHT];
    uint8_t delay_timer;
    uint8_t sound_timer;
    bool keys[NUM_KEYS]; // 16 keys (0-F), either pressed (true) or not pressed (false)
    
} chip_8;
    
/* FUNCTION PROTOTYPES */

/* Initializes chip_8 state to proceed with program execution.
 * Returns true if initialization was successful, and false otherwise.
 * Prints out errors if false is returned.
 */
bool init_chip_8(chip_8 *c, const char *filename);

/* Helper function that populates `instruction` with the
 * 16-bit instruction pointed at by `c`'s program counter, then
 * increments the PC by 2. Returns true if successful, and false
 * otherwise (if program counter runs out of bounds). 
 */
bool fetch(chip_8 *c, uint16_t *instruction);

/* Helper function that decodes and executes the instruction
 * associated with the CHIP-8 `instruction`.
 */
void execute(chip_8 *c, uint16_t instruction);

#endif
