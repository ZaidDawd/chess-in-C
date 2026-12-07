"""
main.py - the Pygame window for Chess in C.

Python only DRAWS things and reads the mouse here. Every fact about the game
(where the pieces are, whose turn it is, which moves are legal, whether
someone is in check) is asked from the C engine through engine.py.

Run it from the project folder:   py -3.13 gui/main.py
"""

import sys
from pathlib import Path

import pygame

from engine import (
    ChessEngine, RESULT_NAMES,
    WHITE, BLACK,
    STATUS_CHECK, STATUS_CHECKMATE, STATUS_STALEMATE,
    MOVE_OK,
)

# ---------- Where things live ----------
GUI_DIR = Path(__file__).resolve().parent
PROJECT_DIR = GUI_DIR.parent
DLL_PATH = PROJECT_DIR / "chess_engine.dll"
PIECES_DIR = GUI_DIR / "assets" / "pieces"

# ---------- Layout (all sizes in pixels) ----------
WINDOW_WIDTH = 800
WINDOW_HEIGHT = 850
SQUARE_SIZE = 90
BOARD_PIXELS = SQUARE_SIZE * 8                      # 720
BOARD_LEFT = (WINDOW_WIDTH - BOARD_PIXELS) // 2     # 40: room for the rank numbers
BOARD_TOP = 70                                      # room for the status bar
PIECE_SIZE = 80                                     # a piece is a little smaller than its square
FPS = 60

# ---------- Colours (red, green, blue) ----------
COLOR_BACKGROUND = (38, 36, 33)
COLOR_LIGHT_SQUARE = (240, 217, 181)
COLOR_DARK_SQUARE = (181, 136, 99)
COLOR_TEXT = (230, 230, 230)
COLOR_CHECK_TEXT = (240, 120, 70)
COLOR_WHITE_PIECE = (245, 245, 245)
COLOR_BLACK_PIECE = (40, 40, 40)

# Highlight colours (red, green, blue, alpha). The alpha makes them see-through.
COLOR_SELECTED = (246, 246, 105, 150)    # the square of the selected piece
COLOR_MOVE_DOT = (20, 20, 20, 90)        # a legal move to an empty square
COLOR_CAPTURE = (220, 70, 70, 150)       # a legal move that captures a piece

# TEMPORARY: the promotion picker is a later milestone. Until then a pawn that
# reaches the last rank always becomes this piece ('q', 'r', 'b' or 'n').
PROMOTION_STOPGAP = "q"

# The engine describes pieces with letters. These are the image files we expect
# in gui/assets/pieces/ for each letter (w = White, b = Black).
PIECE_FILES = {
    "K": "Chess_klt60.png",
    "Q": "Chess_qlt60.png",
    "R": "Chess_rlt60.png",
    "B": "Chess_blt60.png",
    "N": "Chess_nlt60.png",
    "P": "Chess_plt60.png",

    "k": "Chess_kdt60.png",
    "q": "Chess_qdt60.png",
    "r": "Chess_rdt60.png",
    "b": "Chess_bdt60.png",
    "n": "Chess_ndt60.png",
    "p": "Chess_pdt60.png",
}


# ---------- Loading piece images ----------

