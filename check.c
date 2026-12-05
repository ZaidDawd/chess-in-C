#include <ctype.h>
#include <stdlib.h>
#include "check.h"
#include "moves.h"   /* for test_move() */

int find_king(char board[BOARD_SIZE][BOARD_SIZE], Player player,
              int *row, int *col)
{
    /* White's king is 'K' and Black's king is 'k'. */
    char king = (player == PLAYER_WHITE) ? 'K' : 'k';

    for (int r = 0; r < BOARD_SIZE; r++) {
        for (int c = 0; c < BOARD_SIZE; c++) {
            if (board[r][c] == king) {
                *row = r;
                *col = c;
                return 1;
            }
        }
    }

    return 0;  /* no king on the board */
}

/*
 * Returns 1 if a pawn standing on (pawn_row, pawn_col) attacks the
 * square (target_row, target_col).
 *
 * A pawn attacks the two squares diagonally in front of it, whether
 * those squares are empty or not. This is different from how a pawn MOVES.
 */
static int pawn_attacks_square(char pawn, int pawn_row, int pawn_col,
                               int target_row, int target_col)
{
    /* Row 0 is rank 8, so White attacks "up" (row - 1)
       and Black attacks "down" (row + 1). */
    int direction = is_white_piece(pawn) ? -1 : 1;

    return target_row == pawn_row + direction &&
           abs(target_col - pawn_col) == 1;
}

int is_square_attacked(char board[BOARD_SIZE][BOARD_SIZE],
                       int row, int col, Player attacker)
{
    /* Look at every square. If it holds an attacker's piece, ask
       whether that piece attacks the target square. */
    for (int r = 0; r < BOARD_SIZE; r++) {
        for (int c = 0; c < BOARD_SIZE; c++) {
            char piece = board[r][c];

            /* Skip empty squares and the other side's pieces. */
            if (!piece_belongs_to(piece, attacker)) {
                continue;
            }

            if (tolower((unsigned char)piece) == 'p') {
                /* Pawns attack diagonally, so they get their own test. */
                if (pawn_attacks_square(piece, r, c, row, col)) {
                    return 1;
                }
            } else {
                /* For every other piece, "attacking a square" means the
                   same as "being able to move there", including the
                   rule that sliding pieces can't pass through others. */
                if (is_valid_piece_move(board, r, c, row, col)) {
                    return 1;
                }
            }
        }
    }

    return 0;
}

int is_in_check(char board[BOARD_SIZE][BOARD_SIZE], Player player)
{
    int king_row;
    int king_col;

    if (!find_king(board, player, &king_row, &king_col)) {
        return 0;  /* no king found, so it can't be in check */
    }

    /* The opponent is whoever is not 'player'. */
    Player opponent = (player == PLAYER_WHITE) ? PLAYER_BLACK : PLAYER_WHITE;

    return is_square_attacked(board, king_row, king_col, opponent);
}

int has_legal_move(char board[BOARD_SIZE][BOARD_SIZE],
                   const GameState *state, Player player)
{
    /* Try every starting square... */
    for (int from_row = 0; from_row < BOARD_SIZE; from_row++) {
        for (int from_col = 0; from_col < BOARD_SIZE; from_col++) {

            /* ...but only squares that hold one of this player's pieces. */
            if (!piece_belongs_to(board[from_row][from_col], player)) {
                continue;
            }

            /* For that piece, try every destination square. */
            for (int to_row = 0; to_row < BOARD_SIZE; to_row++) {
                for (int to_col = 0; to_col < BOARD_SIZE; to_col++) {

                    /* test_move() checks the movement rules (castling and
                       en passant included) AND king safety, and always
                       leaves the board unchanged. */
                    if (test_move(board, state, player, from_row, from_col,
                                  to_row, to_col) == MOVE_OK) {
                        return 1;  /* one legal move is enough */
                    }
                }
            }
        }
    }

    return 0;  /* every piece, every destination: nothing is legal */
}

int is_checkmate(char board[BOARD_SIZE][BOARD_SIZE],
                 const GameState *state, Player player)
{
    return is_in_check(board, player) && !has_legal_move(board, state, player);
}

int is_stalemate(char board[BOARD_SIZE][BOARD_SIZE],
                 const GameState *state, Player player)
{
    return !is_in_check(board, player) && !has_legal_move(board, state, player);
}