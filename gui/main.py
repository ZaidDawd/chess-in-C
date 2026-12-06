"""
main.py - the Pygame window for Chess in C.

Python only DRAWS things here. Every fact about the game (where the pieces
are, whose turn it is) is asked from the C engine through engine.py.

Run it from the project folder:   python gui/main.py
"""

import sys
from pathlib import Path

import pygame

from engine import ChessEngine, WHITE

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
BOARD_TOP = 70                                      # room for the turn indicator
PIECE_SIZE = 80                                     # a piece is a little smaller than its square
FPS = 60

# ---------- Colours (red, green, blue) ----------
COLOR_BACKGROUND = (38, 36, 33)
COLOR_LIGHT_SQUARE = (240, 217, 181)
COLOR_DARK_SQUARE = (181, 136, 99)
COLOR_TEXT = (230, 230, 230)
COLOR_WHITE_PIECE = (245, 245, 245)
COLOR_BLACK_PIECE = (40, 40, 40)

# The engine describes pieces with letters. These are the image files we expect
# in gui/assets/pieces/ for each letter (w = White, b = Black).
PIECE_FILES = {
    "K": "wK.png", "Q": "wQ.png", "R": "wR.png",
    "B": "wB.png", "N": "wN.png", "P": "wP.png",
    "k": "bK.png", "q": "bQ.png", "r": "bR.png",
    "b": "bB.png", "n": "bN.png", "p": "bP.png",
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


def draw_coordinates(screen, font):
    """Draws rank numbers (8 at the top down to 1) and file letters (a to h)."""
    for row in range(8):
        label = font.render(str(8 - row), True, COLOR_TEXT)
        center = (BOARD_LEFT // 2, BOARD_TOP + row * SQUARE_SIZE + SQUARE_SIZE // 2)
        screen.blit(label, label.get_rect(center=center))

    for col in range(8):
        label = font.render(chr(ord("a") + col), True, COLOR_TEXT)
        center = (BOARD_LEFT + col * SQUARE_SIZE + SQUARE_SIZE // 2,
                  BOARD_TOP + BOARD_PIXELS + 22)
        screen.blit(label, label.get_rect(center=center))


def draw_pieces(screen, board, piece_images):
    """
    Draws every piece described by the engine's 64-character board string.
    Character number (row * 8 + col) is the square in that row and column.
    """
    offset = (SQUARE_SIZE - PIECE_SIZE) // 2   # centre the piece inside its square

    for row in range(8):
        for col in range(8):
            symbol = board[row * 8 + col]
            if symbol == ".":
                continue                       # empty square
            x = BOARD_LEFT + col * SQUARE_SIZE + offset
            y = BOARD_TOP + row * SQUARE_SIZE + offset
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


# ---------- The program ----------

def main():
    # Load the engine first, so a missing or wrong DLL gives a clear message
    # in the console instead of an empty window.
    try:
        engine = ChessEngine(DLL_PATH)
    except (OSError, RuntimeError) as error:   # FileNotFoundError is a kind of OSError
        print("Could not start the chess engine:")
        print(error)
        sys.exit(1)

    engine.new_game()

    pygame.init()
    screen = pygame.display.set_mode((WINDOW_WIDTH, WINDOW_HEIGHT))
    pygame.display.set_caption("Chess in C")
    clock = pygame.time.Clock()

    # If these fonts are not installed, SysFont quietly falls back to a default.
    ui_font = pygame.font.SysFont("segoeui,arial,helvetica", 32)
    coordinate_font = pygame.font.SysFont("segoeui,arial,helvetica", 26)
    placeholder_font = pygame.font.Font(None, 56)

    piece_images = load_piece_images(placeholder_font)

    running = True
    while running:
        # Handle events. Without this loop the window would freeze and could not be closed.
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False

        # Ask the engine for the current position and turn. This is two tiny
        # calls per frame, so we don't need to keep our own copy of the game.
        board = engine.get_board()
        player = engine.get_current_player()

        screen.fill(COLOR_BACKGROUND)
        draw_board(screen)
        draw_coordinates(screen, coordinate_font)
        draw_pieces(screen, board, piece_images)
        draw_turn_indicator(screen, ui_font, player)

        pygame.display.flip()
        clock.tick(FPS)

    pygame.quit()


if __name__ == "__main__":
    main()