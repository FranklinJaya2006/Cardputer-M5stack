#pragma once
#include <Arduino.h>
#include <M5Cardputer.h>

enum class GirlPose {
    IDLE = 0,
    IDLE_BLINK,
    PUSH,
    RUN_1,
    RUN_2,
    DANCE_1,
    DANCE_2
};

inline uint16_t castoricePalette(char c) {
    switch (c) {
        case 'K': return 0x1884; // Dark outline / crown
        case 'C': return 0x6194; // Crown / dark purple
        case 'G': return 0xC39F; // Bright violet gem / flower
        case 'H': return 0xE71E; // Silver-lavender hair light
        case 'M': return 0xB59A; // Hair mid-tone
        case 'N': return 0x7B50; // Hair shadow
        case 'S': return 0xFDD7; // Skin
        case 'E': return 0x89BD; // Violet eyes
        case 'P': return 0xFB75; // Soft blush
        case 'W': return 0xFFFF; // White dress / ribbon
        case 'V': return 0x5190; // Deep purple glove / dress
        case 'L': return 0x9B7C; // Lavender wing / petal
        case 'F': return 0x3C86; // Flower stem green
        default:  return 0;
    }
}

// 24x26 Castorice (HSR) pixel sprite
inline void drawPixelGirl(int x, int y, int scale, GirlPose pose) {
    static const char* SPR_BASE[26] = {
        "..........K.K.K.........",
        ".........KCKGKCK........",
        "........KCCCCCCCK.......",
        ".......KHHHHHHHHHK......",
        "......KHHHMHHHMHHHK.....",
        ".....KHHMHHCGCHHMHHK....",
        "....KHHMHHHHHHHHHMHHK...",
        "....KHMSHSSSSSSSHSMHK...",
        "....SHMSESSSSSSESMHS....",
        "...KMHHSPSSSSSSPSHHMK...",
        "...KHMHHSSSSSSSSSHMHK...",
        "..KMMK.MMMVVVVVMMM.KMMK.",
        "..KHK...KWWWWWWWK...KHK.",
        ".KMK...KWWVVVVVWWK...KMK",
        ".KHK..KVVWWLLLWWVVK..KHK",
        ".KMK..KVV.KWWWK.VVK.GKMK",
        ".KWK..KK.KWWWWWK.KKFGKWK",
        ".KMK....KWWVVVWWK...KMK.",
        "..KHK..KLLWWWWWLLK..KHK.",
        "..KMK..KLVVVVVVVLK..KMK.",
        "...KK...KLL...LLK...KK..",
        "........KWW...WWK.......",
        "........KWW...WWK.......",
        "........KSS...SSK.......",
        "........KVV...VVK.......",
        "........................"
    };

    static const char* SPR_PUSH[26] = {
        "..........K.K.K.........",
        ".........KCKGKCK........",
        "........KCCCCCCCK.......",
        ".......KHHHHHHHHHK......",
        "......KHHHMHHHMHHHK.....",
        ".....KHHMHHCGCHHMHHK....",
        "....KHHMHHHHHHHHHMHHK...",
        "....KHMSHSSSSSSSHSMHK...",
        "....SHMSESSSSSSESMHS....",
        "...KMHHSPSSSSSSPSHHMK...",
        "...KHMHHSSSSSSSSSHMHK...",
        "..KMMK..MMVVVVVMM..KMMK.",
        "..KHK....KWWWWWWK...KHK.",
        ".KMK....KWWVVVVWWK..KMK.",
        ".KHK...KVVWWLLLWWVVVVVK.",
        ".KMK...KVV.KWWWK..KKKK..",
        ".KWK...KK.KWWWWWK.......",
        ".KMK.....KWWVVVWWK......",
        "..KHK...KLLWWWWWLLK.....",
        "..KMK...KLVVVVVVVLK.....",
        "...KK....KLL...LLK......",
        "........KWW.....WWK.....",
        "........KWW.....WWK.....",
        "........KSS.....SSK.....",
        "........KVV.....VVK.....",
        "........................"
    };

    static const char* SPR_RUN1[26] = {
        "..........K.K.K.........",
        ".........KCKGKCK........",
        "........KCCCCCCCK.......",
        ".......KHHHHHHHHHK......",
        "......KHHHMHHHMHHHK.....",
        ".....KHHMHHCGCHHMHHK....",
        "....KHHMHHHHHHHHHMHHK...",
        "....KHMSHSSSSSSSHSMHK...",
        "....SHMSESSSSSSESMHS....",
        "..KKMHHSPSSSSSSPSHHMK...",
        ".KMKHMHHSSSSSSSSSHMHK...",
        "KHK.KMM.MMVVVVVMM.......",
        "KWK.....KWWWWWWWK.......",
        "KMK....KWWVVVVVWWK......",
        ".KK...KVVWWLLLWWVVK.....",
        "......KK..KWWWK..KK.....",
        ".........KWWWWWK........",
        "........KWWVVVWWK.......",
        ".......KLLWWWWWLLK......",
        ".......KLVVVVVVVLK......",
        "........KLL...LLK.......",
        "......KWW.......WWK.....",
        ".....KWW.........WWK....",
        ".....KSS.........SSK....",
        ".....KVV.........VVK....",
        "........................"
    };

    static const char* SPR_RUN2[26] = {
        "........................",
        "..........K.K.K.........",
        ".........KCKGKCK........",
        "........KCCCCCCCK.......",
        ".......KHHHHHHHHHK......",
        "......KHHHMHHHMHHHK.....",
        ".....KHHMHHCGCHHMHHK....",
        "....KHHMHHHHHHHHHMHHK...",
        "....KHMSHSSSSSSSHSMHK...",
        "....SHMSESSSSSSESMHS....",
        "..KKMHHSPSSSSSSPSHHMK...",
        ".KMKHMHHSSSSSSSSSHMHK...",
        ".KHK....MMVVVVVMM.......",
        ".KWK....KWWWWWWWK.......",
        "..KK...KWWVVVVVWWK......",
        "......KVVWWLLLWWVVK.....",
        "......KK..KWWWK..KK.....",
        ".........KWWWWWK........",
        "........KWWVVVWWK.......",
        ".......KLLWWWWWLLK......",
        ".......KLVVVVVVVLK......",
        "........KLL...LLK.......",
        "........KWW...WWK.......",
        "........KSS...SSK.......",
        "........KVV...VVK.......",
        "........................"
    };

    const char** spr = SPR_BASE;
    if (pose == GirlPose::PUSH) spr = SPR_PUSH;
    else if (pose == GirlPose::RUN_1) spr = SPR_RUN1;
    else if (pose == GirlPose::RUN_2) spr = SPR_RUN2;

    int yOff = (pose == GirlPose::DANCE_1) ? -1 : 0;

    for (int row = 0; row < 26; ++row) {
        for (int col = 0; col < 24; ++col) {
            char ch = spr[row][col];
            if (ch == '.') continue;
            // Blinking eyes on IDLE_BLINK
            if (pose == GirlPose::IDLE_BLINK && row == 8 && (col == 7 || col == 16)) {
                ch = 'N';
            }
            uint16_t color = castoricePalette(ch);
            M5Cardputer.Display.fillRect(x + col * scale, y + (row + yOff) * scale, scale, scale, color);
        }
    }
}

