#ifndef MOVES_H
#define MOVES_H

#include "board.h"

/* The possible outcomes of trying to move a piece. */
typedef enum {
    MOVE_OK,            /* the move was made */
    MOVE_NO_PIECE,      /* the starting square is empty */
    MOVE_SAME_SQUARE,   /* the start and destination are the same square */
    MOVE_ILLEGAL        /* the move breaks the piece's movement rules */
} MoveResult;

/*
 * Converts text like "e2" into board indices.
 * Returns 1 and fills in *row and *col if the text is a valid square.
 * Returns 0 if it is not (the row and col are left untouched).
 */
int parse_square(const char *text, int *row, int *col);

/* Returns 1 if there is a piece on the square, 0 if it is empty. */
int has_piece(char board[BOARD_SIZE][BOARD_SIZE], int row, int col);

/*
 * Moves the piece from (from_row, from_col) to (to_row, to_col),
 * but only if the move follows the piece's movement rules.
 * Any opponent piece on the destination is captured (replaced).
 * Returns MOVE_OK if the board was changed, otherwise an error code
 * and the board is left untouched.
 */
MoveResult move_piece(char board[BOARD_SIZE][BOARD_SIZE],
                      int from_row, int from_col,
                      int to_row, int to_col);

#endif /* MOVES_H */
