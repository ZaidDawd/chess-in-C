#ifndef BOARD_H
#define BOARD_H

#define BOARD_SIZE 8
#define EMPTY_SQUARE '.'

/*
 * Extra information about the game that the 8x8 board array cannot show:
 * who may still castle, and whether an en passant capture is possible.
 */
typedef struct {
    int white_kingside;    /* 1 = White may still castle kingside (short) */
    int white_queenside;   /* 1 = White may still castle queenside (long) */
    int black_kingside;    /* 1 = Black may still castle kingside */
    int black_queenside;   /* 1 = Black may still castle queenside */
    int ep_row;            /* row of the en passant target square, or -1 if none */
    int ep_col;            /* column of the en passant target square, or -1 if none */
} GameState;

/* Fills the board with the standard chess starting position. */
void init_board(char board[BOARD_SIZE][BOARD_SIZE]);

/* Prints the board with rank numbers (1-8) and file letters (a-h). */
void print_board(char board[BOARD_SIZE][BOARD_SIZE]);

/* Sets up the starting game state: all castling rights, no en passant target. */
void init_game_state(GameState *state);

#endif /* BOARD_H */