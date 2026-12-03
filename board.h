#ifndef BOARD_H
#define BOARD_H

#define BOARD_SIZE 8
#define EMPTY_SQUARE '.'

/* Fills the board with the standard chess starting position. */
void init_board(char board[BOARD_SIZE][BOARD_SIZE]);

/* Prints the board with rank numbers (1-8) and file letters (a-h). */
void print_board(char board[BOARD_SIZE][BOARD_SIZE]);

#endif /* BOARD_H */