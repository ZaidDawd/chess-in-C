#include <string.h>
#include "moves.h"
#include "pieces.h"

int parse_square(const char *text, int *row, int *col)
{
    /* A valid square is exactly two characters: a file letter and a rank digit. */
    if (text == NULL || strlen(text) != 2) {
        return 0;
    }

    char file = text[0];
    char rank = text[1];

    if (file < 'a' || file > 'h') {
        return 0;
    }
    if (rank < '1' || rank > '8') {
        return 0;
    }

    /* 'a' -> column 0, 'b' -> column 1, ... 'h' -> column 7 */
    *col = file - 'a';

    /* Rank 8 is row 0 and rank 1 is row 7, so the rank is "flipped". */
    *row = BOARD_SIZE - (rank - '0');

    return 1;
}

int has_piece(char board[BOARD_SIZE][BOARD_SIZE], int row, int col)
{
    return board[row][col] != EMPTY_SQUARE;
}

MoveResult move_piece(char board[BOARD_SIZE][BOARD_SIZE],
                      int from_row, int from_col,
                      int to_row, int to_col)
{
    if (!has_piece(board, from_row, from_col)) {
        return MOVE_NO_PIECE;
    }

    if (from_row == to_row && from_col == to_col) {
        return MOVE_SAME_SQUARE;
    }

    /* Ask pieces.c whether this move follows the piece's rules. */
    if (!is_valid_piece_move(board, from_row, from_col, to_row, to_col)) {
        return MOVE_ILLEGAL;
    }

    /* Copy the piece to the destination (this replaces any captured piece),
       then empty the square it came from. */
    board[to_row][to_col] = board[from_row][from_col];
    board[from_row][from_col] = EMPTY_SQUARE;

    return MOVE_OK;
}