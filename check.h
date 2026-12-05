#ifndef CHECK_H
#define CHECK_H

#include "board.h"
#include "pieces.h"   /* for the Player type */

/*
 * Looks for the given player's king on the board.
 * Returns 1 and fills in *row and *col if the king is found.
 * Returns 0 if there is no such king (row and col are left untouched).
 */
int find_king(char board[BOARD_SIZE][BOARD_SIZE], Player player,
              int *row, int *col);

/*
 * Returns 1 if any piece belonging to 'attacker' attacks the square
 * (row, col), otherwise 0. The board is not changed.
 *
 * The square can be empty or hold a piece of the other side.
 */
int is_square_attacked(char board[BOARD_SIZE][BOARD_SIZE],
                       int row, int col, Player attacker);

/*
 * Returns 1 if the given player's king is currently under attack.
 * Returns 0 if it is safe (or if that player has no king on the board).
 */
int is_in_check(char board[BOARD_SIZE][BOARD_SIZE], Player player);

#endif /* CHECK_H */