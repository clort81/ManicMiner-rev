// Spectrum Display library Copyright (c) 2016-2021 Michael R. Cook
// Optimized and corrected for accurate ZX Spectrum memory layout (c) 2025

#include "headers.h"
#include "helpers.h"
#include "speccy_colour.h"
#include "globals.h"
#include "speccy_display.h"

// Precomputed lookup: byte -> 8 pixels (left to right: bit 7 to bit 0)
static uint8_t BYTE_TO_PIXELS[256][8];
static bool tables_initialized = false;

static void SpeccyDisplay_initTables() {
    if (tables_initialized) return;
    for (int b = 0; b < 256; b++) {
        for (int i = 0; i < 8; i++) {
            BYTE_TO_PIXELS[b][i] = (b >> (7 - i)) & 1;
        }
    }
    tables_initialized = true;
}

// Convert pixel coordinate (x, y) to ZX Spectrum screen memory address (16384–22527)
// x in [0,255], y in [0,191]
static inline int getSpectrumScreenAddr(int x, int y) {
    int xByte = x >> 3; // x / 8, gives 0–31
    // High byte: 010 y2 y1 y0 y7 y6
    uint8_t high = 0x40 | ((y & 7) << 3) | ((y >> 6) & 3);
    // Low byte: y5 y4 y3 x4 x3 x2 x1 x0
    uint8_t low = ((y >> 3) & 0x38) | xByte;
    return (high << 8) | low;
}

uint8_t SpeccyDisplay_read(int address) {
    assert(address >= 0 && address < DISPLAY_PIXELS);
    return speccy_display.screen[address];
}

void SpeccyDisplay_convertScreen() {
    SpeccyDisplay_initTables();
    SpeccyDisplay_toggleFlashing();

    uint8_t* screen = speccy_display.screen;

    for (int charY = 0; charY < 24; charY++) {
        int attrBase = 22528 + charY * 32;
        int third = charY / 8;
        int charRowInThird = charY % 8;

        for (int charX = 0; charX < 32; charX++) {
            uint8_t attrByte = Speccy_readMemory(attrBase + charX);
            Colour colour = SpeccyDisplay_colourFromAttribute(attrByte);

            uint8_t paper = colour.PAPER;
            uint8_t ink = colour.INK;
            if (colour.FLASH && speccy_display.flashState_) {
                std::swap(paper, ink);
            }
            if (colour.BRIGHT) {
                paper += 8;
                ink += 8;
            }

            for (int dy = 0; dy < 8; dy++) {
                int pixelY = charY * 8 + dy;
                if (pixelY >= 192) continue;

                // CORRECT Spectrum address:
                int addr = 16384
                         + third * 2048
                         + dy * 256
                         + charRowInThird * 32
                         + charX;

                uint8_t pixelByte = Speccy_readMemory(addr);
                const uint8_t* pixels = BYTE_TO_PIXELS[pixelByte];

                int base = pixelY * 256 + charX * 8;
                for (int dx = 0; dx < 8; dx++) {
                    screen[base + dx] = pixels[dx] ? ink : paper;
                }
            }
        }
    }
}

Colour SpeccyDisplay_colourFromAttribute(uint8_t attribute) {
    Colour colour = {};

    colour.FLASH   = ((attribute >> 7) & 1) == 1;
    colour.BRIGHT  = ((attribute >> 6) & 1) == 1;

    attribute &= 0x3F; // Clear flash/bright bits

    colour.PAPER = (attribute >> 3) & 0x07; // Bits 3-5
    colour.INK   = attribute & 0x07;        // Bits 0-2

    return colour;
}

void SpeccyDisplay_toggleFlashing() {
    static int lastTick = 0;

    int currentTick = getTickCount();
    if (currentTick - lastTick > 62) { // ~16 Hz flash rate
        lastTick = currentTick;
        speccy_display.flashState_ = !speccy_display.flashState_;
    }
}
