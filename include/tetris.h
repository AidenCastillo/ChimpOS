#ifndef TETRIS_H
#define TETRIS_H

#include <stdint.h>

// 320x200 Resolution
#define BOARD_WIDTH 10
#define BOARD_HEIGHT 20

#define BLOCK_SIZE 10


static const uint8_t I_PIECE[4][4] = {
    {0, 0, 0, 0},
    {1, 1, 1, 1},
    {0, 0, 0, 0},
    {0, 0, 0, 0}
};

static const uint8_t O_PIECE[4][4] = {
    {0, 0, 0, 0},
    {0, 1, 1, 0},
    {0, 1, 1, 0},
    {0, 0, 0, 0}
};

static const uint8_t T_PIECE[4][4] = {
    {0, 0, 0, 0},
    {1, 1, 1, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0}
};

static const uint8_t S_PIECE[4][4] = {
    {0, 0, 0, 0},
    {0, 1, 1, 0},
    {1, 1, 0, 0},
    {0, 0, 0, 0}
};

static const uint8_t Z_PIECE[4][4] = {
    {0, 0, 0, 0},
    {1, 1, 0, 0},
    {0, 1, 1, 0},
    {0, 0, 0, 0}
};

static const uint8_t L_PIECE[4][4] = {
    {0, 0, 0, 0},
    {1, 1, 1, 0},
    {1, 0, 0, 0},
    {0, 0, 0, 0}
};

static const uint8_t J_PIECE[4][4] = {
    {0, 0, 0, 0},
    {1, 1, 1, 0},
    {0, 0, 1, 0},
    {0, 0, 0, 0}
};

typedef struct {
    int x;
    int y;
    uint8_t color;
    const uint8_t (*shape)[4];
    int rotation; // 0-3 for the 4 possible rotations
} piece_t;


void tetris_main(void);

#endif /* TETRIS_H */
