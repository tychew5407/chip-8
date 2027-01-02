/* File: emulator.c
 * ------------------
 * Implements the CHIP-8 emulator cycle: fetching, decoding, and executing.
 */

#include <time.h>
#include <stdio.h>
#include <errno.h>
#include <inttypes.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_audio.h>

#include "chip-8.h"

/* DEFINITIONS */
#define INSTRUCTIONS_PER_SEC 700
#define INSTRUCTIONS_PER_FRAME (INSTRUCTIONS_PER_SEC / TIMER_HZ)
#define NANOSECS_PER_SEC 1000000000
#define NANOSECS_PER_INSTRUCTION (NANOSECS_PER_SEC / INSTRUCTIONS_PER_SEC)

#define EMULATOR_INIT_FLAGS (SDL_INIT_AUDIO | SDL_INIT_VIDEO)
#define EMULATOR_NAME "Tyler's CHIP-8 Emulator"
#define EMULATOR_VER "1.0"
#define PIXEL_SIZE 16 // Size (in pixels) of each CHIP-8 pixel
#define APP_WIDTH (DISPLAY_WIDTH * PIXEL_SIZE)
#define APP_HEIGHT (DISPLAY_HEIGHT * PIXEL_SIZE)

#define OFF_PIXEL_R 0
#define OFF_PIXEL_G 0
#define OFF_PIXEL_B 0
#define OFF_PIXEL_A SDL_ALPHA_OPAQUE
#define ON_PIXEL_R 255
#define ON_PIXEL_G 255
#define ON_PIXEL_B 255
#define ON_PIXEL_A SDL_ALPHA_OPAQUE

#define QUIT_SCANCODE SDL_SCANCODE_ESCAPE

/* HELPER FUNCTIONS */
static void draw_display(chip_8 *c, SDL_Renderer *renderer);
static void decrement_timers(chip_8 *c);
static void update_keys(chip_8 *c);

/* GLOBAL VARIABLES */
static const SDL_Scancode KEY_SCANCODES[NUM_KEYS] = {
    SDL_SCANCODE_X, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3,
    SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_A,
    SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_Z, SDL_SCANCODE_C,
    SDL_SCANCODE_4, SDL_SCANCODE_R, SDL_SCANCODE_F, SDL_SCANCODE_V
};

static bool program_running = true;

int main(int argc, char *argv[]) {
    if (argc == 1) {
        fprintf(stderr, "Specify a CHIP-8 program to execute!\n");
        return 1;
    }

    SDL_SetAppMetadata(EMULATOR_NAME, EMULATOR_VER, NULL);
    
    if (!SDL_InitSubSystem(EMULATOR_INIT_FLAGS)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }

    const char *program_filename = argv[1];

    SDL_Window *window;
    SDL_Renderer *renderer;

    if (!SDL_CreateWindowAndRenderer(program_filename, APP_WIDTH, APP_HEIGHT, 0, &window, &renderer)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }

    chip_8 device;

    if (!init_chip_8(&device, program_filename)) {
        return 1;
    }
    
    int instruction_count = 0;

    while (program_running) {
        struct timespec next;

        if (clock_gettime(CLOCK_MONOTONIC, &next) == -1) {
            perror("clock_gettime");
            break;
        }

        next.tv_sec = next.tv_sec + ((next.tv_nsec + NANOSECS_PER_INSTRUCTION) / NANOSECS_PER_SEC);
        next.tv_nsec = (next.tv_nsec + NANOSECS_PER_INSTRUCTION) % NANOSECS_PER_SEC;

        update_keys(&device);

        uint16_t cur_instruction;

        if (!fetch(&device, &cur_instruction)) {
            fprintf(stderr, "Program counter went out of bounds in RAM! Exiting current program.\n");
            break;
        }
        
        execute(&device, cur_instruction);

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                program_running = false;
            }
        }

        if (instruction_count >= INSTRUCTIONS_PER_FRAME) {
            draw_display(&device, renderer);
            decrement_timers(&device);

            instruction_count = 0;
        }

        instruction_count += 1;

        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    SDL_Quit();
            
    return 0;
}

// Draws the CHIP-8 display onto the SDL_window
static void draw_display(chip_8 *c, SDL_Renderer *renderer) {
    if (!SDL_SetRenderDrawColor(renderer, OFF_PIXEL_R, OFF_PIXEL_G, OFF_PIXEL_B, OFF_PIXEL_A)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return;
    }

    if (!SDL_RenderClear(renderer)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return;
    }

    SDL_FRect on_pixel;
    if (!SDL_SetRenderDrawColor(renderer, ON_PIXEL_R, ON_PIXEL_G, ON_PIXEL_B, ON_PIXEL_A)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return;
    }

    for (int y = 0; y < DISPLAY_HEIGHT; y++) {
        for (int x = 0; x < DISPLAY_WIDTH; x++) {
            if (!c->display[x][y]) {
                continue;
            }

            on_pixel = (SDL_FRect) {
                .x = x * PIXEL_SIZE,
                .y = y * PIXEL_SIZE,
                .w = PIXEL_SIZE,
                .h = PIXEL_SIZE
            };

            if (!SDL_RenderFillRect(renderer, &on_pixel)) {
                fprintf(stderr, "%s\n", SDL_GetError());
                return;
            }
        }
    }

    if (!SDL_RenderPresent(renderer)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return;
    }
}

// Updates `c`'s `keys` field according to the SDL keyboard state
static void update_keys(chip_8 *c) {
    const bool *key_states = SDL_GetKeyboardState(NULL);

    // Check if should quit
    if (key_states[QUIT_SCANCODE]) {
        program_running = false;
        return;
    }

    for (int i = 0; i < NUM_KEYS; i++) {
        c->keys[i] = key_states[KEY_SCANCODES[i]];
    }
}

// Handles decrementing the 60hz delay and sound timers
static void decrement_timers(chip_8 *c) {
    c->delay_timer = (c->delay_timer == 0) ? 0 : c->delay_timer - 1;
    c->sound_timer = (c->sound_timer == 0) ? 0 : c->sound_timer - 1;
}
