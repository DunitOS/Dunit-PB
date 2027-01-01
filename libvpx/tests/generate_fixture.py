#!/usr/bin/env python3
"""Generate bounded IVF clips and an independent FFmpeg-native pixel oracle."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

WIDTH, HEIGHT, FRAMES = 128, 96, 8


def run(*args):
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", *args], check=True)


def source_frames():
    for frame in range(FRAMES):
        # Smooth bars and a moving box give spatial/chroma variation and motion.
        for y in range(HEIGHT):
            for x in range(WIDTH):
                bright = 8 + frame * 6 <= x < 36 + frame * 6 and 28 <= y < 62
                yield 219 if bright else 32 + 22 * (x // 16) + 2 * (y // 12)
        for channel in (0, 1):
            for y in range(HEIGHT // 2):
                for x in range(WIDTH // 2):
                    # YUV420 chroma values intentionally differ between channels.
                    yield 72 + 13 * (x // 8) if channel == 0 else 188 - 10 * (y // 6) + frame


def fixture(out):
    out.mkdir(parents=True, exist_ok=True)
    raw = out / "source.yuv"
    raw.write_bytes(bytes(source_frames()))
    actual = {}
    for codec, encoder in (("vp8", "libvpx"), ("vp9", "libvpx-vp9")):
        ivf = out / f"{codec}.ivf"
        expected = out / f"{codec}.yuv"
        run("-y", "-f", "rawvideo", "-pixel_format", "yuv420p", "-video_size", f"{WIDTH}x{HEIGHT}",
            "-framerate", "8", "-i", str(raw), "-frames:v", str(FRAMES), "-an", "-c:v", encoder,
            "-threads", "1", "-g", str(FRAMES), "-lag-in-frames", "0", "-auto-alt-ref", "0",
            "-b:v", "300k", "-f", "ivf", str(ivf))
        # An independent decoder: explicitly the FFmpeg native `vp8`/`vp9`
        # decoder, not libvpx. Compare every visible sample, not the lossy input.
        run("-y", "-c:v", codec, "-threads", "1", "-i", str(ivf), "-an", "-pix_fmt", "yuv420p",
            "-f", "rawvideo", str(expected))
        data = ivf.read_bytes()
        if data[:4] != b"DKIF" or struct.unpack_from("<HH4sHHIII", data, 4) != (
                0, 32, b"VP80" if codec == "vp8" else b"VP90", WIDTH, HEIGHT, 8, 1, FRAMES):
            raise ValueError(f"unexpected {codec} IVF identity")
        if expected.stat().st_size != WIDTH * HEIGHT * 3 // 2 * FRAMES:
            raise ValueError(f"wrong native reference length for {codec}")
        for path in (ivf, expected):
            actual[path.name] = {"bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
    # The source isn't required by the guest; retain it in the local fixture
    # provenance, not in the overlay. No third-party video is downloaded.
    return {"width": WIDTH, "height": HEIGHT, "frames": FRAMES,
            "source_sha256": hashlib.sha256(raw.read_bytes()).hexdigest(), "files": actual,
            "ffmpeg": subprocess.check_output(["ffmpeg", "-version"], text=True).splitlines()[0]}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    result = fixture(args.out)
    (args.out / "fixture.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
