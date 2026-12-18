#pragma once
#include <Arduino.h>
#include <M5Cardputer.h>

enum class GirlPose {
    IDLE = 0,
    PUSH,
    RUN_1,
    RUN_2,
    DANCE_1,
    DANCE_2
};

inline uint16_t girlPalette(char c) {
    switch (c) {
        case 'H': return 0x4124; // Hair
        case 'B': return 0x7A2B; // Hair highlight
        case 'R': return 0xF9B2; // Pink ribbon
        case 'S': return 0xFDD6; // Skin
        case 'E': return 0x10A2; // Eyes
        case 'P': return 0xFB54; // Blush
        case 'D': return 0x3DFD; // Dress sky blue
        case 'W': return 0xFFFF; // White trim
        case 'K': return 0x2104; // Shoes
        default:  return 0;
    }
}

inline void drawPixelGirl(int x, int y, int scale, GirlPose pose) {
    static const char* SPR_IDLE[16] = {
        "....HHHHHH......",
        "...HBBBBBBH.....",
        "..HBBBBBBBBH....",
        "..HBHHHHHHBH.R..",
        "..HHSSSSSSHHH...",
        "..HSSESSSESSH...",
        "..HSSPSSSSPSH...",
        "...SSSSSSSS.....",
        "....DDDDDD......",
        "...SDDDDDDS.....",
        "...SDWDDWDS.....",
        "....DDDDDD......",
        "...DDDDDDDD.....",
        "....SS..SS......",
        "....KK..KK......",
        "................"
    };

    static const char* SPR_PUSH[16] = {
        ".....HHHHHH.....",
        "....HBBBBBBH....",
        "...HBBBBBBBBH...",
        "...HBHHHHHHBHR..",
        "...HHSSSSSSHHH..",
        "...HSSESSSESSH..",
        "...HSSPSSSSPSH..",
        "....SSSSSSSS....",
        ".....DDDDDD.....",
        "....DDDDDDDSS...",
        "....DDWDDWDSS...",
        ".....DDDDDD.....",
        "....DDDDDDDD....",
        "...SS.....SS....",
        "...KK.....KK....",
        "................"
    };

    static const char* SPR_RUN1[16] = {
        ".....HHHHHH.....",
        "....HBBBBBBH....",
        "...HBBBBBBBBH...",
        "..RHBHHHHHHBH...",
        "...HHSSSSSSHH...",
        "...HSSESSSESSH..",
        "...HSSPSSSSPSH..",
        "....SSSSSSSS....",
        ".....DDDDDD.....",
        "...SSDDDDDDSS...",
        "....SDWDDWDS....",
        ".....DDDDDD.....",
        "....DDDDDDDD....",
        "..SS.......SS...",
        "..KK.......KK...",
        "................"
    };

    static const char* SPR_RUN2[16] = {
        ".....HHHHHH.....",
        "....HBBBBBBH....",
        "...HBBBBBBBBH...",
        "..RHBHHHHHHBH...",
        "...HHSSSSSSHH...",
        "...HSSESSSESSH..",
        "...HSSPSSSSPSH..",
        "....SSSSSSSS....",
        ".....DDDDDD.....",
        "....SDDDDDDS....",
        ".....DWDDWD.....",
        ".....DDDDDD.....",
        "....DDDDDDDD....",
        ".....SS..SS.....",
        ".....KK..KK.....",
        "................"
    };

    static const char* SPR_DANCE1[16] = {
        "....HHHHHH......",
        "...HBBBBBBH.....",
        "..HBBBBBBBBH....",
        "..HBHHHHHHBH.R..",
        "..HHSSSSSSHHH...",
        "..HSSESSSESSH...",
        "..HSSPSSSSPSH...",
        "..SS.SSSSSS.SS..",
        "...SSDDDDDDSS...",
        ".....DDDDDD.....",
        "....SDWDDWDS....",
        "....DDDDDDDD....",
        ".....SS..SS.....",
        "....KK....KK....",
        "................",
        "................"
    };

    static const char* SPR_DANCE2[16] = {
        "....HHHHHH......",
        "...HBBBBBBH.....",
        "..HBBBBBBBBH....",
        ".R.BHHHHHHBH....",
        "..HHHSSSSSSHH...",
        "..HSSESSSESSH...",
        "..HSSPSSSSPSH...",
        "....SSSSSSSS....",
        "....DDDDDD.SS...",
        "...SDDDDDDSS....",
        "...SDWDDWD......",
        "...DDDDDDDD.....",
        ".....SS..SS.....",
        ".....KK..KK.....",
        "................",
        "................"
    };

    const char** spr = SPR_IDLE;
    switch (pose) {
        case GirlPose::PUSH:    spr = SPR_PUSH; break;
        case GirlPose::RUN_1:   spr = SPR_RUN1; break;
        case GirlPose::RUN_2:   spr = SPR_RUN2; break;
        case GirlPose::DANCE_1: spr = SPR_DANCE1; break;
        case GirlPose::DANCE_2: spr = SPR_DANCE2; break;
        default:                spr = SPR_IDLE; break;
    }

    for (int row = 0; row < 16; ++row) {
        for (int col = 0; col < 16; ++col) {
            char ch = spr[row][col];
            if (ch == '.') continue;
            uint16_t color = girlPalette(ch);
            M5Cardputer.Display.fillRect(x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}
