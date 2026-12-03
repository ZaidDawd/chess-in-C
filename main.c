#include <stdio.h>
#include "board.h"

int main(void)
{
    char board[BOARD_SIZE][BOARD_SIZE];

    init_board(board);
    print_board(board);

    return 0;
}