#pragma once
#include <Arduino.h>

class BlockRushGame {
public:
    void begin();
    void draw();
    // Returns true while staying in game; false if user pressed Back to Launcher
    bool handleKey(char ch, bool isEnter, bool isEsc, bool isTab, bool isDel);

private:
    static constexpr int GRID = 8;

    uint16_t _board[GRID][GRID];
    int _pieceIds[3];
    bool _pieceUsed[3];
    int _selectedSlot = 0;

    int _curR = 3;
    int _curC = 3;

    int _score = 0;
    int _combo = 0;
    int _prevHighScore = 0;
    bool _newRecord = false;
    bool _gameOver = false;

    void resetGame();
    void spawnSolvablePieces();
    bool canPlace(const uint16_t grid[GRID][GRID], int shapeId, int r, int c) const;
    int clearLines(uint16_t grid[GRID][GRID]) const;
    bool anyRemainingFits() const;
    void placeSelected();
    void loadHighScore();
    void saveHighScore(int val);
    void clampCursor();
};

extern BlockRushGame blockRush;
