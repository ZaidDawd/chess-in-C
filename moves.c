#include <ctype.h>
#include <stdlib.h>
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

int needs_promotion(char board[BOARD_SIZE][BOARD_SIZE],
                    int from_row, int from_col, int to_row)
{
    char piece = board[from_row][from_col];

    /* A White pawn promotes on row 0 (rank 8), a Black pawn on row 7 (rank 1). */
    return (piece == 'P' && to_row == 0) ||
           (piece == 'p' && to_row == BOARD_SIZE - 1);
}

/* ---------- Helpers for the special moves (private to this file) ---------- */

/* Returns 1 if the character is one of the four allowed promotion pieces. */
static int is_promotion_choice(char c)
{
    return c == 'q' || c == 'r' || c == 'b' || c == 'n';
}

/*
 * Returns 1 if the player is TRYING to castle: a king on its starting
 * square (e1 or e8) moving two squares sideways to the c or g file.
 * This does not say whether castling is allowed, only that it is being tried.
 */
static int is_castling_attempt(char board[BOARD_SIZE][BOARD_SIZE],
                               int from_row, int from_col,
                               int to_row, int to_col)
{
    char piece = board[from_row][from_col];

    /* White's king starts on row 7, Black's king on row 0. Both start in column 4. */
    int home_row = is_white_piece(piece) ? 7 : 0;

    return (piece == 'K' || piece == 'k') &&
           from_row == home_row && from_col == 4 &&
           to_row == home_row &&
           (to_col == 6 || to_col == 2);
}

/*
 * Decides whether a castling attempt is allowed.
 * Returns MOVE_OK, MOVE_CASTLE_NOT_ALLOWED or MOVE_CASTLE_UNSAFE.
 */
static MoveResult check_castling(char board[BOARD_SIZE][BOARD_SIZE],
                                 const GameState *state, Player player,
                                 int from_row, int from_col, int to_col)
{
    int row = from_row;
    int kingside = (to_col == 6);

    /* 1. The king and this rook must never have moved (or the rook been captured). */
    int right;
    if (player == PLAYER_WHITE) {
        right = kingside ? state->white_kingside : state->white_queenside;
    } else {
        right = kingside ? state->black_kingside : state->black_queenside;
    }
    if (!right) {
        return MOVE_CASTLE_NOT_ALLOWED;
    }

    /* 2. The rook must really be in its corner. */
    char rook = (player == PLAYER_WHITE) ? 'R' : 'r';
    int rook_col = kingside ? 7 : 0;
    if (board[row][rook_col] != rook) {
        return MOVE_CASTLE_NOT_ALLOWED;
    }

    /* 3. Every square between the king and the rook must be empty.
          Kingside: f and g (columns 5, 6). Queenside: b, c and d (columns 1, 2, 3). */
    int first = kingside ? 5 : 1;
    int last = kingside ? 6 : 3;
    for (int col = first; col <= last; col++) {
        if (board[row][col] != EMPTY_SQUARE) {
            return MOVE_CASTLE_NOT_ALLOWED;
        }
    }

    /* 4. The king may not be in check right now... */
    if (is_in_check(board, player)) {
        return MOVE_CASTLE_UNSAFE;
    }

    /* 5. ...and may not pass through or land on an attacked square. */
    Player opponent = (player == PLAYER_WHITE) ? PLAYER_BLACK : PLAYER_WHITE;
    int step = kingside ? 1 : -1;
    if (is_square_attacked(board, row, from_col + step, opponent) ||
        is_square_attacked(board, row, from_col + 2 * step, opponent)) {
        return MOVE_CASTLE_UNSAFE;
    }

    return MOVE_OK;
}

/*
 * Returns 1 if the move is a legal-looking en passant capture:
 * a pawn moving diagonally forward onto the en passant target square,
 * with the enemy pawn that just double-stepped sitting beside it.
 * (King safety is checked separately in test_move.)
 */
static int is_en_passant_move(char board[BOARD_SIZE][BOARD_SIZE],
                              const GameState *state,
                              int from_row, int from_col,
                              int to_row, int to_col)
{
    char piece = board[from_row][from_col];

    if (piece != 'P' && piece != 'p') {
        return 0;
    }

    /* There must be an en passant target, and it must be where we are going. */
    if (state->ep_row < 0 || to_row != state->ep_row || to_col != state->ep_col) {
        return 0;
    }

    /* It must be a one-square diagonal move forward onto an empty square. */
    int direction = is_white_piece(piece) ? -1 : 1;
    if (to_row != from_row + direction || abs(to_col - from_col) != 1) {
        return 0;
    }
    if (board[to_row][to_col] != EMPTY_SQUARE) {
        return 0;
    }

    /* The pawn being captured stands beside us: same row as us, same column as the target. */
    char enemy_pawn = is_white_piece(piece) ? 'p' : 'P';
    return board[from_row][to_col] == enemy_pawn;
}

/*
 * A square touched by a move can end castling rights:
 *  - the king's home square (e1 / e8): that player loses both rights,
 *  - a rook's home corner (a1, h1, a8, h8): that one right is lost.
 * Calling this for both the starting square and the destination covers
 * "the king moved", "the rook moved" and "the rook was captured".
 */
