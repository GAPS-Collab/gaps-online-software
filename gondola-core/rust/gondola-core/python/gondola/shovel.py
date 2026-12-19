"""Browse a GAPS Caraspace file in the terminal."""

import argparse
from pathlib import Path

from .gondola_core import _run_gaps_shovel


def main():
    """Run the Rust viewer for the input file."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path, help="GAPS Caraspace file to browse")
    args = parser.parse_args()
    try:
        _run_gaps_shovel(args.file)
    except OSError as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
