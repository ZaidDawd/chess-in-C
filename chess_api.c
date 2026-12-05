#include <stddef.h>
#include "chess_api.h"
#include "board.h"
#include "pieces.h"
#include "moves.h"
#include "check.h"

/* ---------- The one game this DLL keeps in memory ---------- */

typedef struct {
    char board[BOARD_SIZE][BOARD_SIZE];
    GameState state;          /* castling rights and en passant target */
    Player current_player;    /* whose turn it is */
    int status;               /* one of the CHESS_STATUS_... values */
    int started;              /* 1 once chess_new_game() has run */
} Game;

/* "static" keeps this private to this file. Python can never touch it directly. */
static Game game;

/* ---------- Private helpers ---------- */

/* Returns 1 if the number is a valid row or column (0-7). */
static int in_range(int value)
{
    return value >= 0 && value < BOARD_SIZE;
}

/* Returns 1 if the game has ended and no more moves are allowed. */
static int game_is_over(void)
{
    return game.status == CHESS_STATUS_CHECKMATE ||
           game.status == CHESS_STATUS_STALEMATE;
}

/* Works out the status of the player to move and stores it. */
static void refresh_status(void)
{
    if (is_checkmate(game.board, &game.state, game.current_player)) {
        game.status = CHESS_STATUS_CHECKMATE;
    } else if (is_stalemate(game.board, &game.state, game.current_player)) {
        game.status = CHESS_STATUS_STALEMATE;
    } else if (is_in_check(game.board, game.current_player)) {
        game.status = CHESS_STATUS_CHECK;
    } else {
        game.status = CHESS_STATUS_NORMAL;
    }
}

/* Translates the engine's MoveResult into the API's public error codes. */
static int translate_result(MoveResult result)
{
    switch (result) {
        case MOVE_OK:                 return CHESS_MOVE_OK;
        case MOVE_NO_PIECE:           return CHESS_ERR_NO_PIECE;
        case MOVE_WRONG_COLOR:        return CHESS_ERR_WRONG_COLOR;
        case MOVE_SAME_SQUARE:        return CHESS_ERR_SAME_SQUARE;
        case MOVE_ILLEGAL:            return CHESS_ERR_ILLEGAL;
        case MOVE_KING_IN_CHECK:      return CHESS_ERR_KING_IN_CHECK;
        case MOVE_CASTLE_NOT_ALLOWED: return CHESS_ERR_CASTLE_NOT_ALLOWED;
        case MOVE_CASTLE_UNSAFE:      return CHESS_ERR_CASTLE_UNSAFE;
        case MOVE_BAD_PROMOTION:      return CHESS_ERR_BAD_PROMOTION;
    }

    return CHESS_ERR_ILLEGAL;  /* not reachable, but keeps every compiler happy */
}

/* Makes sure a game exists, so a caller that forgot chess_new_game() is safe. */
static void ensure_game(void)
{
    if (!game.started) {
        chess_new_game();
    }
}

/* ---------- Public API ---------- */

void chess_new_game(void)
{
    init_board(game.board);
    init_game_state(&game.state);
    game.current_player = PLAYER_WHITE;  /* White always moves first */
    game.started = 1;
    refresh_status();
}

int chess_get_board(char *buffer, int buffer_size)
{
    ensure_game();

    if (buffer == NULL || buffer_size < CHESS_BOARD_BUFFER_SIZE) {
        return -1;
    }

    /* Flatten the 8x8 array into a 64-character string. */
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            buffer[row * BOARD_SIZE + col] = game.board[row][col];
        }
    }
    buffer[BOARD_SIZE * BOARD_SIZE] = '\0';

    return 0;
}

int chess_get_current_player(void)
{
    ensure_game();

    return (game.current_player == PLAYER_WHITE) ? CHESS_WHITE : CHESS_BLACK;
}

int chess_make_move(int from_row, int from_col,
                    int to_row, int to_col, char promotion)
{
    ensure_game();

    /* Validate everything BEFORE touching the game. */
    if (!in_range(from_row) || !in_range(from_col) ||
        !in_range(to_row) || !in_range(to_col)) {
        return CHESS_ERR_BAD_COORDINATES;
    }

    if (game_is_over()) {
        return CHESS_ERR_GAME_OVER;
    }

    /* The engine checks every rule. move_piece() changes the board and the
       game state only if the whole move is legal. */
    MoveResult result = move_piece(game.board, &game.state, game.current_player,
                                   from_row, from_col, to_row, to_col, promotion);
    if (result != MOVE_OK) {
        return translate_result(result);
    }

    /* The move happened: pass the turn and see how the position looks now. */
    game.current_player = (game.current_player == PLAYER_WHITE) ? PLAYER_BLACK
                                                                : PLAYER_WHITE;
    refresh_status();

    return CHESS_MOVE_OK;
}

int chess_get_status(void)
{
    ensure_game();

    return game.status;
}

int chess_get_legal_moves(int from_row, int from_col,
                          int *destinations, int max_destinations)
{
    ensure_game();

    if (!in_range(from_row) || !in_range(from_col)) {
        return -1;
    }
    if (destinations == NULL || max_destinations < CHESS_MAX_DESTINATIONS) {
        return -1;
    }
    if (game_is_over()) {
        return 0;
    }

    /* Ask the engine about every possible destination. test_move() applies the
       full rules and never changes the board, so this is completely safe. */
    int count = 0;
    for (int to_row = 0; to_row < BOARD_SIZE; to_row++) {
        for (int to_col = 0; to_col < BOARD_SIZE; to_col++) {
            if (test_move(game.board, &game.state, game.current_player,
                          from_row, from_col, to_row, to_col) == MOVE_OK) {
                destinations[count] = to_row * BOARD_SIZE + to_col;
                count++;
            }
        }
    }

    return count;
}

int chess_is_promotion_move(int from_row, int from_col, int to_row, int to_col)
{
    ensure_game();

    if (!in_range(from_row) || !in_range(from_col) ||
        !in_range(to_row) || !in_range(to_col)) {
        return -1;
    }
    if (game_is_over()) {
        return 0;
    }

    if (test_move(game.board, &game.state, game.current_player,
                  from_row, from_col, to_row, to_col) != MOVE_OK) {
        return 0;
    }

    return needs_promotion(game.board, from_row, from_col, to_row) ? 1 : 0;
}