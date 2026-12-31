#include <stdbool.h>
#include <stdint.h>

#include "graphics.h"
#include "keyboard.h"
#include "terminal.h"
#include "tetris.h"
#include "common.h"
#include "memory.h"
#include "string.h"

#define BOARD_X 16
#define BOARD_Y 12
#define PANEL_X 116
#define GRAVITY_FRAMES 45

static uint8_t board[BOARD_HEIGHT][BOARD_WIDTH];
static piece_t current_piece;
static uint32_t score;
static int lines_cleared;
static int level;
static bool game_over;

static const uint8_t (*const piece_shapes[7])[4] = {
    I_PIECE, O_PIECE, T_PIECE, S_PIECE, Z_PIECE, L_PIECE, J_PIECE
};

static const uint8_t piece_colors[7] = {
    LIGHT_CYAN, LIGHT_BROWN, LIGHT_MAGENTA, LIGHT_GREEN,
    LIGHT_RED, BROWN, LIGHT_BLUE
};

static uint8_t get_piece_cell(const piece_t* piece, int x, int y)
{
    switch (piece->rotation & 3) {
        case 0: return piece->shape[y][x];
        case 1: return piece->shape[3 - x][y];
        case 2: return piece->shape[3 - y][3 - x];
        default: return piece->shape[x][3 - y];
    }
}

static bool collides(const piece_t* piece)
{
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            if (!get_piece_cell(piece, x, y)) {
                continue;
            }

            int board_x = piece->x + x;
            int board_y = piece->y + y;
            if (board_x < 0 || board_x >= BOARD_WIDTH ||
                board_y < 0 || board_y >= BOARD_HEIGHT ||
                board[board_y][board_x] != BLACK) {
                return true;
            }
        }
    }
    return false;
}

static bool spawn_piece(void)
{
    uint32_t index = (uint32_t)random() % 7;
    current_piece.x = BOARD_WIDTH / 2 - 2;
    current_piece.y = 0;
    current_piece.color = piece_colors[index];
    current_piece.shape = piece_shapes[index];
    current_piece.rotation = 0;
    return !collides(&current_piece);
}

static void draw_block(int x, int y, uint8_t color)
{
    uint32_t px = BOARD_X + (uint32_t)x * BLOCK_SIZE;
    uint32_t py = BOARD_Y + (uint32_t)y * BLOCK_SIZE;
    graphics_fill_rect(px, py, BLOCK_SIZE - 1, BLOCK_SIZE - 1, color);
}

static void draw_board(void)
{
    graphics_fill_rect(BOARD_X - 1, BOARD_Y - 1,
                       BOARD_WIDTH * BLOCK_SIZE + 2,
                       BOARD_HEIGHT * BLOCK_SIZE + 2, DARK_GREY);
    graphics_fill_rect(BOARD_X, BOARD_Y,
                       BOARD_WIDTH * BLOCK_SIZE,
                       BOARD_HEIGHT * BLOCK_SIZE, BLACK);

    for (int y = 0; y < BOARD_HEIGHT; y++) {
        for (int x = 0; x < BOARD_WIDTH; x++) {
            if (board[y][x] != BLACK) {
                draw_block(x, y, board[y][x]);
            }
        }
    }

    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            if (get_piece_cell(&current_piece, x, y)) {
                draw_block(current_piece.x + x, current_piece.y + y,
                           current_piece.color);
            }
        }
    }
}

static void draw_text(const char* text, uint32_t x, uint32_t y)
{
    while (*text) {
        graphics_draw_char_8x8(*text++, x, y, WHITE);
        x += 8;
    }
}

static void draw_stats(void)
{
    char number[16];
    draw_text("TETRIS", PANEL_X, 20);
    draw_text("SCORE", PANEL_X, 44);
    itoa((int)score, number, 10);
    draw_text(number, PANEL_X, 54);
    draw_text("LINES", PANEL_X, 70);
    itoa(lines_cleared, number, 10);
    draw_text(number, PANEL_X, 80);
    draw_text("LEVEL", PANEL_X, 96);
    itoa(level, number, 10);
    draw_text(number, PANEL_X, 106);
    draw_text("A/D MOVE", PANEL_X, 132);
    draw_text("S DROP", PANEL_X, 142);
    draw_text("J/L ROTATE", PANEL_X, 152);
    draw_text("SPACE HARD", PANEL_X, 162);
    draw_text("ESC EXIT", PANEL_X, 172);
}

