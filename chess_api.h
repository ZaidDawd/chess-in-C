#ifndef CHESS_API_H
#define CHESS_API_H

/*
 * chess_api.h - the "front door" of the chess engine.
 *
 * Python (through ctypes) only ever talks to the functions declared here.
 * The engine keeps ONE game in memory; every function works on that game.
 * All values passed in or out are plain integers, characters and buffers.
 *
 * Coordinates: row 0 is rank 8, row 7 is rank 1; column 0 is file a,
 * column 7 is file h. So e2 is row 6, column 4.
 */

/* Marks a function as exported from the DLL (Windows) or visible (other systems). */
#ifdef _WIN32
    #define CHESS_API __declspec(dllexport)
#else
    #define CHESS_API __attribute__((visibility("default")))
#endif

/* ---------- Players (returned by chess_get_current_player) ---------- */
#define CHESS_WHITE 0
#define CHESS_BLACK 1

/* ---------- Game status (returned by chess_get_status) ----------
 * The status describes the player whose turn it is. */
#define CHESS_STATUS_NORMAL    0   /* the game goes on, no check */
#define CHESS_STATUS_CHECK     1   /* the player to move is in check */
#define CHESS_STATUS_CHECKMATE 2   /* the player to move is checkmated (the game is over) */
#define CHESS_STATUS_STALEMATE 3   /* the player to move is stalemated (a draw, game over) */

/* ---------- Results of chess_make_move ---------- */
#define CHESS_MOVE_OK                 0   /* the move was made */
#define CHESS_ERR_BAD_COORDINATES     1   /* a row or column was outside 0-7 */
#define CHESS_ERR_GAME_OVER           2   /* the game already ended in checkmate or stalemate */
#define CHESS_ERR_NO_PIECE            3   /* the starting square is empty */
#define CHESS_ERR_WRONG_COLOR         4   /* the piece belongs to the player who is NOT to move */
#define CHESS_ERR_SAME_SQUARE         5   /* start and destination are the same square */
#define CHESS_ERR_ILLEGAL             6   /* the piece cannot move like that */
#define CHESS_ERR_KING_IN_CHECK       7   /* the move would leave your own king attacked */
#define CHESS_ERR_CASTLE_NOT_ALLOWED  8   /* castling right lost, or pieces in between */
#define CHESS_ERR_CASTLE_UNSAFE       9   /* castling out of / through / into check */
#define CHESS_ERR_BAD_PROMOTION      10   /* a pawn is promoting but no valid piece (q r b n) was given */

/* ---------- Sizes of the buffers Python must provide ---------- */
#define CHESS_BOARD_BUFFER_SIZE 65   /* 64 squares + 1 end-of-string byte */
#define CHESS_MAX_DESTINATIONS  64   /* room for every square on the board */

/*
 * Starts a fresh game: starting position, all castling rights, White to move.
 * Calling this again at any time throws away the old game.
 */
CHESS_API void chess_new_game(void);

/*
 * Copies the board into 'buffer' as 64 characters, row by row starting with
 * rank 8 (index = row * 8 + col), followed by a terminating '\0'.
 * Uppercase = White, lowercase = Black, '.' = empty.
 * 'buffer_size' must be at least CHESS_BOARD_BUFFER_SIZE.
 * Returns 0 on success, -1 if the buffer is missing or too small.
 */
CHESS_API int chess_get_board(char *buffer, int buffer_size);

/* Returns CHESS_WHITE or CHESS_BLACK: whose turn it is. */
CHESS_API int chess_get_current_player(void);

/*
 * Tries to make a move for the player whose turn it is.
 * 'promotion' is only used when the move promotes a pawn: pass 'q', 'r', 'b'
 * or 'n' (either case). Otherwise pass '\0'.
 *
 * Returns CHESS_MOVE_OK if the move was made (the turn then passes to the
 * other player), or one of the CHESS_ERR_... codes. A move that is refused
 * changes nothing: the board, castling rights, en passant target and the
 * current player all stay exactly as they were.
 */
CHESS_API int chess_make_move(int from_row, int from_col,
                              int to_row, int to_col, char promotion);

/*
 * Returns one of the CHESS_STATUS_... values for the player to move.
 * After CHECKMATE or STALEMATE no more moves are accepted until
 * chess_new_game() is called. If it is CHECKMATE, the winner is the
 * player who is NOT currently to move.
 */
CHESS_API int chess_get_status(void);

/*
 * Finds every square the piece on (from_row, from_col) may legally move to
 * right now (castling, en passant and king safety included).
 *
 * Each destination is written into 'destinations' as row * 8 + col.
 * 'max_destinations' must be at least CHESS_MAX_DESTINATIONS.
 *
 * Returns the number of destinations (0 if the square is empty, holds the
 * other player's piece, has no legal move, or the game is over), or -1 if
 * the coordinates or the array are invalid.
 */
CHESS_API int chess_get_legal_moves(int from_row, int from_col,
                                    int *destinations, int max_destinations);

/*
 * Tells the GUI whether a move would promote a pawn, so it knows when to
 * ask the player which piece they want.
 *
 * Returns 1 if the move is legal AND promotes a pawn, 0 otherwise,
 * or -1 if a coordinate is outside 0-7. The game is not changed.
 */
CHESS_API int chess_is_promotion_move(int from_row, int from_col,
                                      int to_row, int to_col);

#endif /* CHESS_API_H */