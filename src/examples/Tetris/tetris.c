#include "tetris.h"
#include "graphics.h"
#include "keyboard.h"

static uint8_t board[BOARD_HEIGHT][BOARD_WIDTH] = {0};
static piece_t current_piece;
static uint64_t score = 0;
static bool game_over = false;
static int lines_cleared = 0;
static int level = 1;
static int drop_speed = 1000; // milliseconds, time isn't implemented yet but will be used to control how fast pieces fall as level increases

void calculate_score(int cleared) {
    switch (cleared) {
        case 1: score += 100 * level; break;
        case 2: score += 300 * level; break;
        case 3: score += 500 * level; break;
        case 4: score += 800 * level; break;
    }
}

void rotate_right(uint8_t shape[4][4])
{
    uint8_t temp[4][4];

    for(int y = 0; y < 4; y++)
    {
        for(int x = 0; x < 4; x++)
        {
            temp[x][3-y] =
                shape[y][x];
        }
    }

    for(int y = 0; y < 4; y++)
    {
        for(int x = 0; x < 4; x++)
        {
            shape[y][x] = temp[y][x];
        }
    }
}

void rotate_left(uint8_t shape[4][4])
{
    uint8_t temp[4][4];

    for(int y = 0; y < 4; y++)
    {
        for(int x = 0; x < 4; x++)
        {
            temp[3-x][y] =
                shape[y][x];
        }
    }

    for(int y = 0; y < 4; y++)
    {
        for(int x = 0; x < 4; x++)
        {
            shape[y][x] = temp[y][x];
        }
    }
}

uint8_t get_piece_cell(piece_t* piece, int x, int y)
{
    switch (piece->rotation) {
        case 0: return piece->shape[y][x];
        case 1: return piece->shape[3-x][y];
        case 2: return piece->shape[3-y][3-x];
        case 3: return piece->shape[x][3-y];
    }
}

void draw_block(int board_x,
                int board_y,
                uint8_t color)
{
    graphics_fill_rect(
        board_x * BLOCK_SIZE,
        board_y * BLOCK_SIZE,
        BLOCK_SIZE,
        BLOCK_SIZE,
        color);

    graphics_draw_line(
        board_x * BLOCK_SIZE,
        board_y * BLOCK_SIZE,
        board_x * BLOCK_SIZE + BLOCK_SIZE,
        board_y * BLOCK_SIZE,
        WHITE);

    graphics_draw_line(
        board_x * BLOCK_SIZE,
        board_y * BLOCK_SIZE,
        board_x * BLOCK_SIZE,
        board_y * BLOCK_SIZE + BLOCK_SIZE,
        WHITE);
}

void draw_board(void)
{
    for(int y = 0; y < BOARD_HEIGHT; y++)
    {
        for(int x = 0; x < BOARD_WIDTH; x++)
        {
            if (x >= current_piece.x && x < current_piece.x + 4 &&
                y >= current_piece.y && y < current_piece.y + 4)
            {
                int piece_x = x - current_piece.x;
                int piece_y = y - current_piece.y;

                if (get_piece_cell(&current_piece, piece_x, piece_y)) {
                    draw_block(x, y, current_piece.color);
                    continue;
                }
            }
            if(board[y][x])
            {
                draw_block(
                    x,
                    y,
                    board[y][x]);
            }
        }
    }
}

void draw_stats(void)
{
    char score_buf[32];
    itoa(score, score_buf, 10);
    char lines_buf[32];
    itoa(lines_cleared, lines_buf, 10);
    char level_buf[32];
    itoa(level, level_buf, 10);
    char buffer[128];
    buffer[0] = '\0';
    strcat(buffer, "Score: ");
    strcat(buffer, score_buf);
    strcat(buffer, "  Lines: ");
    strcat(buffer, lines_buf);
    strcat(buffer, "  Level: ");
    strcat(buffer, level_buf);
    for (size_t i = 0; buffer[i] != '\0'; i++) {
        graphics_draw_char_8x8(buffer[i], i * 8, BOARD_HEIGHT * BLOCK_SIZE + 5, WHITE);
    }
}

void handleInput(char input)
{
    if (input == 'a' && current_piece.x > 0) {
            current_piece.x--;
    } else if (input == 'd' && current_piece.x < BOARD_WIDTH - 4) {
        current_piece.x++;
    } else if (input == 's' && current_piece.y < BOARD_HEIGHT - 4) {
        current_piece.y++;
    } else if (input == 'j') {
        // Rotate left
        current_piece.rotation = (current_piece.rotation + 3) % 4; // Rotate left
    } else if (input == 'l') {
        // Rotate right
        current_piece.rotation = (current_piece.rotation + 1) % 4; // Rotate right
    }
}

void draw_screen(void)
{
    graphics_clear_screen(BLACK);
    draw_board();
    draw_stats();
    graphics_swap_buffers();
}

void tetris_main(void)
{
    graphics_clear_screen(BLACK);
    // Example: Fill the board with a checkerboard pattern
    for(int y = 0; y < BOARD_HEIGHT; y++)
    {
        for(int x = 0; x < BOARD_WIDTH; x++)
        {
            if((x + y) % 2 == 0)
            {
                board[y][x] = LIGHT_BLUE;
            }
            else
            {
                board[y][x] = LIGHT_GREEN;
            }
        }
    }

    current_piece.x = 3;
    current_piece.y = 0;
    current_piece.color = RED;
    current_piece.shape = T_PIECE;
    current_piece.rotation = 0;

    bool firstRun = true;
    char input;

    draw_screen();
    // Loop until escape key is pressed

    while (input = get_scancode(), input != ESCAPE_KEY) {
        firstRun = false;
        input = get_key(input);
        
        // input handling wasd movement, jl for rotation
        handleInput(input);

        
        draw_screen();
        // Add a small delay to prevent too fast movement
        // for (volatile int i = 0; i < 100000; i++);
    }
}