def make_placeholder_piece(symbol, font):
    """
    Draws a simple stand-in piece (a disc with the piece letter on it) so the
    program still works before you have downloaded real piece images.
    """
    surface = pygame.Surface((PIECE_SIZE, PIECE_SIZE), pygame.SRCALPHA)
    is_white = symbol.isupper()

    fill = COLOR_WHITE_PIECE if is_white else COLOR_BLACK_PIECE
    edge = COLOR_BLACK_PIECE if is_white else COLOR_WHITE_PIECE

    center = (PIECE_SIZE // 2, PIECE_SIZE // 2)
    radius = PIECE_SIZE // 2 - 4
    pygame.draw.circle(surface, fill, center, radius)
    pygame.draw.circle(surface, edge, center, radius, 3)

    letter = font.render(symbol.upper(), True, edge)
    surface.blit(letter, letter.get_rect(center=center))
    return surface


def load_piece_images(placeholder_font):
    """
    Returns a dictionary {engine letter: Surface}. Any image that is missing
    (or cannot be read) is replaced by a placeholder, and the missing file
    names are listed in the console.
    """
    images = {}
    missing = []

    for symbol, filename in PIECE_FILES.items():
        path = PIECES_DIR / filename
        try:
            image = pygame.image.load(str(path)).convert_alpha()
            images[symbol] = pygame.transform.smoothscale(image, (PIECE_SIZE, PIECE_SIZE))
        except (FileNotFoundError, pygame.error):
            missing.append(filename)
            images[symbol] = make_placeholder_piece(symbol, placeholder_font)

    if missing:
        print(f"Note: {len(missing)} piece image(s) not found in {PIECES_DIR}")
        print("      Using simple placeholder pieces for: " + ", ".join(missing))

    return images


def make_highlight_surfaces():
    """Builds the three see-through square overlays once, so we can reuse them every frame."""
    selected = pygame.Surface((SQUARE_SIZE, SQUARE_SIZE), pygame.SRCALPHA)
    selected.fill(COLOR_SELECTED)

    capture = pygame.Surface((SQUARE_SIZE, SQUARE_SIZE), pygame.SRCALPHA)
    capture.fill(COLOR_CAPTURE)

    dot = pygame.Surface((SQUARE_SIZE, SQUARE_SIZE), pygame.SRCALPHA)
    pygame.draw.circle(dot, COLOR_MOVE_DOT, (SQUARE_SIZE // 2, SQUARE_SIZE // 2),
                       SQUARE_SIZE // 6)

    return {"selected": selected, "capture": capture, "dot": dot}


# ---------- Mouse handling ----------

class Selection:
    """
    What the player has picked: nothing, or one square plus the legal
    destinations the C engine reported for it.
    """

    def __init__(self):
        self.square = None          # (row, col) of the selected piece, or None
        self.destinations = []      # list of (row, col) from chess_get_legal_moves

    def select(self, square, destinations):
        self.square = square
        self.destinations = destinations

    def clear(self):
        self.square = None
        self.destinations = []



def flip_square(row, col, flipped):
    """Convert board coordinates to screen coordinates, or vice versa."""
    if flipped:
        return 7 - row, 7 - col
    return row, col


def square_at(position, flipped=False):
    """
    Convert a mouse position into the correct C engine board coordinates.
    """
    x, y = position
    screen_col = (x - BOARD_LEFT) // SQUARE_SIZE
    screen_row = (y - BOARD_TOP) // SQUARE_SIZE

    if 0 <= screen_row < 8 and 0 <= screen_col < 8:
        return flip_square(screen_row, screen_col, flipped)

    return None


def belongs_to(symbol, player):
    """
    Returns True if the engine's piece letter belongs to the player.
    This is not a chess rule, just how the engine labels pieces
    (see chess_api.h): uppercase = White, lowercase = Black, '.' = empty.
    """
    return symbol.isupper() if player == WHITE else symbol.islower()


def try_move(engine, selection, destination):
    """Sends the selected piece's move to the engine, then clears the selection."""
    from_row, from_col = selection.square
    to_row, to_col = destination

    # The engine tells us whether this move promotes a pawn. (The choice of piece
    # is a stopgap until the promotion picker exists.)
    promotion = "\0"
    if engine.is_promotion_move(from_row, from_col, to_row, to_col):
        promotion = PROMOTION_STOPGAP

    result = engine.make_move(from_row, from_col, to_row, to_col, promotion)
    if result != MOVE_OK:
        # The destination came from the engine's own list, so this should never
        # happen. If it does, say so instead of failing silently.
        print("The engine refused the move:", RESULT_NAMES.get(result, result))

    selection.clear()


def handle_click(engine, selection, square):
    """
    Reacts to a left click on a board square. There are only three cases:
      1. a highlighted destination        -> make that move
      2. one of the player's own pieces   -> select it (click it again to unselect)
      3. anything else                    -> do nothing
    """
    # After checkmate or stalemate the board is locked.
    if engine.get_status() in (STATUS_CHECKMATE, STATUS_STALEMATE):
        selection.clear()
        return

    board = engine.get_board()
    player = engine.get_current_player()
    row, col = square
    symbol = board[row * 8 + col]

    # Case 1: the click is on a legal destination of the selected piece.
    # (This is checked first, so clicking an enemy piece you can capture captures it.)
    if selection.square is not None and square in selection.destinations:
        try_move(engine, selection, square)
        return

    # Case 2: the click is on one of the current player's own pieces.
    if symbol != "." and belongs_to(symbol, player):
        if square == selection.square:
            selection.clear()
        else:
            # Ask the C engine where this piece may go. Python works out nothing itself.
            selection.select(square, engine.get_legal_moves(row, col))
        return

    # Case 3: an empty square, an opponent's piece, or an illegal destination.
    # Nothing happens, and any existing selection stays as it is.


# ---------- Drawing ----------

def draw_board(screen):
    """Draws the 64 squares. The top-left square (a8) is a light square."""
    for row in range(8):
        for col in range(8):
            is_light = (row + col) % 2 == 0
            color = COLOR_LIGHT_SQUARE if is_light else COLOR_DARK_SQUARE
            rect = pygame.Rect(BOARD_LEFT + col * SQUARE_SIZE,
                               BOARD_TOP + row * SQUARE_SIZE,
                               SQUARE_SIZE, SQUARE_SIZE)
            pygame.draw.rect(screen, color, rect)



def draw_highlights(screen, board, selection, highlights, flipped):
    """Draw selected squares and legal move indicators."""
    if selection.square is None:
        return

    row, col = selection.square
    screen_row, screen_col = flip_square(row, col, flipped)

    screen.blit(
        highlights["selected"],
        (BOARD_LEFT + screen_col * SQUARE_SIZE,
         BOARD_TOP + screen_row * SQUARE_SIZE)
    )

    for row, col in selection.destinations:
        screen_row, screen_col = flip_square(row, col, flipped)

        kind = "dot" if board[row * 8 + col] == "." else "capture"

        screen.blit(
            highlights[kind],
            (BOARD_LEFT + screen_col * SQUARE_SIZE,
             BOARD_TOP + screen_row * SQUARE_SIZE)
        )




def draw_coordinates(screen, font, flipped):
    """Draw rank and file labels according to the current orientation."""

    for screen_row in range(8):
        rank = screen_row + 1 if flipped else 8 - screen_row

        label = font.render(str(rank), True, COLOR_TEXT)
        center = (
            BOARD_LEFT // 2,
            BOARD_TOP + screen_row * SQUARE_SIZE + SQUARE_SIZE // 2
        )
        screen.blit(label, label.get_rect(center=center))

    for screen_col in range(8):
        file_index = 7 - screen_col if flipped else screen_col

        label = font.render(chr(ord("a") + file_index), True, COLOR_TEXT)
        center = (
            BOARD_LEFT + screen_col * SQUARE_SIZE + SQUARE_SIZE // 2,
            BOARD_TOP + BOARD_PIXELS + 22
        )
        screen.blit(label, label.get_rect(center=center))




def draw_pieces(screen, board, piece_images, flipped):
    """Draw pieces using the current board orientation."""
    offset = (SQUARE_SIZE - PIECE_SIZE) // 2

    for screen_row in range(8):
        for screen_col in range(8):

            row, col = flip_square(screen_row, screen_col, flipped)

            symbol = board[row * 8 + col]

            if symbol == ".":
                continue

            x = BOARD_LEFT + screen_col * SQUARE_SIZE + offset
            y = BOARD_TOP + screen_row * SQUARE_SIZE + offset

            screen.blit(piece_images[symbol], (x, y))



def draw_turn_indicator(screen, font, player):
    """Shows a small coloured disc and the text 'White to move' / 'Black to move'."""
    is_white = player == WHITE
    text = "White to move" if is_white else "Black to move"
    y = BOARD_TOP // 2

    disc_color = COLOR_WHITE_PIECE if is_white else COLOR_BLACK_PIECE
    disc_center = (BOARD_LEFT + 14, y)
    pygame.draw.circle(screen, disc_color, disc_center, 14)
    pygame.draw.circle(screen, COLOR_TEXT, disc_center, 14, 2)

    label = font.render(text, True, COLOR_TEXT)
    screen.blit(label, label.get_rect(midleft=(BOARD_LEFT + 40, y)))


def draw_status_bar(screen, font, player, status):
    """
    Draws the bar above the board, using the status the C engine reported:
      - game still running: whose turn it is, plus 'Check!' if the player to move is in check
      - checkmate or stalemate: the result instead of the turn
    """
    y = BOARD_TOP // 2

    if status == STATUS_CHECKMATE:
        # The status describes the player to move, who is the one checkmated.
        winner = "Black" if player == WHITE else "White"
        label = font.render(f"Checkmate! {winner} wins", True, COLOR_TEXT)
        screen.blit(label, label.get_rect(midleft=(BOARD_LEFT, y)))
    elif status == STATUS_STALEMATE:
        label = font.render("Stalemate - the game is a draw", True, COLOR_TEXT)
        screen.blit(label, label.get_rect(midleft=(BOARD_LEFT, y)))
    else:
        draw_turn_indicator(screen, font, player)
        if status == STATUS_CHECK:
            label = font.render("Check!", True, COLOR_CHECK_TEXT)
            screen.blit(label, label.get_rect(midright=(BOARD_LEFT + BOARD_PIXELS, y)))


# ---------- The program ----------


# ---------- The program ----------

def main():
    # Load the engine first, so a missing or wrong DLL gives a clear message
    # in the console instead of an empty window.
    try:
        engine = ChessEngine(DLL_PATH)
    except (OSError, RuntimeError) as error:
        print("Could not start the chess engine:")
        print(error)
        sys.exit(1)

    engine.new_game()

    pygame.init()
    screen = pygame.display.set_mode((WINDOW_WIDTH, WINDOW_HEIGHT))
    pygame.display.set_caption("Chess in C")
    clock = pygame.time.Clock()

    # Fonts
    ui_font = pygame.font.SysFont("segoeui,arial,helvetica", 32)
    coordinate_font = pygame.font.SysFont("segoeui,arial,helvetica", 26)
    placeholder_font = pygame.font.Font(None, 56)

    piece_images = load_piece_images(placeholder_font)
    highlights = make_highlight_surfaces()
    selection = Selection()

    running = True
    while running:

        # Get the current player to determine board orientation.
        flipped = engine.get_current_player() == BLACK

        # Handle events.
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False

            elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
                square = square_at(event.pos, flipped)

                if square is not None:
                    handle_click(engine, selection, square)

        # Get the current game state.
        board = engine.get_board()
        player = engine.get_current_player()
        status = engine.get_status()

        # Update orientation in case the player changed after a move.
        flipped = player == BLACK

        # Draw everything.
        screen.fill(COLOR_BACKGROUND)
        draw_board(screen)
        draw_highlights(screen, board, selection, highlights, flipped)
        draw_coordinates(screen, coordinate_font, flipped)
        draw_pieces(screen, board, piece_images, flipped)
        draw_status_bar(screen, ui_font, player, status)

        pygame.display.flip()
        clock.tick(FPS)

    pygame.quit()


if __name__ == "__main__":
    main()