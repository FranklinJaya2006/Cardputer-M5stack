#include "block_rush.h"
#include <M5Cardputer.h>
#include <Preferences.h>

BlockRushGame blockRush;

struct BlockShape {
    uint8_t h;
    uint8_t w;
    uint16_t color;
    uint8_t cells[4][4]; // max 4x4
};

// 14 balanced Block Rush shapes
static constexpr int SHAPE_COUNT = 14;
static const BlockShape SHAPES[SHAPE_COUNT] = {
    // 0: 1x1 dot
    {1, 1, 0x3DFD, {{1,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}}},
    // 1: 1x2 horiz
    {1, 2, 0x2668, {{1,1,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}}},
    // 2: 2x1 vert
    {2, 1, 0x2668, {{1,0,0,0},{1,0,0,0},{0,0,0,0},{0,0,0,0}}},
    // 3: 1x3 horiz
    {1, 3, 0xFC62, {{1,1,1,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}}},
    // 4: 3x1 vert
    {3, 1, 0xFC62, {{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0,0}}},
    // 5: 1x4 horiz
    {1, 4, 0xB39F, {{1,1,1,1},{0,0,0,0},{0,0,0,0},{0,0,0,0}}},
    // 6: 4x1 vert
    {4, 1, 0xB39F, {{1,0,0,0},{1,0,0,0},{1,0,0,0},{1,0,0,0}}},
    // 7: 2x2 square
    {2, 2, 0xFEA0, {{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}},
    // 8: L-3 (top-left)
    {2, 2, 0xF9B2, {{1,1,0,0},{1,0,0,0},{0,0,0,0},{0,0,0,0}}},
    // 9: L-3 (bottom-right)
    {2, 2, 0xF9B2, {{0,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}},
    // 10: L-4
    {3, 2, 0x3DFD, {{1,0,0,0},{1,0,0,0},{1,1,0,0},{0,0,0,0}}},
    // 11: J-4
    {3, 2, 0x3DFD, {{0,1,0,0},{0,1,0,0},{1,1,0,0},{0,0,0,0}}},
    // 12: T-4
    {2, 3, 0xE208, {{1,1,1,0},{0,1,0,0},{0,0,0,0},{0,0,0,0}}},
    // 13: 3x3 big square
    {3, 3, 0xFEA0, {{1,1,1,0},{1,1,1,0},{1,1,1,0},{0,0,0,0}}}
};

static constexpr uint16_t BR_BG     = 0x0882;
static constexpr uint16_t BR_CARD   = 0x10E4;
static constexpr uint16_t BR_EMPTY  = 0x18E6;
static constexpr uint16_t BR_MUTED  = 0x8430;
static constexpr uint16_t BR_WHITE  = 0xFFFF;
static constexpr uint16_t BR_ACCENT = 0x3DFD;
static constexpr uint16_t BR_GREEN  = 0x2668;
static constexpr uint16_t BR_RED    = 0xE208;
static constexpr uint16_t BR_GOLD   = 0xFEA0;

void BlockRushGame::loadHighScore() {
    Preferences prefs;
    prefs.begin("blockrush", true);
    _prevHighScore = prefs.getInt("hi", 0);
    prefs.end();
}

void BlockRushGame::saveHighScore(int val) {
    Preferences prefs;
    prefs.begin("blockrush", false);
    prefs.putInt("hi", val);
    prefs.end();
}

void BlockRushGame::begin() {
    loadHighScore();
    resetGame();
}

void BlockRushGame::resetGame() {
    memset(_board, 0, sizeof(_board));
    _score = 0;
    _combo = 0;
    _newRecord = false;
    _gameOver = false;
    _curR = 3;
    _curC = 3;
    loadHighScore();
    spawnSolvablePieces();
    clampCursor();
}

bool BlockRushGame::canPlace(const uint16_t grid[GRID][GRID], int shapeId, int r, int c) const {
    const auto& sh = SHAPES[shapeId];
    if (r < 0 || c < 0 || r + sh.h > GRID || c + sh.w > GRID) return false;
    for (int dr = 0; dr < sh.h; ++dr) {
        for (int dc = 0; dc < sh.w; ++dc) {
            if (sh.cells[dr][dc] && grid[r + dr][c + dc] != 0) {
                return false;
            }
        }
    }
    return true;
}

int BlockRushGame::clearLines(uint16_t grid[GRID][GRID]) const {
    bool fullRow[GRID] = {};
    bool fullCol[GRID] = {};
    int lines = 0;

    for (int r = 0; r < GRID; ++r) {
        bool ok = true;
        for (int c = 0; c < GRID; ++c) {
            if (grid[r][c] == 0) { ok = false; break; }
        }
        if (ok) { fullRow[r] = true; lines++; }
    }

    for (int c = 0; c < GRID; ++c) {
        bool ok = true;
        for (int r = 0; r < GRID; ++r) {
            if (grid[r][c] == 0) { ok = false; break; }
        }
        if (ok) { fullCol[c] = true; lines++; }
    }

    for (int r = 0; r < GRID; ++r) {
        for (int c = 0; c < GRID; ++c) {
            if (fullRow[r] || fullCol[c]) {
                grid[r][c] = 0;
            }
        }
    }
    return lines;
}

// Constructive Solvable 3-Piece Generator:
// Simulates placing piece 0 -> clearing -> piece 1 -> clearing -> piece 2
// so at least one valid solution sequence is ALWAYS guaranteed on the current board.
void BlockRushGame::spawnSolvablePieces() {
    uint16_t sim[GRID][GRID];
    memcpy(sim, _board, sizeof(sim));

    int order[SHAPE_COUNT];
    for (int slot = 0; slot < 3; ++slot) {
        _pieceUsed[slot] = false;
        _pieceIds[slot] = 0; // fallback 1x1

        for (int i = 0; i < SHAPE_COUNT; ++i) order[i] = i;
        // Fisher-Yates shuffle
        for (int i = SHAPE_COUNT - 1; i > 0; --i) {
            int j = random(i + 1);
            int tmp = order[i];
            order[i] = order[j];
            order[j] = tmp;
        }

        // Put 1x1 (index 0) near the end so larger fun shapes are tried first
        for (int i = 0; i < SHAPE_COUNT - 1; ++i) {
            if (order[i] == 0) {
                order[i] = order[SHAPE_COUNT - 1];
                order[SHAPE_COUNT - 1] = 0;
                break;
            }
        }

        bool found = false;
        for (int k = 0; k < SHAPE_COUNT && !found; ++k) {
            int sid = order[k];
            const auto& sh = SHAPES[sid];
            // Collect all valid placements for sid on sim
            int validR[64], validC[64];
            int vCount = 0;
            for (int r = 0; r <= GRID - sh.h; ++r) {
                for (int c = 0; c <= GRID - sh.w; ++c) {
                    if (canPlace(sim, sid, r, c)) {
                        validR[vCount] = r;
                        validC[vCount] = c;
                        vCount++;
                    }
                }
            }
            if (vCount > 0) {
                int pick = random(vCount);
                int pr = validR[pick];
                int pc = validC[pick];
                for (int dr = 0; dr < sh.h; ++dr) {
                    for (int dc = 0; dc < sh.w; ++dc) {
                        if (sh.cells[dr][dc]) {
                            sim[pr + dr][pc + dc] = sh.color;
                        }
                    }
                }
                clearLines(sim);
                _pieceIds[slot] = sid;
                found = true;
            }
        }
    }

    _selectedSlot = 0;
    if (!anyRemainingFits()) {
        _gameOver = true;
    }
}

bool BlockRushGame::anyRemainingFits() const {
    for (int s = 0; s < 3; ++s) {
        if (_pieceUsed[s]) continue;
        int sid = _pieceIds[s];
        const auto& sh = SHAPES[sid];
        for (int r = 0; r <= GRID - sh.h; ++r) {
            for (int c = 0; c <= GRID - sh.w; ++c) {
                if (canPlace(_board, sid, r, c)) return true;
            }
        }
    }
    return false;
}

void BlockRushGame::clampCursor() {
    if (_selectedSlot < 0 || _selectedSlot >= 3 || _pieceUsed[_selectedSlot]) {
        for (int i = 0; i < 3; ++i) {
            if (!_pieceUsed[i]) { _selectedSlot = i; break; }
        }
    }
    const auto& sh = SHAPES[_pieceIds[_selectedSlot]];
    if (_curR > GRID - sh.h) _curR = GRID - sh.h;
    if (_curC > GRID - sh.w) _curC = GRID - sh.w;
    if (_curR < 0) _curR = 0;
    if (_curC < 0) _curC = 0;
}

void BlockRushGame::placeSelected() {
    if (_gameOver || _pieceUsed[_selectedSlot]) return;
    int sid = _pieceIds[_selectedSlot];
    if (!canPlace(_board, sid, _curR, _curC)) {
        M5Cardputer.Speaker.tone(320, 45, 1);
        return;
    }

    const auto& sh = SHAPES[sid];
    int cellCount = 0;
    for (int dr = 0; dr < sh.h; ++dr) {
        for (int dc = 0; dc < sh.w; ++dc) {
            if (sh.cells[dr][dc]) {
                _board[_curR + dr][_curC + dc] = sh.color;
                cellCount++;
            }
        }
    }

    _pieceUsed[_selectedSlot] = true;
    int lines = clearLines(_board);

    if (lines > 0) {
        _combo++;
        // Higher combo = much higher points!
        int gain = (lines * 25 + cellCount * 5) * _combo;
        _score += gain;
        M5Cardputer.Speaker.tone(900 + min(_combo * 160, 1200), 55, 1);
    } else {
        // No combo = reduced points & combo resets
        _combo = 0;
        _score += 1;
        M5Cardputer.Speaker.tone(700, 20, 1);
    }

    // Check if High Score was broken!
    if (_score > _prevHighScore) {
        _newRecord = true;
        saveHighScore(_score);
    }

    // Check if all 3 pieces used
    if (_pieceUsed[0] && _pieceUsed[1] && _pieceUsed[2]) {
        spawnSolvablePieces();
    } else {
        for (int i = 0; i < 3; ++i) {
            if (!_pieceUsed[i]) { _selectedSlot = i; break; }
        }
        if (!anyRemainingFits()) {
            _gameOver = true;
            M5Cardputer.Speaker.tone(420, 120, 1);
        }
    }
    clampCursor();
}

bool BlockRushGame::handleKey(char ch, bool isEnter, bool isEsc, bool isTab, bool isDel) {
    if (isEsc || isDel || ch == 'q' || ch == 'Q') {
        M5Cardputer.Speaker.tone(850, 30, 1);
        return false; // Exit back to Launcher
    }

    if (_gameOver) {
        if (isEnter || ch == ' ') {
            M5Cardputer.Speaker.tone(1400, 35, 1);
            resetGame();
            draw();
        }
        return true;
    }

    if (isTab || ch == ' ') {
        for (int step = 1; step <= 3; ++step) {
            int nxt = (_selectedSlot + step) % 3;
            if (!_pieceUsed[nxt]) {
                _selectedSlot = nxt;
                clampCursor();
                M5Cardputer.Speaker.tone(1300, 16, 1);
                draw();
                break;
            }
        }
        return true;
    }

    if (ch >= '1' && ch <= '3') {
        int s = ch - '1';
        if (!_pieceUsed[s]) {
            _selectedSlot = s;
            clampCursor();
            M5Cardputer.Speaker.tone(1300, 16, 1);
            draw();
        }
        return true;
    }

    const auto& sh = SHAPES[_pieceIds[_selectedSlot]];
    bool moved = false;
    if ((ch == ';' || ch == 'w' || ch == 'W') && _curR > 0) {
        _curR--; moved = true;
    } else if ((ch == '.' || ch == 's' || ch == 'S') && _curR < GRID - sh.h) {
        _curR++; moved = true;
    } else if ((ch == ',' || ch == 'a' || ch == 'A') && _curC > 0) {
        _curC--; moved = true;
    } else if ((ch == '/' || ch == 'd' || ch == 'D') && _curC < GRID - sh.w) {
        _curC++; moved = true;
    }

    if (moved) {
        M5Cardputer.Speaker.tone(1100, 12, 1);
        draw();
        return true;
    }

    if (isEnter) {
        placeSelected();
        draw();
    }
    return true;
}

void BlockRushGame::draw() {
    auto& d = M5Cardputer.Display;
    d.startWrite();
    d.fillRect(0, 16, 240, 119, BR_BG);

    // 8x8 Board on the left (x=8, y=22, cell=13px -> 104x104)
    const int bx = 8;
    const int by = 22;
    const int cs = 13;

    bool valid = (!_gameOver && !_pieceUsed[_selectedSlot])
                 ? canPlace(_board, _pieceIds[_selectedSlot], _curR, _curC)
                 : false;
    const auto& curSh = SHAPES[_pieceIds[_selectedSlot]];

    for (int r = 0; r < GRID; ++r) {
        for (int c = 0; c < GRID; ++c) {
            int px = bx + c * cs;
            int py = by + r * cs;
            uint16_t col = _board[r][c] ? _board[r][c] : BR_EMPTY;

            // Ghost preview check
            bool inGhost = false;
            if (!_gameOver && !_pieceUsed[_selectedSlot]) {
                int gr = r - _curR;
                int gc = c - _curC;
                if (gr >= 0 && gr < curSh.h && gc >= 0 && gc < curSh.w && curSh.cells[gr][gc]) {
                    inGhost = true;
                }
            }

            d.fillRect(px + 1, py + 1, cs - 2, cs - 2, col);
            if (inGhost) {
                uint16_t gCol = valid ? curSh.color : BR_RED;
                d.drawRect(px + 1, py + 1, cs - 2, cs - 2, BR_WHITE);
                if (valid) {
                    d.fillRect(px + 3, py + 3, cs - 6, cs - 6, gCol);
                } else {
                    d.drawLine(px + 2, py + 2, px + cs - 3, py + cs - 3, BR_RED);
                }
            }
        }
    }

    // Right panel (x=118..234)
    d.setTextDatum(TL_DATUM);
    d.setTextSize(1);
    d.setTextColor(BR_ACCENT, BR_BG);
    d.drawString("BLOCK RUSH", 120, 20);

    d.setTextColor(BR_WHITE, BR_BG);
    d.drawString("Score: " + String(_score), 120, 32);

    if (_combo > 0) {
        d.setTextColor(BR_GOLD, BR_BG);
        d.drawString("Combo: x" + String(_combo) + "!", 120, 43);
    } else {
        d.setTextColor(BR_MUTED, BR_BG);
        d.drawString("Combo: -", 120, 43);
    }

    // High score ONLY appears when player breaks the previous high score!
    if (_newRecord) {
        d.setTextColor(BR_GREEN, BR_BG);
        d.drawString("HI: " + String(_score) + " NEW!", 120, 54);
    }

    // 3 Piece slots (x=120..234, y=67..105)
    for (int s = 0; s < 3; ++s) {
        int sx = 120 + s * 38;
        int sy = 68;
        bool sel = (s == _selectedSlot && !_pieceUsed[s]);
        d.fillRoundRect(sx, sy, 34, 34, 4, BR_CARD);
        if (sel) {
            d.drawRoundRect(sx, sy, 34, 34, 4, BR_ACCENT);
        }
        if (_pieceUsed[s]) continue;

        const auto& sh = SHAPES[_pieceIds[s]];
        int cell = 6;
        int ox = sx + (34 - sh.w * cell) / 2;
        int oy = sy + (34 - sh.h * cell) / 2;
        for (int dr = 0; dr < sh.h; ++dr) {
            for (int dc = 0; dc < sh.w; ++dc) {
                if (sh.cells[dr][dc]) {
                    d.fillRect(ox + dc * cell, oy + dr * cell, cell - 1, cell - 1, sh.color);
                }
            }
        }
    }

    d.setTextDatum(MC_DATUM);
    d.setTextColor(BR_MUTED, BR_BG);
    d.drawString("[1-3/Tab]Blok [Ent]Taruh", 177, 114);
    d.drawString("[WASD]Geser [Esc]Keluar", 177, 125);

    if (_gameOver) {
        d.fillRoundRect(30, 34, 180, 68, 8, BR_CARD);
        d.drawRoundRect(30, 34, 180, 68, 8, BR_RED);
        d.setTextDatum(MC_DATUM);
        d.setTextSize(2);
        d.setTextColor(BR_RED, BR_CARD);
        d.drawString("GAME OVER", 120, 50);
        d.setTextSize(1);
        d.setTextColor(BR_WHITE, BR_CARD);
        d.drawString("Score: " + String(_score), 120, 68);
        if (_newRecord) {
            d.setTextColor(BR_GOLD, BR_CARD);
            d.drawString("NEW HIGH SCORE!", 120, 79);
        }
        d.setTextColor(BR_ACCENT, BR_CARD);
        d.drawString("[Enter] Ulang  [Esc] Menu", 120, 92);
    }

    d.endWrite();
}
