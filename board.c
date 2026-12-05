#include <stdio.h>
#include "board.h"

void init_board(char board[BOARD_SIZE][BOARD_SIZE])
{
    /* Row 0 is rank 8 (Black's back rank), row 7 is rank 1 (White's back rank). */
    const char black_back_rank[BOARD_SIZE] = {'r', 'n', 'b', 'q', 'k', 'b', 'n', 'r'};
    const char white_back_rank[BOARD_SIZE] = {'R', 'N', 'B', 'Q', 'K', 'B', 'N', 'R'};

    /* Start by making every square empty. */
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            board[row][col] = EMPTY_SQUARE;
        }
    }

    /* Place the pieces column by column. */
    for (int col = 0; col < BOARD_SIZE; col++) {
        board[0][col] = black_back_rank[col];  /* rank 8 */
        board[1][col] = 'p';                   /* rank 7 */
        board[6][col] = 'P';                   /* rank 2 */
        board[7][col] = white_back_rank[col];  /* rank 1 */
    }
}

void print_board(char board[BOARD_SIZE][BOARD_SIZE])
{
    printf("\n");

    for (int row = 0; row < BOARD_SIZE; row++) {
        /* Row 0 is rank 8, so the rank number counts down as the row goes up. */
        printf("%d  ", BOARD_SIZE - row);

        for (int col = 0; col < BOARD_SIZE; col++) {
            printf("%c ", board[row][col]);
        }

        printf("\n");
    }

    printf("\n   a b c d e f g h\n\n");
}

void init_game_state(GameState *state)
{
    /* At the start, everyone may castle on both sides. */
    state->white_kingside = 1;
    state->white_queenside = 1;
    state->black_kingside = 1;
    state->black_queenside = 1;

    /* -1 means "no en passant capture is possible right now". */
    state->ep_row = -1;
    state->ep_col = -1;
}