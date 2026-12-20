#pragma once
#include <Arduino.h>
#include <M5Cardputer.h>

enum class CatPose {
    SIT = 0,
    SIT_BLINK,
    GROOM_1,
    GROOM_2,
    CHASE_1,
    CHASE_2,
    PUSH
};

enum class DogPose {
    SIT = 0,
    RUN_1,
    RUN_2
};

inline uint16_t petPalette(char c) {
    switch (c) {
        case 'K': return 0x1082; // Dark outline
        case 'O': return 0xFC62; // Bright orange cat fur
        case 'P': return 0xFB32; // Pink inner ear / nose
        case 'R': return 0xE9E6; // Red-pink nose / collar
        case 'W': return 0xFFFF; // Pure white fur
        case 'G': return 0xCE79; // Soft gray collar / shading
        case 'E': return 0x18C3; // Dark eye
        case 'B': return 0xA324; // Brown dog fur
        case 'T': return 0xE5D0; // Tan dog fur
        default:  return 0;
    }
}

// 20x19 Orange-and-White Pixel Cat (faithful to user's grid drawing)
inline void drawPixelCat(int x, int y, int scale, CatPose pose, bool facingRight = true) {
    static const char* CAT_SIT[19] = {
        ".KK..........KK.....",
        "KOOK........KOOK....",
        "KOPOKK....KKOPOK....",
        "KOPOOKKKKKKOOOPK....",
        "KOOOOOWWWOOOOOOK....",
        "KOOOOOWWWOOOOOOK....",
        "KOOOOWWWWWOOOOOK....",
        "KOOKEWWWWWEEKOOOK...",
        "KOOKEWWWWWEEKOOK....",
        ".KKWWWWRRWWWWKK.....",
        "..KGGGGGGGGGGK......",
        "..KWWWWWWWWWWKK.....",
        "..KWWWWWWWWWWWOOK...",
        "..KWWWWWWWWWWOOOK...",
        "...KWWWWWWWWWOOOK...",
        "...KWWWWWWWWWOOOK...",
        "...KWWWWWWWWWWOK....",
        "...KKKKWWWWKKKK.....",
        "...................."
    };

    static const char* CAT_GROOM1[19] = {
        ".KK..........KK.....",
        "KOOK........KOOK....",
        "KOPOKK....KKOPOK....",
        "KOPOOKKKKKKOOOPK....",
        "KOOOOOWWWOOOOOOK....",
        "KOOOOOWWWOOOOOOK....",
        "KOOOKKWWWKKOOOOK....",
        "KOOK.OWWWWO.KOOK....",
        "KOOOOOWWWOOOOOOK....",
        ".KKWWWWRRWWWWKK.....",
        "..KGGGGGGGGGGK......",
        "..KWWKKKKWWWWKK.....",
        "..KWKWWWWKWWWWOOK...",
        "..KWKWWWWKWWWOOOK...",
        "...KKWWWWWWWWOOOK...",
        "...KWWWWWWWWWOOOK...",
        "...KWWWWWWWWWWOK....",
        "...KKKKWWWWKKKK.....",
        "...................."
    };

    static const char* CAT_GROOM2[19] = {
        ".KK..........KK.....",
        "KOOK........KOOK....",
        "KOPOKK....KKOPOK....",
        "KOPOOKKKKKKOOOPK....",
        "KOOOOOWWWOOOOOOK....",
        "KOOOOOWWWOOOOOOK....",
        "KOOOKKWWWKKOOOOK....",
        "KOOK.OWWWWO.KOOK....",
        ".KWWKKWWWOOOOOOK....",
        "KWWWWKWRRWWWWKK.....",
        "KWWWWKGGGGGGGK......",
        ".KKKKWWWWWWWWKK.....",
        "..KWWWWWWWWWWWOOK...",
        "..KWWWWWWWWWWOOOK...",
        "...KWWWWWWWWWOOOK...",
        "...KWWWWWWWWWOOOK...",
        "...KWWWWWWWWWWOK....",
        "...KKKKWWWWKKKK.....",
        "...................."
    };

    static const char* CAT_CHASE1[19] = {
        "....................",
        "..KK......KK........",
        ".KOOK....KOOK.......",
        ".KOPOKKKKOPOK.......",
        ".KOOOWWWOOOOK.......",
        ".KOKEWWWEKOOK.......",
        ".KOWWWRRWWWOK.......",
        "..KGGGGGGGGK........",
        "..KWWWWWWWWKKKK.....",
        ".KWWWWWWWWOOOOOK....",
        "KKWWWWWWWWWWOOOK....",
        ".KWWWWWWWWWWOOOK....",
        "..KWWKKKKWWK........",
        ".KWWK....KWWK.......",
        ".KKK......KKK.......",
        "....................",
        "....................",
        "....................",
        "...................."
    };

    static const char* CAT_CHASE2[19] = {
        "....................",
        "....................",
        "..KK......KK........",
        ".KOOK....KOOK.......",
        ".KOPOKKKKOPOK.......",
        ".KOOOWWWOOOOK.......",
        ".KOKEWWWEKOOK.......",
        ".KOWWWRRWWWOK.......",
        "..KGGGGGGGGK........",
        "..KWWWWWWWWKKKK.....",
        ".KWWWWWWWWOOOOOK....",
        "..KWWWWWWWWWOOOK....",
        "...KWWKKKKWWK.......",
        "...KWWK..KWWK.......",
        "...KKK....KKK.......",
        "....................",
        "....................",
        "....................",
        "...................."
    };

    const char** spr = CAT_SIT;
    if (pose == CatPose::GROOM_1) spr = CAT_GROOM1;
    else if (pose == CatPose::GROOM_2) spr = CAT_GROOM2;
    else if (pose == CatPose::CHASE_1 || pose == CatPose::PUSH) spr = CAT_CHASE1;
    else if (pose == CatPose::CHASE_2) spr = CAT_CHASE2;

    for (int row = 0; row < 19; ++row) {
        for (int col = 0; col < 20; ++col) {
            int srcCol = facingRight ? col : (19 - col);
            char ch = spr[row][srcCol];
            if (ch == '.') continue;
            if (pose == CatPose::SIT_BLINK && (row == 7 || row == 8) && (ch == 'E' || ch == 'K') && srcCol >= 3 && srcCol <= 12) {
                if (row == 7) ch = 'W';
            }
            uint16_t color = petPalette(ch);
            M5Cardputer.Display.fillRect(x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}

// 16x13 Cute Pixel Dog (brown & tan puppy with red collar)
inline void drawPixelDog(int x, int y, int scale, DogPose pose, bool facingRight = true) {
    static const char* DOG_SIT[13] = {
        ".......KKKK.....",
        "......KBBBBK....",
        ".....KBBTTTTK...",
        "....KBBTKEKTWK..",
        "....KBKTTTTTWKK.",
        "....KK.KRRRRK...",
        "..KK...KTTTTK...",
        ".KBBKKKTTTTTTK..",
        "..KTTTTTTTTTTK..",
        "..KTTTTTTTTTTK..",
        "...KTTKKKKTTK...",
        "...KKK....KKK...",
        "................"
    };

    static const char* DOG_RUN1[13] = {
        ".......KKKK.....",
        "......KBBBBK....",
        ".....KBBTTTTK...",
        "....KBBTKEKTWK..",
        "....KBKTTTTTWKK.",
        "....KK.KRRRRK...",
        ".KK....KTTTTK...",
        "KBBKKKKTTTTTTK..",
        ".KTTTTTTTTTTK...",
        "..KTTKKKKTTK....",
        ".KTTK....KTTK...",
        ".KKK......KKK...",
        "................"
    };

    static const char* DOG_RUN2[13] = {
        "................",
        ".......KKKK.....",
        "......KBBBBK....",
        ".....KBBTTTTK...",
        "....KBBTKEKTWK..",
        "....KBKTTTTTWKK.",
        "....KK.KRRRRK...",
        ".KK....KTTTTK...",
        "KBBKKKKTTTTTTK..",
        ".KTTTTTTTTTTK...",
        "..KTTKKKKTTK....",
        "...KTTKKTTK.....",
        "...KKK..KKK....."
    };

    const char** spr = DOG_SIT;
    if (pose == DogPose::RUN_1) spr = DOG_RUN1;
    else if (pose == DogPose::RUN_2) spr = DOG_RUN2;

    for (int row = 0; row < 13; ++row) {
        for (int col = 0; col < 16; ++col) {
            int srcCol = facingRight ? col : (15 - col);
            char ch = spr[row][srcCol];
            if (ch == '.') continue;
            uint16_t color = petPalette(ch);
            M5Cardputer.Display.fillRect(x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}

// Cute 5x5 pixel heart for purring feedback
inline void drawPixelHeart(int x, int y, int s, uint16_t color = 0xFB32) {
    static const char* HEART[5] = {
        ".X.X.",
        "XXXXX",
        "XXXXX",
        ".XXX.",
        "..X.."
    };
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 5; ++c) {
            if (HEART[r][c] == 'X') {
                M5Cardputer.Display.fillRect(x + c * s, y + r * s, s, s, color);
            }
        }
    }
}