static void draw_screen(void)
{
    graphics_clear_screen(BLACK);
    draw_board();
    draw_stats();
    if (game_over) {
        draw_text("GAME OVER", BOARD_X + 8, 92);
    }
    graphics_swap_buffers();
}

static void calculate_score(int cleared)
{
    static const uint16_t points[] = {0, 100, 300, 500, 800};
    score += (uint32_t)points[cleared] * (uint32_t)level;
    lines_cleared += cleared;
    level = lines_cleared / 10 + 1;
}

static void clear_completed_lines(void)
{
    int cleared = 0;
    for (int y = BOARD_HEIGHT - 1; y >= 0; y--) {
        bool full = true;
        for (int x = 0; x < BOARD_WIDTH; x++) {
            if (board[y][x] == BLACK) {
                full = false;
                break;
            }
        }

        if (full) {
            cleared++;
            for (int row = y; row > 0; row--) {
                for (int x = 0; x < BOARD_WIDTH; x++) {
                    board[row][x] = board[row - 1][x];
                }
            }
            for (int x = 0; x < BOARD_WIDTH; x++) {
                board[0][x] = BLACK;
            }
            y++;
        }
    }
    calculate_score(cleared);
}

static void lock_piece(void)
{
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            if (get_piece_cell(&current_piece, x, y)) {
                int board_x = current_piece.x + x;
                int board_y = current_piece.y + y;
                if (board_y < 0) {
                    game_over = true;
                } else {
                    board[board_y][board_x] = current_piece.color;
                }
            }
        }
    }

    clear_completed_lines();
    if (!spawn_piece()) {
        game_over = true;
    }
}

static bool move_piece(int dx, int dy)
{
    piece_t next = current_piece;
    next.x += dx;
    next.y += dy;
    if (collides(&next)) {
        return false;
    }
    current_piece = next;
    return true;
}

static void rotate_piece(int direction)
{
    piece_t rotated = current_piece;
    rotated.rotation = (rotated.rotation + direction + 4) % 4;
    if (!collides(&rotated)) {
        current_piece = rotated;
        return;
    }

    rotated.x--;
    if (!collides(&rotated)) {
        current_piece = rotated;
        return;
    }
    rotated.x += 2;
    if (!collides(&rotated)) {
        current_piece = rotated;
    }
}

static void handle_key(uint8_t scancode)
{
    if (scancode & 0x80) {
        return;
    }

    char key = get_key((char)scancode);
    if (key == 'a') {
        move_piece(-1, 0);
    } else if (key == 'd') {
        move_piece(1, 0);
    } else if (key == 's') {
        if (!move_piece(0, 1)) {
            lock_piece();
        }
    } else if (key == 'j') {
        rotate_piece(-1);
    } else if (key == 'l') {
        rotate_piece(1);
    } else if (key == ' ') {
        while (move_piece(0, 1)) {
        }
        lock_piece();
    }
}

void tetris_main(void)
{
    memset(board, BLACK, sizeof(board));
    score = 0;
    lines_cleared = 0;
    level = 1;
    game_over = false;
    spawn_piece();

    uint32_t frames = 0;
    while (true) {
        graphics_wait_for_vsync();

        uint8_t scancode;
        while (keyboard_try_get_scancode(&scancode)) {
            if (scancode == ESCAPE_KEY) {
                graphics_exit_to_text_mode();
                terminal_render();
                return;
            }
            if (!game_over) {
                handle_key(scancode);
            }
        }

        if (!game_over) {
            uint32_t gravity = GRAVITY_FRAMES > (uint32_t)(level - 1) * 3
                ? GRAVITY_FRAMES - (uint32_t)(level - 1) * 3 : 8;
            if (++frames >= gravity) {
                frames = 0;
                if (!move_piece(0, 1)) {
                    lock_piece();
                }
            }
        }
        draw_screen();
    }
}
