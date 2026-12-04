#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "moves.h"

#define INPUT_SIZE 32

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

int main(void)
{
    char board[BOARD_SIZE][BOARD_SIZE];
    char input[INPUT_SIZE];
    int from_row, from_col;
    int to_row, to_col;

    init_board(board);

    printf("Chess in C - Milestone 3\n");
    printf("Type a square like e2 to pick a piece, then a square like e4 to move it.\n");
    printf("Pieces must follow their movement rules. Type 'quit' at any prompt to exit.\n");
    print_board(board);

    while (1) {
        /* Step 1: ask for the square of the piece to move. */
        if (!read_line("Move from (e.g. e2): ", input, sizeof input)) {
            break;  /* no more input */
        }
        if (strcmp(input, "quit") == 0) {
            break;
        }
        if (!parse_square(input, &from_row, &from_col)) {
            printf("Invalid square. Use a letter a-h followed by a number 1-8.\n");
            continue;
        }
        if (!has_piece(board, from_row, from_col)) {
            printf("There is no piece on %s. Try again.\n", input);
            continue;
        }

        char piece = board[from_row][from_col];
        printf("Selected %c on %s.\n", piece, input);

        /* Step 2: ask for the destination square. */
        if (!read_line("Move to (e.g. e4): ", input, sizeof input)) {
            break;
        }
        if (strcmp(input, "quit") == 0) {
            break;
        }
        if (!parse_square(input, &to_row, &to_col)) {
            printf("Invalid square. Use a letter a-h followed by a number 1-8.\n");
            continue;
        }

        /* Remember what is on the destination so we can report a capture. */
        char captured = board[to_row][to_col];

        /* Step 3: try the move. */
        MoveResult result = move_piece(board, from_row, from_col, to_row, to_col);

        if (result == MOVE_SAME_SQUARE) {
            printf("The destination is the same as the starting square.\n");
        } else if (result == MOVE_NO_PIECE) {
            printf("There is no piece on the starting square.\n");
        } else if (result == MOVE_ILLEGAL) {
            printf("Illegal move: a %c can't move there. Try again.\n", piece);
        } else {
            if (captured != EMPTY_SQUARE) {
                printf("%c captured %c!\n", piece, captured);
            }
            print_board(board);
        }
    }

    printf("Thanks for playing!\n");
    return 0;
}