// Small glowing purple butterfly (7x5 pixels)
inline void drawButterfly(int x, int y, int s, bool flap) {
    uint16_t wing = 0xB39F;
    uint16_t tip  = 0x6194;
    if (flap) {
        M5Cardputer.Display.fillRect(x, y, 2 * s, 2 * s, tip);
        M5Cardputer.Display.fillRect(x + 4 * s, y, 2 * s, 2 * s, tip);
        M5Cardputer.Display.fillRect(x + s, y + s, 4 * s, 2 * s, wing);
        M5Cardputer.Display.fillRect(x + 2 * s, y + s, 2 * s, 3 * s, 0xFFFF);
    } else {
        M5Cardputer.Display.fillRect(x + s, y + s, 2 * s, 2 * s, wing);
        M5Cardputer.Display.fillRect(x + 3 * s, y + s, 2 * s, 2 * s, wing);
        M5Cardputer.Display.fillRect(x + 2 * s, y + s, 2 * s, 3 * s, 0xFFFF);
    }
}

// Small blue soul-wisp (5x7 pixels)
inline void drawSoulWisp(int x, int y, int s, bool up) {
    int dy = up ? -s : 0;
    M5Cardputer.Display.fillRect(x + s, y + dy, s, s, 0xA7FF);
    M5Cardputer.Display.fillRect(x, y + s + dy, 3 * s, 2 * s, 0x4E7F);
    M5Cardputer.Display.fillRect(x + s, y + s + dy, s, 2 * s, 0xFFFF);
    M5Cardputer.Display.fillRect(x + s, y + 3 * s + dy, s, s, 0x3C9F);
}
