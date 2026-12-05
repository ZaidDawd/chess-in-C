#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "moves.h"
#include "check.h"

#define INPUT_SIZE 32

/* What happened when we asked the player for input. */
typedef enum {
    INPUT_OK,        /* valid input was entered */
    INPUT_INVALID,   /* the text was not a valid square */
    INPUT_QUIT       /* the player typed quit (or input ended) */
} InputResult;

/* What happened during one attempt at a turn. */
typedef enum {
    TURN_DONE,       /* a move was made, so the turn passes to the other player */
    TURN_RETRY,      /* the attempt failed, the same player tries again */
    TURN_QUIT,       /* the player wants to leave the game */
    TURN_GAME_OVER   /* the move ended the game (checkmate or stalemate) */
} TurnResult;

/*
 * Shows a prompt and reads one line of input into buffer.
 * The text is cleaned up: spaces around it are removed and it is
 * converted to lowercase, so "E2", " e2 " and "e2" all work.
 * Returns 1 on success, or 0 if there is no more input (end of file).
 */
static int read_line(const char *prompt, char *buffer, size_t size)
{
    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buffer, (int)size, stdin) == NULL) {
        return 0;
    }

    /* If there is no newline, the player typed more than the buffer holds.
       Throw away the rest of the line so it doesn't leak into the next prompt. */
    if (strchr(buffer, '\n') == NULL) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* keep discarding */
        }
    }

    /* Remove trailing whitespace (this also removes the newline). */
    size_t length = strlen(buffer);
    while (length > 0 && isspace((unsigned char)buffer[length - 1])) {
        length--;
        buffer[length] = '\0';
    }

    /* Remove leading whitespace by sliding the text to the left. */
    size_t start = 0;
    while (buffer[start] != '\0' && isspace((unsigned char)buffer[start])) {
        start++;
    }
    if (start > 0) {
        memmove(buffer, buffer + start, length - start + 1);
    }

    /* Convert everything to lowercase. */
    for (size_t i = 0; buffer[i] != '\0'; i++) {
        buffer[i] = (char)tolower((unsigned char)buffer[i]);
    }

    return 1;
}

/* Returns the player's name as text, for messages. */
static const char *player_name(Player player)
{
    return (player == PLAYER_WHITE) ? "White" : "Black";
}

/* Returns the player who is NOT the given player. */
static Player other_player(Player player)
{
    return (player == PLAYER_WHITE) ? PLAYER_BLACK : PLAYER_WHITE;
}

/*
 * Asks for one square and converts it to a row and column.
 * Handles "quit" and invalid text, printing a message for invalid text.
 */
static InputResult ask_for_square(const char *prompt, int *row, int *col)
{
    char input[INPUT_SIZE];

    if (!read_line(prompt, input, sizeof input)) {
        return INPUT_QUIT;  /* input ended, so leave the game */
    }
    if (strcmp(input, "quit") == 0) {
        return INPUT_QUIT;
    }
    if (!parse_square(input, row, col)) {
        printf("Invalid square. Use a letter a-h followed by a number 1-8.\n");
        return INPUT_INVALID;
    }

    return INPUT_OK;
}

/*
 * Asks which piece a pawn should be promoted to. Keeps asking until the
 * player gives a valid answer or types quit.
 * On success, *choice is set to 'q', 'r', 'b' or 'n'.
 */
static InputResult ask_for_promotion(char *choice)
{
    char input[INPUT_SIZE];

    while (1) {
        if (!read_line("Promote your pawn to: q = queen, r = rook, b = bishop, n = knight: ",
                       input, sizeof input)) {
            return INPUT_QUIT;
        }
        if (strcmp(input, "quit") == 0) {
            return INPUT_QUIT;
        }

        if (strcmp(input, "q") == 0 || strcmp(input, "queen") == 0) {
            *choice = 'q';
            return INPUT_OK;
        }
        if (strcmp(input, "r") == 0 || strcmp(input, "rook") == 0) {
            *choice = 'r';
            return INPUT_OK;
        }
        if (strcmp(input, "b") == 0 || strcmp(input, "bishop") == 0) {
            *choice = 'b';
            return INPUT_OK;
        }
        if (strcmp(input, "n") == 0 || strcmp(input, "knight") == 0) {
            *choice = 'n';
            return INPUT_OK;
        }

        printf("Invalid choice. Type q, r, b or n.\n");
    }
}

/* Prints an error message that matches the reason a move failed. */
static void print_move_error(MoveResult result, char piece, Player player)
{
    switch (result) {
        case MOVE_NO_PIECE:
            printf("There is no piece on that square.\n");
            break;
        case MOVE_WRONG_COLOR:
            printf("That piece belongs to %s. It is %s's turn.\n",
                   player_name(other_player(player)), player_name(player));
            break;
        case MOVE_SAME_SQUARE:
            printf("The destination is the same as the starting square.\n");
            break;
        case MOVE_ILLEGAL:
            printf("Illegal move: a %c can't move there.\n", piece);
            break;
        case MOVE_KING_IN_CHECK:
            printf("Illegal move: it would leave your king under attack.\n");
            break;
        case MOVE_CASTLE_NOT_ALLOWED:
            printf("Castling is not allowed: the king or that rook has already moved, "
                   "or there are pieces in between.\n");
            break;
        case MOVE_CASTLE_UNSAFE:
            printf("Castling is not allowed: the king is in check, or would pass "
                   "through or land on an attacked square.\n");
            break;
        case MOVE_BAD_PROMOTION:
            printf("A pawn must be promoted to a queen, rook, bishop or knight.\n");
            break;
        case MOVE_OK:
            break;  /* not an error, nothing to print */
    }
}

