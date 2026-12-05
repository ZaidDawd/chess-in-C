#include <ctype.h>
#include <stdlib.h>
#include "pieces.h"

/* ---------- Small helper functions ---------- */

int is_white_piece(char piece)
{
    /* Uppercase letters are White. '.' is not a letter, so it returns 0. */
    return isupper((unsigned char)piece) != 0;
}

int is_black_piece(char piece)
{
    /* Lowercase letters are Black. */
    return islower((unsigned char)piece) != 0;
}

int piece_belongs_to(char piece, Player player)
{
    if (player == PLAYER_WHITE) {
        return is_white_piece(piece);
    }
    return is_black_piece(piece);
}

/* Returns 1 if both characters are pieces of the same color. */
static int same_color(char a, char b)
{
    return (is_white_piece(a) && is_white_piece(b)) ||
           (is_black_piece(a) && is_black_piece(b));
}

/* Returns 1 if n is positive, -1 if negative, 0 if zero. */
static int sign(int n)
{
    if (n > 0) {
        return 1;
    }
    if (n < 0) {
        return -1;
    }
    return 0;
}

/*
 * Checks that every square BETWEEN the start and the destination is empty.
 * The start and destination themselves are not checked.
 *
 * Only call this when the move is a straight line or a perfect diagonal.
 * (Otherwise the loop below would never reach the destination.)
 */
static int path_is_clear(char board[BOARD_SIZE][BOARD_SIZE],
                         int from_row, int from_col,
                         int to_row, int to_col)
{
    int row_step = sign(to_row - from_row);
    int col_step = sign(to_col - from_col);

    int row = from_row + row_step;
    int col = from_col + col_step;

    while (row != to_row || col != to_col) {
        if (board[row][col] != EMPTY_SQUARE) {
            return 0;  /* something is in the way */
        }
        row += row_step;
        col += col_step;
    }

    return 1;
}

/* ---------- One function per piece type (private to this file) ---------- */

static int is_valid_pawn_move(char board[BOARD_SIZE][BOARD_SIZE],
                              int from_row, int from_col,
                              int to_row, int to_col)
{
    char pawn = board[from_row][from_col];
    char target = board[to_row][to_col];

    /* Row 0 is rank 8, so White moves UP the array (row gets smaller)
       and Black moves DOWN the array (row gets bigger). */
    int direction = is_white_piece(pawn) ? -1 : 1;

    /* White pawns start on rank 2 (row 6). Black pawns start on rank 7 (row 1). */
    int start_row = is_white_piece(pawn) ? 6 : 1;

    int row_diff = to_row - from_row;
    int col_diff = to_col - from_col;

    /* One square forward: the square must be empty. */
    if (col_diff == 0 && row_diff == direction) {
        return target == EMPTY_SQUARE;
    }

    /* Two squares forward from the starting row: both squares must be empty. */
    if (col_diff == 0 && row_diff == 2 * direction && from_row == start_row) {
        int middle_row = from_row + direction;
        return board[middle_row][from_col] == EMPTY_SQUARE &&
               target == EMPTY_SQUARE;
    }

    /* One square diagonally forward: only allowed as a capture. */
    if (abs(col_diff) == 1 && row_diff == direction) {
        return target != EMPTY_SQUARE && !same_color(pawn, target);
    }

    return 0;
}

static int is_valid_rook_move(char board[BOARD_SIZE][BOARD_SIZE],
                              int from_row, int from_col,
                              int to_row, int to_col)
{
    /* A rook stays in the same row or the same column. */
    if (from_row != to_row && from_col != to_col) {
        return 0;
    }
    return path_is_clear(board, from_row, from_col, to_row, to_col);
}

static int is_valid_bishop_move(char board[BOARD_SIZE][BOARD_SIZE],
                                int from_row, int from_col,
                                int to_row, int to_col)
{
    /* A diagonal move changes the row and column by the same amount. */
    if (abs(to_row - from_row) != abs(to_col - from_col)) {
        return 0;
    }
    return path_is_clear(board, from_row, from_col, to_row, to_col);
}

static int is_valid_knight_move(int from_row, int from_col,
                                int to_row, int to_col)
{
    int row_diff = abs(to_row - from_row);
    int col_diff = abs(to_col - from_col);

    /* An L-shape: 2 squares one way and 1 square the other way.
       Knights jump, so there is no path check. */
    return (row_diff == 2 && col_diff == 1) ||
           (row_diff == 1 && col_diff == 2);
}

static int is_valid_queen_move(char board[BOARD_SIZE][BOARD_SIZE],
                               int from_row, int from_col,
                               int to_row, int to_col)
{
    /* A queen moves like a rook or like a bishop. */
    return is_valid_rook_move(board, from_row, from_col, to_row, to_col) ||
           is_valid_bishop_move(board, from_row, from_col, to_row, to_col);
}

static int is_valid_king_move(int from_row, int from_col,
                              int to_row, int to_col)
{
    /* One square in any direction. */
    return abs(to_row - from_row) <= 1 && abs(to_col - from_col) <= 1;
}

/* ---------- The main validation function ---------- */

int is_valid_piece_move(char board[BOARD_SIZE][BOARD_SIZE],
                        int from_row, int from_col,
                        int to_row, int to_col)
{
    char piece = board[from_row][from_col];
    char target = board[to_row][to_col];

    /* There must be a piece to move. */
    if (piece == EMPTY_SQUARE) {
        return 0;
    }

    /* The piece must actually go somewhere. */
    if (from_row == to_row && from_col == to_col) {
        return 0;
    }

    /* A piece cannot land on one of its own side's pieces. */
    if (target != EMPTY_SQUARE && same_color(piece, target)) {
        return 0;
    }

    /* tolower lets us use one set of cases for both White and Black. */
    switch (tolower((unsigned char)piece)) {
        case 'p':
            return is_valid_pawn_move(board, from_row, from_col, to_row, to_col);
        case 'r':
            return is_valid_rook_move(board, from_row, from_col, to_row, to_col);
        case 'b':
            return is_valid_bishop_move(board, from_row, from_col, to_row, to_col);
        case 'n':
            return is_valid_knight_move(from_row, from_col, to_row, to_col);
        case 'q':
            return is_valid_queen_move(board, from_row, from_col, to_row, to_col);
        case 'k':
            return is_valid_king_move(from_row, from_col, to_row, to_col);
        default:
            return 0;
    }
}