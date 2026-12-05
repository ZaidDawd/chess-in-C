#ifndef MOVES_H
#define MOVES_H

#include "board.h"
#include "pieces.h"   /* for the Player type */

/* The possible outcomes of selecting a piece or trying to move it. */
typedef enum {
    MOVE_OK,                  /* everything is fine (the move is legal / was made) */
    MOVE_NO_PIECE,            /* the starting square is empty */
    MOVE_WRONG_COLOR,         /* the piece belongs to the other player */
    MOVE_SAME_SQUARE,         /* the start and destination are the same square */
    MOVE_ILLEGAL,             /* the move breaks the piece's movement rules */
    MOVE_KING_IN_CHECK,       /* the move would leave the player's own king attacked */
    MOVE_CASTLE_NOT_ALLOWED,  /* castling right lost, or pieces in the way */
    MOVE_CASTLE_UNSAFE,       /* castling while in check, or through/onto an attacked square */
    MOVE_BAD_PROMOTION        /* a promotion was needed but no valid piece was chosen */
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
 * Checks whether the given player may pick the piece on this square.
 * Returns MOVE_OK, MOVE_NO_PIECE (empty square) or MOVE_WRONG_COLOR
 * (the piece belongs to the opponent). The board is not changed.
 */
MoveResult check_selection(char board[BOARD_SIZE][BOARD_SIZE],
                           int row, int col, Player player);

/*
 * Returns 1 if moving the piece from (from_row, from_col) to row to_row
 * would promote a pawn (a White pawn reaching row 0, or a Black pawn
 * reaching row 7). The board is not changed.
 */
int needs_promotion(char board[BOARD_SIZE][BOARD_SIZE],
                    int from_row, int from_col, int to_row);

/*
 * Tests whether a move is fully legal for the given player, WITHOUT
 * making it. Checks ownership, movement rules, castling, en passant and
 * king safety.
 * Returns MOVE_OK if the move is legal, otherwise the reason it is not.
 * The board is always left exactly as it was, and the state is not changed.
 */
MoveResult test_move(char board[BOARD_SIZE][BOARD_SIZE],
                     const GameState *state, Player player,
                     int from_row, int from_col,
                     int to_row, int to_col);

/*
 * Makes a move for the given player if it is legal (see test_move).
 * Handles captures, castling (moves the rook too), en passant (removes the
 * captured pawn) and promotion, then updates the game state.
 *
 * 'promotion' is the piece to promote to: 'q', 'r', 'b' or 'n' (either case).
 * It is only used when the move promotes a pawn; otherwise pass '\0'.
 *
 * Returns MOVE_OK if the board was changed, otherwise an error code
 * and the board and state are left exactly as they were.
 */
MoveResult move_piece(char board[BOARD_SIZE][BOARD_SIZE],
                      GameState *state, Player player,
                      int from_row, int from_col,
                      int to_row, int to_col,
                      char promotion);

#endif /* MOVES_H */