"""Writes the PS5 title icon (512x512 icon0.png) from the project's launcher icon.

Usage: python make_icon.py <source.png> <icon0.png>
The source is letterboxed on a dark background, keeping its aspect ratio.
"""
import sys

from PIL import Image

ICON_SIZE = 512
MARGIN = 24
BACKGROUND = (16, 16, 24, 255)


def make_icon(source_path: str, output_path: str) -> None:
    """Scales source_path into a square ICON_SIZE canvas and saves it as output_path."""
    source = Image.open(source_path).convert("RGBA")
    source.thumbnail((ICON_SIZE - 2 * MARGIN, ICON_SIZE - 2 * MARGIN), Image.LANCZOS)
    canvas = Image.new("RGBA", (ICON_SIZE, ICON_SIZE), BACKGROUND)
    offset = ((ICON_SIZE - source.width) // 2, (ICON_SIZE - source.height) // 2)
    canvas.alpha_composite(source, offset)
    canvas.convert("RGB").save(output_path)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(f"usage: {sys.argv[0]} <source.png> <icon0.png> (got {len(sys.argv) - 1} arguments)")
    make_icon(sys.argv[1], sys.argv[2])
