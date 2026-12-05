#ifndef PIECES_H
#define PIECES_H

#include "board.h"

/* The two players. White always moves first. */
typedef enum {
    PLAYER_WHITE,
    PLAYER_BLACK
} Player;

/* Returns 1 if the character is a White piece (K Q R B N P), otherwise 0. */
int is_white_piece(char piece);

/* Returns 1 if the character is a Black piece (k q r b n p), otherwise 0. */
int is_black_piece(char piece);

/* Returns 1 if the piece belongs to the given player, otherwise 0. */
int piece_belongs_to(char piece, Player player);

/*
 * Checks whether moving the piece on (from_row, from_col) to (to_row, to_col)
 * follows the movement rules for that piece.
 *
 * Returns 1 if the move is allowed, 0 if it is not.
 * The board is NOT changed. The row and column numbers must be 0-7.
 */
int is_valid_piece_move(char board[BOARD_SIZE][BOARD_SIZE],
                        int from_row, int from_col,
                        int to_row, int to_col);

#endif /* PIECES_H */