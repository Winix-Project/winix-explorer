#!/usr/bin/env python3
"""Generate sparse PDF and MP4 fixtures for the SMB preview test."""

from pathlib import Path
import argparse
import struct
import subprocess

GIB = 1024**3


def make_pdf(path, padding):
    stream = b"0 1 0 rg\n20 20 120 90 re f\n"
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] /Contents 4 0 R >>",
        f"<< /Length {len(stream)} >>\nstream\n".encode() + stream + b"endstream",
    ]
    with path.open("wb") as file:
        file.write(b"%PDF-1.4\n")
        offsets = []
        for index, data in enumerate(objects, 1):
            offsets.append(file.tell())
            file.write(f"{index} 0 obj\n".encode() + data + b"\nendobj\n")
        offsets.append(file.tell())
        file.write(f"5 0 obj\n<< /Length {padding} >>\nstream\n".encode())
        file.seek(padding, 1)
        file.write(b"\nendstream\nendobj\n")
        xref = file.tell()
        file.write(b"xref\n0 6\n0000000000 65535 f \n")
        for offset in offsets:
            file.write(f"{offset:010d} 00000 n \n".encode())
        file.write(f"trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n".encode())


def make_videos(root):
    small_path = root / "short.mp4"
    subprocess.run([
        "ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "lavfi",
        "-i", "testsrc2=size=320x180:rate=12", "-t", "4",
        "-c:v", "libx264", "-pix_fmt", "yuv420p", str(small_path),
    ], check=True)
    video = small_path.read_bytes()
    position = 0
    while position < len(video):
        size, kind = struct.unpack_from(">I4s", video, position)
        if kind == b"moov" and position + size == len(video):
            break
        if size < 8:
            raise ValueError("Unexpected MP4 atom size")
        position += size
    else:
        raise ValueError("Expected a final MP4 moov atom")
    for name, size in (("large.mp4", GIB), ("oversized.mp4", GIB + 1), ("maximum.mp4", 8 * GIB)):
        with (root / name).open("wb") as file:
            file.write(video[:position])
            padding = size - len(video)
            header = (struct.pack(">I4s", padding, b"free") if padding < 2**32
                      else struct.pack(">I4sQ", 1, b"free", padding))
            file.write(header)
            file.seek(padding - len(header), 1)
            file.write(video[position:])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    root = args.directory
    root.mkdir(parents=True, exist_ok=True)
    (root / "sample.txt").write_text("WinixPreview SMB fixture\n", encoding="utf-8")
    make_pdf(root / "large.pdf", 40 * 1024**2)
    make_pdf(root / "oversized.pdf", GIB)
    make_videos(root)
    with (root / "oversized.txt").open("wb") as file:
        file.write(b"Oversized text\n")
        file.truncate(GIB + 1)
    with (root / "manual.txt").open("wb") as file:
        file.write(b"Manual network download\n")
        file.truncate(33 * 1024**2)


if __name__ == "__main__":
    main()
