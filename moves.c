#include <string.h>
#include "moves.h"
#include "pieces.h"
#include "check.h"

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

MoveResult check_selection(char board[BOARD_SIZE][BOARD_SIZE],
                           int row, int col, Player player)
{
    if (!has_piece(board, row, col)) {
        return MOVE_NO_PIECE;
    }

    /* The piece's letter case tells us who owns it. */
    if (!piece_belongs_to(board[row][col], player)) {
        return MOVE_WRONG_COLOR;
    }

    return MOVE_OK;
}

MoveResult test_move(char board[BOARD_SIZE][BOARD_SIZE], Player player,
                     int from_row, int from_col,
                     int to_row, int to_col)
{
    /* The starting square must hold one of this player's pieces. */
    MoveResult selection = check_selection(board, from_row, from_col, player);
    if (selection != MOVE_OK) {
        return selection;
    }

    if (from_row == to_row && from_col == to_col) {
        return MOVE_SAME_SQUARE;
    }

    /* Ask pieces.c whether this move follows the piece's rules. */
    if (!is_valid_piece_move(board, from_row, from_col, to_row, to_col)) {
        return MOVE_ILLEGAL;
    }

    /* Save the two squares we are about to change. */
    char moving_piece = board[from_row][from_col];
    char captured_piece = board[to_row][to_col];  /* '.' if nothing is captured */

    /* Temporarily make the move (including any capture)... */
    board[to_row][to_col] = moving_piece;
    board[from_row][from_col] = EMPTY_SQUARE;

    /* ...see whether our own king is attacked... */
    int king_attacked = is_in_check(board, player);

    /* ...and ALWAYS put both squares back exactly as they were. */
    board[from_row][from_col] = moving_piece;
    board[to_row][to_col] = captured_piece;

    if (king_attacked) {
        return MOVE_KING_IN_CHECK;
    }

    return MOVE_OK;
}

MoveResult move_piece(char board[BOARD_SIZE][BOARD_SIZE], Player player,
                      int from_row, int from_col,
                      int to_row, int to_col)
{
    /* First find out whether the move is legal (this doesn't change the board). */
    MoveResult result = test_move(board, player, from_row, from_col, to_row, to_col);
    if (result != MOVE_OK) {
        return result;
    }

    /* It is legal, so make the move for real: copy the piece to the
       destination (this replaces any captured piece), then empty the
       square it came from. */
    board[to_row][to_col] = board[from_row][from_col];
    board[from_row][from_col] = EMPTY_SQUARE;

    return MOVE_OK;
}