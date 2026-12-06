"""
engine.py - a thin Python wrapper around chess_engine.dll.

This file is the ONLY place in the GUI that knows about ctypes. The rest of
the program calls methods such as engine.get_board() and never sees C types.
It contains no chess rules: every answer comes from the C engine.

The function signatures below come straight from chess_api.h and are the same
ones used in test_engine.py.
"""

import ctypes
import os
from pathlib import Path

# Values defined in chess_api.h.
WHITE = 0                 # CHESS_WHITE
BLACK = 1                 # CHESS_BLACK
BOARD_BUFFER_SIZE = 65    # CHESS_BOARD_BUFFER_SIZE: 64 squares + 1 end-of-string byte

# Every function the DLL must export. If one is missing, the DLL was built
# without chess_api.c (or is an old build) and we say so clearly.
REQUIRED_FUNCTIONS = (
    "chess_new_game",
    "chess_get_board",
    "chess_get_current_player",
    "chess_make_move",
    "chess_get_status",
    "chess_get_legal_moves",
    "chess_is_promotion_move",
)

# Python 3.8+ on Windows no longer searches PATH for the DLLs that your DLL
# depends on. A DLL built with -static-libgcc needs nothing extra, but if you
# ever get "could not find module ... (or one of its dependencies)", this
# tells Python where the MinGW runtime lives.
MINGW_BIN = Path(r"C:\msys64\ucrt64\bin")


class ChessEngine:
    """Loads chess_engine.dll and exposes the parts of the API the GUI uses."""

    def __init__(self, dll_path):
        dll_path = Path(dll_path)
        if not dll_path.is_file():
            raise FileNotFoundError(
                f"Could not find the chess engine DLL at:\n  {dll_path}\n"
                "Build it first (see the DLL build command) and keep it in the "
                "project folder, next to the 'gui' folder."
            )

        if os.name == "nt" and MINGW_BIN.is_dir():
            os.add_dll_directory(str(MINGW_BIN))

        # CDLL uses the "cdecl" calling convention, which is what the engine uses.
        self._dll = ctypes.CDLL(str(dll_path))
        self._declare_functions()

    def _declare_functions(self):
        """Tells ctypes the argument and return types of every API function."""
        missing = [name for name in REQUIRED_FUNCTIONS if not hasattr(self._dll, name)]
        if missing:
            raise RuntimeError(
                "chess_engine.dll is missing these functions: " + ", ".join(missing) +
                "\nIt was probably built without chess_api.c. Rebuild it and try again."
            )

        dll = self._dll

        dll.chess_new_game.argtypes = []
        dll.chess_new_game.restype = None

        dll.chess_get_board.argtypes = [ctypes.c_char_p, ctypes.c_int]
        dll.chess_get_board.restype = ctypes.c_int

        dll.chess_get_current_player.argtypes = []
        dll.chess_get_current_player.restype = ctypes.c_int

        dll.chess_make_move.argtypes = [ctypes.c_int, ctypes.c_int,
                                        ctypes.c_int, ctypes.c_int, ctypes.c_char]
        dll.chess_make_move.restype = ctypes.c_int

        dll.chess_get_status.argtypes = []
        dll.chess_get_status.restype = ctypes.c_int

        dll.chess_get_legal_moves.argtypes = [ctypes.c_int, ctypes.c_int,
                                              ctypes.POINTER(ctypes.c_int), ctypes.c_int]
        dll.chess_get_legal_moves.restype = ctypes.c_int

        dll.chess_is_promotion_move.argtypes = [ctypes.c_int, ctypes.c_int,
                                                ctypes.c_int, ctypes.c_int]
        dll.chess_is_promotion_move.restype = ctypes.c_int

    # ---------- Methods the GUI uses at this milestone ----------

    def new_game(self):
        """Starts a fresh game (starting position, White to move)."""
        self._dll.chess_new_game()

    def get_board(self):
        """
        Returns the board as a 64-character string, row by row, starting with
        rank 8. Index = row * 8 + col. Uppercase = White, lowercase = Black,
        '.' = empty square.
        """
        buffer = ctypes.create_string_buffer(BOARD_BUFFER_SIZE)
        if self._dll.chess_get_board(buffer, BOARD_BUFFER_SIZE) != 0:
            raise RuntimeError("chess_get_board failed")
        return buffer.value.decode("ascii")

    def get_current_player(self):
        """Returns WHITE (0) or BLACK (1): the player whose turn it is."""
        return self._dll.chess_get_current_player()