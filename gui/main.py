"""
main.py - the Pygame window for Chess in C.

Python only DRAWS things and reads the mouse here. Every fact about the game
(where the pieces are, whose turn it is, which moves are legal, whether
someone is in check) is asked from the C engine through engine.py.

Run it from the project folder:   py -3.13 gui/main.py
"""

import math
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
SQUARE_SIZE = 88
BOARD_PIXELS = SQUARE_SIZE * 8                      # 704
PIECE_SIZE = 80                                     # a piece is a little smaller than its square
CAPTURED_ICON_SIZE = 36                             # size of a piece in the captured lists

WINDOW_MARGIN = 32
WINDOW_WIDTH = 1120
WINDOW_HEIGHT = 800
BOARD_LEFT = WINDOW_MARGIN
BOARD_TOP = (WINDOW_HEIGHT - BOARD_PIXELS) // 2     # the board is centred vertically

# The sidebar sits to the right of the board and is exactly as tall as the board.
SIDEBAR_LEFT = BOARD_LEFT + BOARD_PIXELS + WINDOW_MARGIN
SIDEBAR_WIDTH = WINDOW_WIDTH - SIDEBAR_LEFT - WINDOW_MARGIN
CARD_GAP = 14
CARD_PADDING = 18
PLAYER_CARD_HEIGHT = 240
STATUS_CARD_HEIGHT = 130
BUTTON_HEIGHT = 52

# Sidebar, top to bottom: opponent card, status card, player-to-move card, button.
TOP_CARD_RECT = pygame.Rect(SIDEBAR_LEFT, BOARD_TOP, SIDEBAR_WIDTH, PLAYER_CARD_HEIGHT)
STATUS_CARD_RECT = pygame.Rect(SIDEBAR_LEFT, TOP_CARD_RECT.bottom + CARD_GAP,
                               SIDEBAR_WIDTH, STATUS_CARD_HEIGHT)
BOTTOM_CARD_RECT = pygame.Rect(SIDEBAR_LEFT, STATUS_CARD_RECT.bottom + CARD_GAP,
                               SIDEBAR_WIDTH, PLAYER_CARD_HEIGHT)
BUTTON_RECT = pygame.Rect(SIDEBAR_LEFT, BOTTOM_CARD_RECT.bottom + CARD_GAP,
                          SIDEBAR_WIDTH, BUTTON_HEIGHT)

CAPTURED_PER_ROW = 7
CAPTURED_STEP = CAPTURED_ICON_SIZE + 4              # distance between captured icons

DRAG_THRESHOLD = 6          # pixels the mouse must move before a press counts as a drag
FPS = 60

# ---------- Colours (red, green, blue) ----------
COLOR_BACKGROUND = (24, 26, 31)
COLOR_BOARD_FRAME = (14, 15, 19)
COLOR_LIGHT_SQUARE = (222, 227, 230)
COLOR_DARK_SQUARE = (140, 162, 173)
COLOR_CARD = (35, 38, 46)
COLOR_DIVIDER = (52, 56, 66)
COLOR_TEXT = (236, 238, 243)
COLOR_TEXT_DIM = (146, 153, 166)
COLOR_ACCENT = (110, 168, 76)
COLOR_ACCENT_HOVER = (128, 188, 92)
COLOR_BUTTON_TEXT = (16, 24, 12)
COLOR_WARNING = (240, 128, 74)
COLOR_GOLD = (240, 196, 80)
COLOR_WHITE_PIECE = (245, 245, 245)
COLOR_BLACK_PIECE = (40, 40, 40)

# Highlight colours (red, green, blue, alpha). The alpha makes them see-through.
COLOR_SELECTED = (255, 214, 79, 125)     # the square of the selected piece
COLOR_MOVE_DOT = (24, 40, 52, 85)        # a legal move to an empty square
COLOR_CAPTURE = (214, 69, 65, 190)       # a legal move that captures a piece (ring)
COLOR_CHECK = (231, 76, 60)              # glow behind a king that is in check
COLOR_HOVER = (255, 255, 255)            # outline of the square a dragged piece is over

# TEMPORARY: the promotion picker is a later milestone. Until then a pawn that
# reaches the last rank always becomes this piece ('q', 'r', 'b' or 'n').
PROMOTION_STOPGAP = "q"

# Captured pieces are listed from most to least valuable.
CAPTURE_ORDER = {"q": 0, "r": 1, "b": 2, "n": 3, "p": 4}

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


