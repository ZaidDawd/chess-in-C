"""
Communication test for chess_engine.dll.

This is NOT the GUI. It only proves that Python can talk to the C engine
through ctypes. Put this file in the same folder as chess_engine.dll and run:

    python test_engine.py
"""

import ctypes
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
DLL_PATH = HERE / "chess_engine.dll"

# Python 3.8+ on Windows no longer searches PATH for the DLLs that your DLL
# depends on. If the DLL was built with the commands in the guide it needs
# nothing extra, but if you ever see "could not find module ... (or one of
# its dependencies)", this line tells Python where the MinGW runtime lives.
MINGW_BIN = Path(r"C:\msys64\ucrt64\bin")
if os.name == "nt" and MINGW_BIN.is_dir():
    os.add_dll_directory(str(MINGW_BIN))

# CDLL uses the "cdecl" calling convention, which is what the engine uses.
engine = ctypes.CDLL(str(DLL_PATH))

# ---------- Tell ctypes the type of every function ----------
# (Without this, ctypes guesses, and guesses wrong for pointers.)
engine.chess_new_game.argtypes = []
engine.chess_new_game.restype = None

engine.chess_get_board.argtypes = [ctypes.c_char_p, ctypes.c_int]
engine.chess_get_board.restype = ctypes.c_int

engine.chess_get_current_player.argtypes = []
engine.chess_get_current_player.restype = ctypes.c_int

engine.chess_make_move.argtypes = [ctypes.c_int, ctypes.c_int,
                                   ctypes.c_int, ctypes.c_int, ctypes.c_char]
engine.chess_make_move.restype = ctypes.c_int

engine.chess_get_status.argtypes = []
engine.chess_get_status.restype = ctypes.c_int

engine.chess_get_legal_moves.argtypes = [ctypes.c_int, ctypes.c_int,
                                         ctypes.POINTER(ctypes.c_int), ctypes.c_int]
engine.chess_get_legal_moves.restype = ctypes.c_int

engine.chess_is_promotion_move.argtypes = [ctypes.c_int, ctypes.c_int,
                                           ctypes.c_int, ctypes.c_int]
engine.chess_is_promotion_move.restype = ctypes.c_int

# ---------- Names for the numbers the engine returns ----------
PLAYER_NAMES = {0: "White", 1: "Black"}
STATUS_NAMES = {0: "normal", 1: "check", 2: "checkmate", 3: "stalemate"}
RESULT_NAMES = {
    0: "OK", 1: "bad coordinates", 2: "game over", 3: "no piece there",
    4: "wrong colour", 5: "same square", 6: "illegal move",
    7: "would leave king in check", 8: "castling not allowed",
    9: "castling unsafe", 10: "bad promotion choice",
}


# ---------- Small helpers (these only convert formats, no chess rules) ----------
def square(name):
    """Converts 'e2' to (row, col) = (6, 4)."""
    return 8 - int(name[1]), ord(name[0]) - ord("a")


def square_name(index):
    """Converts an engine square index (row * 8 + col) to a name like 'e4'."""
    row, col = divmod(index, 8)
    return chr(ord("a") + col) + str(8 - row)


def get_board():
    """Asks the engine for the board and returns it as a 64-character string."""
    buffer = ctypes.create_string_buffer(65)
    if engine.chess_get_board(buffer, 65) != 0:
        raise RuntimeError("chess_get_board failed")
    return buffer.value.decode("ascii")


def print_board(board):
    for row in range(8):
        print(8 - row, " ", " ".join(board[row * 8:row * 8 + 8]))
    print("\n    a b c d e f g h\n")


def make_move(from_name, to_name, promotion="\0"):
    from_row, from_col = square(from_name)
    to_row, to_col = square(to_name)
    return engine.chess_make_move(from_row, from_col, to_row, to_col,
                                  promotion.encode("ascii"))


def legal_moves(from_name):
    row, col = square(from_name)
    destinations = (ctypes.c_int * 64)()
    count = engine.chess_get_legal_moves(row, col, destinations, 64)
    return [square_name(destinations[i]) for i in range(count)]


# ---------- The test ----------
def main():
    print("1. Starting a new game")
    engine.chess_new_game()

    board = get_board()
    print("Initial board:")
    print_board(board)

    player = engine.chess_get_current_player()
    print("Current player:", PLAYER_NAMES[player])
    print("Status:", STATUS_NAMES[engine.chess_get_status()])
    assert player == 0, "White should move first"

    print("\n2. Legal moves for the pawn on e2:", legal_moves("e2"))

    print("\n3. Making the legal move e2 -> e4")
    result = make_move("e2", "e4")
    print("Result:", RESULT_NAMES[result])
    assert result == 0, "e2-e4 should be legal"

    board_after_e4 = get_board()
    print("Board after e2-e4:")
    print_board(board_after_e4)
    assert board_after_e4 != board, "the board should have changed"
    print("Current player:", PLAYER_NAMES[engine.chess_get_current_player()])
    assert engine.chess_get_current_player() == 1, "it should be Black's turn"

    print("4. Attempting an illegal move: Black pawn e7 -> e3")
    result = make_move("e7", "e3")
    print("Result:", RESULT_NAMES[result])
    assert result != 0, "that move should be rejected"
    assert get_board() == board_after_e4, "the board must not change"
    assert engine.chess_get_current_player() == 1, "it must still be Black's turn"
    print("Board unchanged and it is still Black's turn. Good.")

    print("\n5. Attempting to move a White piece on Black's turn: d2 -> d4")
    result = make_move("d2", "d4")
    print("Result:", RESULT_NAMES[result])
    assert result == 4, "should be rejected as the wrong colour"
    assert get_board() == board_after_e4

    print("\nAll communication tests passed.")


if __name__ == "__main__":
    try:
        main()
    except OSError as error:
        print("Could not load the DLL:", error)
        print("Expected it at:", DLL_PATH)
        sys.exit(1)