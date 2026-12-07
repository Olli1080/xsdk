"""Writes the pictures a title put into its log (tests/log_image.c) as PNG files.

    python tools/log_image.py <log> [--out <folder>]

The log may be the title's own or the network log, with or without the receiver's times. Prints a line for each picture:
its file, or what is missing of it. Exits with 1 if one could not be written."""
from __future__ import annotations

import argparse
import base64
import binascii
import pathlib
import re
import struct
import sys
import zlib

TIME = re.compile(r"^\[\d\d:\d\d:\d\d\.\d{3}\] ")


def pictures(lines):
    """(name, width, height, data, crc) for each picture; crc is None for one that has no end."""
    current = None
    for line in lines:
        text = TIME.sub("", line.rstrip("\r\n"))
        words = text.split()
        if text.startswith("image: ") and len(words) == 4:
            if current:
                yield (*current, None)
            current = [words[1], int(words[2]), int(words[3]), bytearray()]
        elif current and text.startswith("image-data: ") and len(words) == 2:
            try:
                current[3] += base64.b64decode(words[1], validate=True)
            except binascii.Error:
                pass  # the checksum tells
        elif current and text.startswith("image-end: ") and len(words) == 3:
            yield (*current, int(words[2], 16))
            current = None
    if current:
        yield (*current, None)


def rgb_rows(width, height, data):
    """The picture's rows of red, green, blue bytes from its runs, or None if they don't fill it."""
    pixels = bytearray()
    for at in range(0, len(data) - len(data) % 5, 5):
        pixels += bytes(data[at + 2:at + 5]) * (data[at] << 8 | data[at + 1])
    if len(pixels) != width * height * 3:
        return None
    return [bytes(pixels[y * width * 3:(y + 1) * width * 3]) for y in range(height)]


def png(width, height, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)  # 8 bits a channel, RGB
    body = zlib.compress(b"".join(b"\0" + row for row in rows))  # each row unfiltered
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", body) + chunk(b"IEND", b"")


def write_pictures(log, folder):
    """Writes the log's pictures into folder; returns the files and what went wrong."""
    written, failed, taken = [], [], {}
    with open(log, encoding="utf-8", errors="replace") as fh:
        for name, width, height, data, crc in pictures(fh):
            safe = re.sub(r"[^A-Za-z0-9_-]", "_", name)
            taken[safe] = taken.get(safe, 0) + 1
            if taken[safe] > 1:
                safe = f"{safe}-{taken[safe]}"
            if crc is None or zlib.crc32(data) != crc:
                failed.append(f"{safe}: lines are missing")
                continue
            rows = rgb_rows(width, height, data)
            if rows is None:
                failed.append(f"{safe}: does not fill {width}x{height}")
                continue
            folder.mkdir(parents=True, exist_ok=True)
            path = folder / f"{pathlib.Path(log).stem}-{safe}.png"
            path.write_bytes(png(width, height, rows))
            written.append(path)
    return written, failed


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("log")
    parser.add_argument("--out", type=pathlib.Path, help="folder for the PNGs; the log's own when left out")
    args = parser.parse_args(argv)
    written, failed = write_pictures(args.log, args.out or pathlib.Path(args.log).parent)
    for path in written:
        print(path)
    for problem in failed:
        print(problem)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