# ---------- Loading piece images and building highlights ----------

def make_placeholder_piece(symbol, size):
    """
    Draws a simple stand-in piece (a disc with the piece letter on it) so the
    program still works before you have downloaded real piece images.
    """
    surface = pygame.Surface((size, size), pygame.SRCALPHA)
    is_white = symbol.isupper()

    fill = COLOR_WHITE_PIECE if is_white else COLOR_BLACK_PIECE
    edge = COLOR_BLACK_PIECE if is_white else COLOR_WHITE_PIECE

    center = (size // 2, size // 2)
    radius = size // 2 - 4
    pygame.draw.circle(surface, fill, center, radius)
    pygame.draw.circle(surface, edge, center, radius, max(2, size // 28))

    font = pygame.font.Font(None, size * 7 // 10)
    letter = font.render(symbol.upper(), True, edge)
    surface.blit(letter, letter.get_rect(center=center))
    return surface


def load_piece_images(size, report_missing=True):
    """
    Returns a dictionary {engine letter: Surface} with every piece scaled to
    size x size pixels. Any image that is missing (or cannot be read) is
    replaced by a placeholder, and the missing file names are listed in the
    console.
    """
    images = {}
    missing = []

    for symbol, filename in PIECE_FILES.items():
        path = PIECES_DIR / filename
        try:
            image = pygame.image.load(str(path)).convert_alpha()
            images[symbol] = pygame.transform.smoothscale(image, (size, size))
        except (FileNotFoundError, pygame.error):
            missing.append(filename)
            images[symbol] = make_placeholder_piece(symbol, size)

    if missing and report_missing:
        print(f"Note: {len(missing)} piece image(s) not found in {PIECES_DIR}")
        print("      Using simple placeholder pieces for: " + ", ".join(missing))

    return images


def make_highlight_surfaces():
    """Builds the see-through square overlays once, so we can reuse them every frame."""
    size = SQUARE_SIZE
    center = (size // 2, size // 2)

    selected = pygame.Surface((size, size), pygame.SRCALPHA)
    selected.fill(COLOR_SELECTED)

    # A legal move to an empty square: a small dot.
    dot = pygame.Surface((size, size), pygame.SRCALPHA)
    pygame.draw.circle(dot, COLOR_MOVE_DOT, center, size // 6)

    # A legal capture: a ring around the piece that can be taken.
    capture = pygame.Surface((size, size), pygame.SRCALPHA)
    pygame.draw.circle(capture, COLOR_CAPTURE, center, size // 2 - 3, 7)

    # A king in check: a red glow that fades towards the edges of the square.
    # We draw big circles first and smaller, more opaque ones on top.
    check = pygame.Surface((size, size), pygame.SRCALPHA)
    radius = size // 2
    for r in range(radius, 0, -1):
        alpha = int(235 * (1 - r / radius) ** 0.8)
        pygame.draw.circle(check, (*COLOR_CHECK, alpha), center, r)

    # The square a dragged piece is hovering over (only legal destinations get it).
    hover = pygame.Surface((size, size), pygame.SRCALPHA)
    hover.fill((*COLOR_HOVER, 45))
    pygame.draw.rect(hover, (*COLOR_HOVER, 200), hover.get_rect(), 4)

    return {"selected": selected, "dot": dot, "capture": capture,
            "check": check, "hover": hover}


def load_fonts():
    """Creates the fonts used by the interface. Missing fonts fall back to a default."""
    names = "segoeui,arial,helvetica"
    return {
        "heading": pygame.font.SysFont(names, 28, bold=True),
        "body": pygame.font.SysFont(names, 20),
        "small": pygame.font.SysFont(names, 15, bold=True),
        "coordinate": pygame.font.SysFont(names, 17, bold=True),
        "button": pygame.font.SysFont(names, 22, bold=True),
    }


# ---------- Interface state ----------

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


class DragState:
    """
    A piece that has been picked up with the mouse button held down.

    A press on a piece starts a drag, but it only counts as a real drag once
    the mouse has moved a few pixels. Until then it is still a plain click.
    """

    def __init__(self):
        self.reset()

    def reset(self):
        self.symbol = None          # engine letter of the piece being held
        self.origin = None          # (row, col) it was picked up from
        self.start_position = (0, 0)    # mouse position when the button went down
        self.position = (0, 0)          # current mouse position
        self.moving = False         # True once the mouse has moved far enough
        self.was_selected = False   # the piece was already selected before this press

    @property
    def active(self):
        """True while the mouse button is held down on a piece."""
        return self.origin is not None

    def start(self, symbol, origin, position, was_selected):
        self.symbol = symbol
        self.origin = origin
        self.start_position = position
        self.position = position
        self.moving = False
        self.was_selected = was_selected

    def move_to(self, position):
        """Follows the mouse. Ignored when nothing is being held."""
        if not self.active:
            return
        self.position = position
        distance = math.hypot(position[0] - self.start_position[0],
                              position[1] - self.start_position[1])
        if distance > DRAG_THRESHOLD:
            self.moving = True


class CapturedPieces:
    """
    Which pieces each player has captured.

    The C engine does not report captures, so we work them out by comparing the
    board before and after every successful move.
    """

    def __init__(self):
        self.by_player = {WHITE: [], BLACK: []}   # letters of the pieces each player has taken

    def clear(self):
        self.by_player = {WHITE: [], BLACK: []}

    def record(self, board_before, board_after, mover):
        """
        A move can only remove the OPPONENT's pieces, so any opponent letter that
        appears fewer times after the move was captured. Counting like this also
        handles en passant (the captured pawn is not on the destination square)
        and a capture that promotes the capturing pawn.
        """
        for letter in set(board_before) - {"."}:
            if belongs_to(letter, mover):
                continue
            lost = board_before.count(letter) - board_after.count(letter)
            if lost > 0:
                self.by_player[mover].extend([letter] * lost)

        self.by_player[mover].sort(key=lambda letter: CAPTURE_ORDER[letter.lower()])


class Button:
    """A rounded rectangle with a label that lights up under the mouse."""

    def __init__(self, rect, text):
        self.rect = rect
        self.text = text

    def contains(self, position):
        return self.rect.collidepoint(position)

    def draw(self, screen, font, mouse_position):
        color = COLOR_ACCENT_HOVER if self.contains(mouse_position) else COLOR_ACCENT
        pygame.draw.rect(screen, color, self.rect, border_radius=12)
        draw_text(screen, font, self.text, COLOR_BUTTON_TEXT, center=self.rect.center)


# ---------- Board orientation and mouse handling ----------

def flip_square(row, col, flipped):
    """Convert board coordinates to screen coordinates, or vice versa."""
    if flipped:
        return 7 - row, 7 - col
    return row, col


def is_flipped(engine):
    """The board is shown from the point of view of the player whose turn it is."""
    return engine.get_current_player() == BLACK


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


def square_topleft(row, col, flipped):
    """The pixel position of the top-left corner of an engine square on screen."""
    screen_row, screen_col = flip_square(row, col, flipped)
    return (BOARD_LEFT + screen_col * SQUARE_SIZE,
            BOARD_TOP + screen_row * SQUARE_SIZE)


def belongs_to(symbol, player):
    """
    Returns True if the engine's piece letter belongs to the player.
    This is not a chess rule, just how the engine labels pieces
    (see chess_api.h): uppercase = White, lowercase = Black, '.' = empty.
    """
    return symbol.isupper() if player == WHITE else symbol.islower()


def try_move(engine, selection, destination, captured):
    """
    Sends the selected piece's move to the engine and clears the selection.
    Used by both click-to-move and drag-and-drop. If the move succeeds, the
    captures it caused are recorded.
    """
    from_row, from_col = selection.square
    to_row, to_col = destination

    # The engine tells us whether this move promotes a pawn. (The choice of piece
    # is a stopgap until the promotion picker exists.)
    promotion = "\0"
    if engine.is_promotion_move(from_row, from_col, to_row, to_col):
        promotion = PROMOTION_STOPGAP

    board_before = engine.get_board()
    mover = engine.get_current_player()

    result = engine.make_move(from_row, from_col, to_row, to_col, promotion)
    if result == MOVE_OK:
        captured.record(board_before, engine.get_board(), mover)
    else:
        # The destination came from the engine's own list, so this should never
        # happen. If it does, say so instead of failing silently.
        print("The engine refused the move:", RESULT_NAMES.get(result, result))

    selection.clear()


def handle_click(engine, selection, captured, drag, square, position):
    """
    Reacts to the left mouse button going DOWN on a board square.
    There are only three cases:
      1. a highlighted destination        -> make that move (click-to-move)
      2. one of the player's own pieces   -> select it and pick it up, ready to be dragged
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
        try_move(engine, selection, square, captured)
        return

    # Case 2: the click is on one of the current player's own pieces.
    if symbol != "." and belongs_to(symbol, player):
        was_selected = square == selection.square
        if not was_selected:
            # Ask the C engine where this piece may go. Python works out nothing itself.
            selection.select(square, engine.get_legal_moves(row, col))
        drag.start(symbol, square, position, was_selected)
        return

    # Case 3: an empty square, an opponent's piece, or an illegal destination.
    # Nothing happens, and any existing selection stays as it is.


def handle_release(engine, selection, captured, drag, square, position):
    """
    Reacts to the left mouse button going UP. This ends either a plain click or
    a drag, whichever the press turned out to be.
    """
    if not drag.active:
        return

    drag.move_to(position)      # in case the mouse jumped without a motion event
    origin = drag.origin
    moved = drag.moving
    was_selected = drag.was_selected
    drag.reset()

    if not moved:
        # A plain click on the piece. Clicking an already selected piece unselects it.
        if was_selected:
            selection.clear()
        return

    # A drag: released over a legal destination -> make the move.
    if square is not None and square != origin and square in selection.destinations:
        try_move(engine, selection, square, captured)

    # Otherwise (an illegal square, the starting square, or outside the board) the
    # piece simply goes back to where it was, and it stays selected.


def restart_game(engine, selection, captured, drag):
    """Starts a new game in the engine and clears everything the interface remembers."""
    engine.new_game()
    selection.clear()
    captured.clear()
    drag.reset()


# ---------- Drawing: text helpers ----------

def draw_text(screen, font, text, color, **anchor):
    """
    Draws text. The keyword argument says where, for example midleft=(x, y)
    or center=(x, y). Returns the rectangle the text covers.
    """
    label = font.render(text, True, color)
    rect = label.get_rect(**anchor)
    screen.blit(label, rect)
    return rect


def draw_tag(screen, font, text, color, **anchor):
    """Draws a small rounded 'pill' with text inside, positioned by the anchor."""
    label = font.render(text, True, COLOR_BUTTON_TEXT)
    pill = pygame.Rect(0, 0, label.get_width() + 20, label.get_height() + 10)
    for name, value in anchor.items():
        setattr(pill, name, value)
    pygame.draw.rect(screen, color, pill, border_radius=pill.height // 2)
    screen.blit(label, label.get_rect(center=pill.center))


# ---------- Drawing: the board ----------

def draw_board(screen):
    """Draws a frame and the 64 squares. The top-left square on screen is a light square."""
    frame = pygame.Rect(BOARD_LEFT, BOARD_TOP, BOARD_PIXELS, BOARD_PIXELS).inflate(16, 16)
    pygame.draw.rect(screen, COLOR_BOARD_FRAME, frame, border_radius=12)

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
    screen.blit(highlights["selected"], square_topleft(row, col, flipped))

    for row, col in selection.destinations:
        # A destination that holds a piece is a capture; an empty one gets a dot.
        kind = "dot" if board[row * 8 + col] == "." else "capture"
        screen.blit(highlights[kind], square_topleft(row, col, flipped))


def draw_check_highlight(screen, board, player, status, highlights, flipped):
    """Puts a red glow behind the king of the player to move when the engine says it is in check."""
    if status not in (STATUS_CHECK, STATUS_CHECKMATE):
        return

    king = "K" if player == WHITE else "k"
    index = board.find(king)            # where the engine has put that king
    if index < 0:
        return

    row, col = divmod(index, 8)
    screen.blit(highlights["check"], square_topleft(row, col, flipped))


def draw_drag_target(screen, drag, selection, highlights, flipped):
    """While dragging, outlines the square under the mouse if the piece may legally go there."""
    if not drag.moving:
        return

    hovered = square_at(drag.position, flipped)
    if hovered is not None and hovered in selection.destinations:
        screen.blit(highlights["hover"], square_topleft(hovered[0], hovered[1], flipped))


def draw_coordinates(screen, font, flipped):
    """Draw rank and file labels inside the board edge, according to the current orientation."""

    # Rank numbers run down the left edge.
    for screen_row in range(8):
        rank = screen_row + 1 if flipped else 8 - screen_row
        is_light = screen_row % 2 == 0                      # the left-edge square is in column 0
        color = COLOR_DARK_SQUARE if is_light else COLOR_LIGHT_SQUARE
        draw_text(screen, font, str(rank), color,
                  topleft=(BOARD_LEFT + 6, BOARD_TOP + screen_row * SQUARE_SIZE + 4))

    # File letters run along the bottom edge.
    for screen_col in range(8):
        file_index = 7 - screen_col if flipped else screen_col
        is_light = (7 + screen_col) % 2 == 0                # the bottom-edge square is in row 7
        color = COLOR_DARK_SQUARE if is_light else COLOR_LIGHT_SQUARE
        draw_text(screen, font, chr(ord("a") + file_index), color,
                  bottomright=(BOARD_LEFT + (screen_col + 1) * SQUARE_SIZE - 6,
                               BOARD_TOP + BOARD_PIXELS - 3))


def draw_pieces(screen, board, piece_images, flipped, hidden_square=None):
    """
    Draw pieces using the current board orientation. A piece that is being
    dragged (hidden_square) is skipped here and drawn at the mouse instead.
    """
    offset = (SQUARE_SIZE - PIECE_SIZE) // 2

    for screen_row in range(8):
        for screen_col in range(8):

            row, col = flip_square(screen_row, screen_col, flipped)

            if (row, col) == hidden_square:
                continue

            symbol = board[row * 8 + col]

            if symbol == ".":
                continue

            x = BOARD_LEFT + screen_col * SQUARE_SIZE + offset
            y = BOARD_TOP + screen_row * SQUARE_SIZE + offset

            screen.blit(piece_images[symbol], (x, y))


def draw_dragged_piece(screen, drag, piece_images):
    """Draws the piece being dragged, centred on the mouse and above everything else."""
    if not drag.moving:
        return

    image = piece_images[drag.symbol]
    screen.blit(image, image.get_rect(center=drag.position))


# ---------- Drawing: the sidebar ----------

def draw_player_card(screen, fonts, rect, player, is_active, captured_letters, small_images):
    """One player's card: name, a 'to move' tag, and the pieces they have captured."""
    pygame.draw.rect(screen, COLOR_CARD, rect, border_radius=14)
    if is_active:
        pygame.draw.rect(screen, COLOR_ACCENT, rect, width=2, border_radius=14)

    left = rect.x + CARD_PADDING
    header_y = rect.y + 36

    # Header: a disc in the player's colour, their name, and a tag if it is their move.
    disc_color = COLOR_WHITE_PIECE if player == WHITE else COLOR_BLACK_PIECE
    pygame.draw.circle(screen, disc_color, (left + 14, header_y), 14)
    pygame.draw.circle(screen, COLOR_TEXT_DIM, (left + 14, header_y), 14, 2)
    draw_text(screen, fonts["heading"], "White" if player == WHITE else "Black",
              COLOR_TEXT, midleft=(left + 40, header_y))
    if is_active:
        draw_tag(screen, fonts["small"], "TO MOVE", COLOR_ACCENT,
                 midright=(rect.right - CARD_PADDING, header_y))

    # Divider and the captured pieces.
    pygame.draw.line(screen, COLOR_DIVIDER, (left, rect.y + 68),
                     (rect.right - CARD_PADDING, rect.y + 68), 1)
    draw_text(screen, fonts["small"], f"CAPTURED  ({len(captured_letters)})",
              COLOR_TEXT_DIM, topleft=(left, rect.y + 82))

    grid_top = rect.y + 110
    if not captured_letters:
        draw_text(screen, fonts["body"], "No captures yet", COLOR_TEXT_DIM,
                  topleft=(left, grid_top + 6))
        return

    for index, letter in enumerate(captured_letters):
        x = left + (index % CAPTURED_PER_ROW) * CAPTURED_STEP
        y = grid_top + (index // CAPTURED_PER_ROW) * CAPTURED_STEP
        screen.blit(small_images[letter], (x, y))


def draw_status_card(screen, fonts, rect, player, status):
    """
    The middle card, using the status the C engine reported:
      - game running: whose turn it is (and a warning if they are in check)
      - checkmate or stalemate: the result
    """
    pygame.draw.rect(screen, COLOR_CARD, rect, border_radius=14)
    left = rect.x + CARD_PADDING
    name = "White" if player == WHITE else "Black"

    if status == STATUS_CHECKMATE:
        # The status describes the player to move, who is the one checkmated.
        winner = "Black" if player == WHITE else "White"
        draw_text(screen, fonts["heading"], "Checkmate", COLOR_GOLD, midleft=(left, rect.y + 46))
        draw_text(screen, fonts["body"], f"{winner} wins the game", COLOR_TEXT,
                  midleft=(left, rect.y + 90))
        return

    if status == STATUS_STALEMATE:
        draw_text(screen, fonts["heading"], "Stalemate", COLOR_GOLD, midleft=(left, rect.y + 46))
        draw_text(screen, fonts["body"], "The game is a draw", COLOR_TEXT,
                  midleft=(left, rect.y + 90))
        return

    disc_color = COLOR_WHITE_PIECE if player == WHITE else COLOR_BLACK_PIECE
    pygame.draw.circle(screen, disc_color, (left + 16, rect.y + 46), 16)
    pygame.draw.circle(screen, COLOR_TEXT_DIM, (left + 16, rect.y + 46), 16, 2)
    draw_text(screen, fonts["heading"], f"{name} to move", COLOR_TEXT,
              midleft=(left + 44, rect.y + 46))

    if status == STATUS_CHECK:
        draw_text(screen, fonts["body"], "Check! King under attack",
                  COLOR_WARNING, midleft=(left, rect.y + 90))
    else:
        draw_text(screen, fonts["body"], "Click or drag to move",
                  COLOR_TEXT_DIM, midleft=(left, rect.y + 90))


def draw_sidebar(screen, fonts, small_images, captured, player, status, flipped,
                 restart_button, mouse_position):
    """
    Draws the sidebar. It follows the board: the player whose side is at the
    bottom of the board has the bottom card, and the opponent has the top card.
    """
    bottom_player = BLACK if flipped else WHITE
    top_player = WHITE if flipped else BLACK
    game_over = status in (STATUS_CHECKMATE, STATUS_STALEMATE)

    draw_player_card(screen, fonts, TOP_CARD_RECT, top_player,
                     not game_over and top_player == player,
                     captured.by_player[top_player], small_images)
    draw_status_card(screen, fonts, STATUS_CARD_RECT, player, status)
    draw_player_card(screen, fonts, BOTTOM_CARD_RECT, bottom_player,
                     not game_over and bottom_player == player,
                     captured.by_player[bottom_player], small_images)
    restart_button.draw(screen, fonts["button"], mouse_position)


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

    fonts = load_fonts()
    piece_images = load_piece_images(PIECE_SIZE)
    small_images = load_piece_images(CAPTURED_ICON_SIZE, report_missing=False)
    highlights = make_highlight_surfaces()

    selection = Selection()
    captured = CapturedPieces()
    drag = DragState()
    restart_button = Button(BUTTON_RECT, "Restart Game")

    running = True
    while running:

        # Handle events. The board orientation is asked again for every event,
        # because an earlier event in the same frame may have made a move.
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False

            elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
                if restart_button.contains(event.pos):
                    restart_game(engine, selection, captured, drag)
                else:
                    square = square_at(event.pos, is_flipped(engine))
                    if square is not None:
                        handle_click(engine, selection, captured, drag, square, event.pos)

            elif event.type == pygame.MOUSEMOTION:
                drag.move_to(event.pos)

            elif event.type == pygame.MOUSEBUTTONUP and event.button == 1:
                square = square_at(event.pos, is_flipped(engine))
                handle_release(engine, selection, captured, drag, square, event.pos)

        # Get the current game state.
        board = engine.get_board()
        player = engine.get_current_player()
        status = engine.get_status()

        # Update orientation in case the player changed after a move.
        flipped = player == BLACK
        hidden_square = drag.origin if drag.moving else None

        # Draw everything, back to front.
        screen.fill(COLOR_BACKGROUND)
        draw_board(screen)
        draw_highlights(screen, board, selection, highlights, flipped)
        draw_check_highlight(screen, board, player, status, highlights, flipped)
        draw_drag_target(screen, drag, selection, highlights, flipped)
        draw_coordinates(screen, fonts["coordinate"], flipped)
        draw_pieces(screen, board, piece_images, flipped, hidden_square)
        draw_dragged_piece(screen, drag, piece_images)
        draw_sidebar(screen, fonts, small_images, captured, player, status, flipped,
                     restart_button, pygame.mouse.get_pos())

        pygame.display.flip()
        clock.tick(FPS)

    pygame.quit()


if __name__ == "__main__":
    main()