/*
 * Called after 'mover' has made a move. Looks at the opponent, who moves
 * next, and prints the right message:
 *   - checkmate (mover wins),
 *   - stalemate (draw),
 *   - or a plain check warning.
 * Returns 1 if the game is over, 0 if play should continue.
 */
static int report_game_state(char board[BOARD_SIZE][BOARD_SIZE],
                             const GameState *state, Player mover)
{
    Player opponent = other_player(mover);

    if (is_checkmate(board, state, opponent)) {
        printf("CHECKMATE! %s wins!\n", player_name(mover));
        return 1;
    }

    if (is_stalemate(board, state, opponent)) {
        printf("STALEMATE! The game is a draw.\n");
        return 1;
    }

    if (is_in_check(board, opponent)) {
        printf("CHECK! %s's king is under attack.\n", player_name(opponent));
    }

    return 0;
}

/*
 * Runs ONE attempt at a turn for the given player.
 * Returns TURN_DONE if a move was made, or TURN_GAME_OVER if that move
 * ended the game.
 */
static TurnResult play_turn(char board[BOARD_SIZE][BOARD_SIZE],
                            GameState *state, Player player)
{
    int from_row, from_col;
    int to_row, to_col;
    InputResult input_result;

    printf("--- %s's turn ---\n", player_name(player));

    /* Step 1: ask which piece to move. */
    input_result = ask_for_square("Move from (e.g. e2): ", &from_row, &from_col);
    if (input_result == INPUT_QUIT) {
        return TURN_QUIT;
    }
    if (input_result == INPUT_INVALID) {
        return TURN_RETRY;
    }

    /* Step 2: make sure the square holds one of this player's pieces. */
    MoveResult selection = check_selection(board, from_row, from_col, player);
    if (selection != MOVE_OK) {
        print_move_error(selection, EMPTY_SQUARE, player);
        return TURN_RETRY;
    }

    char piece = board[from_row][from_col];
    printf("Selected %c on %c%d.\n", piece, 'a' + from_col, BOARD_SIZE - from_row);

    /* Step 3: ask where to move it. */
    input_result = ask_for_square("Move to (e.g. e4): ", &to_row, &to_col);
    if (input_result == INPUT_QUIT) {
        return TURN_QUIT;
    }
    if (input_result == INPUT_INVALID) {
        return TURN_RETRY;
    }

    /* Step 4: find out whether the move is legal. This changes nothing,
       so a rejected move costs the player nothing. */
    MoveResult result = test_move(board, state, player, from_row, from_col, to_row, to_col);
    if (result != MOVE_OK) {
        print_move_error(result, piece, player);
        return TURN_RETRY;
    }

    /* Step 5: if a pawn is about to promote, ask what it becomes.
       This only happens for moves that are already known to be legal. */
    char promotion = '\0';
    if (needs_promotion(board, from_row, from_col, to_row)) {
        if (ask_for_promotion(&promotion) == INPUT_QUIT) {
            return TURN_QUIT;
        }
    }

    /* Remember what is on the destination so we can report a capture. */
    char captured = board[to_row][to_col];

    /* Step 6: make the move. */
    result = move_piece(board, state, player, from_row, from_col, to_row, to_col, promotion);
    if (result != MOVE_OK) {
        print_move_error(result, piece, player);
        return TURN_RETRY;
    }

    /* The move worked. Describe anything special that happened. */
    int was_castling = (piece == 'K' || piece == 'k') &&
                       (to_col - from_col == 2 || from_col - to_col == 2);
    int was_en_passant = (piece == 'P' || piece == 'p') &&
                         from_col != to_col && captured == EMPTY_SQUARE;

    if (was_castling) {
        printf("%s castled %s.\n", player_name(player),
               (to_col > from_col) ? "kingside" : "queenside");
    } else if (was_en_passant) {
        printf("%c captured a pawn en passant!\n", piece);
    } else if (captured != EMPTY_SQUARE) {
        printf("%c captured %c!\n", piece, captured);
    }

    if (promotion != '\0') {
        printf("Pawn promoted to %c.\n", board[to_row][to_col]);
    }

    print_board(board);

    /* Did this move end the game? */
    if (report_game_state(board, state, player)) {
        return TURN_GAME_OVER;
    }

    return TURN_DONE;
}

int main(void)
{
    char board[BOARD_SIZE][BOARD_SIZE];
    GameState state;
    Player current_player = PLAYER_WHITE;  /* White always moves first */

    init_board(board);
    init_game_state(&state);

    printf("Chess in C - Final Milestone\n");
    printf("White and Black take turns. Enter squares like e2 and e4.\n");
    printf("To castle, move the king two squares (e1 to g1, for example).\n");
    printf("Type 'quit' at any prompt to exit.\n");
    print_board(board);

    while (1) {
        TurnResult turn = play_turn(board, &state, current_player);

        /* Leave the loop if the player quit or the game has ended.
           No more moves are possible after that. */
        if (turn == TURN_QUIT || turn == TURN_GAME_OVER) {
            break;
        }

        /* Only a successful move passes the turn. */
        if (turn == TURN_DONE) {
            current_player = other_player(current_player);
        }
    }

    printf("Thanks for playing!\n");
    return 0;
}