static void clear_castling_rights_for_square(GameState *state, int row, int col)
{
    if (row == 7 && col == 4) {
        state->white_kingside = 0;
        state->white_queenside = 0;
    } else if (row == 0 && col == 4) {
        state->black_kingside = 0;
        state->black_queenside = 0;
    } else if (row == 7 && col == 0) {
        state->white_queenside = 0;
    } else if (row == 7 && col == 7) {
        state->white_kingside = 0;
    } else if (row == 0 && col == 0) {
        state->black_queenside = 0;
    } else if (row == 0 && col == 7) {
        state->black_kingside = 0;
    }
}

/* Updates castling rights and the en passant target after a move is made. */
static void update_game_state(GameState *state, char piece,
                              int from_row, int from_col,
                              int to_row, int to_col)
{
    clear_castling_rights_for_square(state, from_row, from_col);
    clear_castling_rights_for_square(state, to_row, to_col);

    /* An en passant chance only lasts one move, so clear it first. */
    state->ep_row = -1;
    state->ep_col = -1;

    /* If a pawn just moved two squares, remember the square it jumped over. */
    if ((piece == 'P' || piece == 'p') && abs(to_row - from_row) == 2) {
        state->ep_row = (from_row + to_row) / 2;
        state->ep_col = from_col;
    }
}

/* ---------- Testing and making moves ---------- */

MoveResult test_move(char board[BOARD_SIZE][BOARD_SIZE],
                     const GameState *state, Player player,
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

    /* Castling has its own rules, including its own king-safety checks. */
    if (is_castling_attempt(board, from_row, from_col, to_row, to_col)) {
        return check_castling(board, state, player, from_row, from_col, to_col);
    }

    /* En passant is a special pawn capture that pieces.c does not know about. */
    int en_passant = is_en_passant_move(board, state, from_row, from_col, to_row, to_col);

    /* Every other move must follow the piece's normal movement rules. */
    if (!en_passant && !is_valid_piece_move(board, from_row, from_col, to_row, to_col)) {
        return MOVE_ILLEGAL;
    }

    /* Save the squares we are about to change. */
    char moving_piece = board[from_row][from_col];
    char captured_piece = board[to_row][to_col];  /* '.' if nothing is captured */
    char passed_pawn = board[from_row][to_col];   /* only used for en passant */

    /* Temporarily make the move (including any capture)... */
    board[to_row][to_col] = moving_piece;
    board[from_row][from_col] = EMPTY_SQUARE;
    if (en_passant) {
        board[from_row][to_col] = EMPTY_SQUARE;   /* the captured pawn disappears */
    }

    /* ...see whether our own king is attacked... */
    int king_attacked = is_in_check(board, player);

    /* ...and ALWAYS put everything back exactly as it was. */
    board[from_row][from_col] = moving_piece;
    board[to_row][to_col] = captured_piece;
    if (en_passant) {
        board[from_row][to_col] = passed_pawn;
    }

    if (king_attacked) {
        return MOVE_KING_IN_CHECK;
    }

    return MOVE_OK;
}

MoveResult move_piece(char board[BOARD_SIZE][BOARD_SIZE],
                      GameState *state, Player player,
                      int from_row, int from_col,
                      int to_row, int to_col,
                      char promotion)
{
    /* First find out whether the move is legal (this doesn't change anything). */
    MoveResult result = test_move(board, state, player, from_row, from_col, to_row, to_col);
    if (result != MOVE_OK) {
        return result;
    }

    char piece = board[from_row][from_col];

    /* If a pawn is promoting, we need a valid piece choice before changing anything. */
    char choice = (char)tolower((unsigned char)promotion);
    int promoting = needs_promotion(board, from_row, from_col, to_row);
    if (promoting && !is_promotion_choice(choice)) {
        return MOVE_BAD_PROMOTION;
    }

    /* Work out what kind of move this is BEFORE the board changes. */
    int castling = is_castling_attempt(board, from_row, from_col, to_row, to_col);
    int en_passant = is_en_passant_move(board, state, from_row, from_col, to_row, to_col);

    /* The basic move: copy the piece to the destination (this replaces any
       captured piece), then empty the square it came from. */
    board[to_row][to_col] = piece;
    board[from_row][from_col] = EMPTY_SQUARE;

    /* En passant: the captured pawn is NOT on the destination square, so remove it. */
    if (en_passant) {
        board[from_row][to_col] = EMPTY_SQUARE;
    }

    /* Castling: the rook jumps over the king to the square beside it. */
    if (castling) {
        int rook_from_col = (to_col > from_col) ? 7 : 0;
        int rook_to_col = (to_col > from_col) ? 5 : 3;

        board[to_row][rook_to_col] = board[to_row][rook_from_col];
        board[to_row][rook_from_col] = EMPTY_SQUARE;
    }

    /* Promotion: replace the pawn with the chosen piece in the pawn's colour. */
    if (promoting) {
        board[to_row][to_col] = is_white_piece(piece) ? (char)toupper((unsigned char)choice)
                                                      : choice;
    }

    update_game_state(state, piece, from_row, from_col, to_row, to_col);

    return MOVE_OK;
}