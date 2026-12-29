"""Build the renderer and stream 1080p RGB frames straight into FFmpeg."""
import argparse
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parent
SECONDS = 20


def render(args):
    still = args.still is not None
    output = args.output or ROOT / ("preview.png" if still else "solstice.mp4")
    with tempfile.TemporaryDirectory(prefix="solstice-") as tmp:
        binary = Path(tmp) / "tree"
        wav = Path(tmp) / "music.wav"
        subprocess.run([
            "g++", "-std=c++17", "-O3", "-ffast-math", "-march=native", "-fopenmp",
            "-Wall", "-Wextra", ROOT / "tree.cpp", "-o", binary,
        ], check=True)
        source = [binary, "0", str(args.still)] if still else [
            binary, str(args.fps), str(SECONDS * args.fps)]
        encoder = [
            "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
            "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "1920x1080",
            "-framerate", str(args.fps), "-i", "pipe:0",
        ]
        if still:
            encoder += ["-frames:v", "1", "-update", "1"]
        else:
            if not args.silent:
                from score import compose
                compose(wav)
                encoder += ["-i", wav, "-c:a", "aac", "-b:a", "256k", "-af", "volume=-1.5dB"]
            encoder += [
                "-vf", "scale=in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p",
                "-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709",
                "-c:v", "libx264", "-threads", "6", "-preset", "fast", "-crf", "15",
                "-movflags", "+faststart", "-metadata", "title=Solstice",
            ]
        with subprocess.Popen(source, stdout=subprocess.PIPE) as frames:
            try:
                subprocess.run([*encoder, output], stdin=frames.stdout, check=True)
            finally:
                frames.stdout.close()
            if frames.wait() != 0:
                raise RuntimeError(f"Renderer exited with code {frames.returncode}")
    print(output.resolve())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fps", choices=[30, 60], type=int, default=60)
    parser.add_argument("--silent", action="store_true", help="Skip soundtrack synthesis")
    parser.add_argument("--still", type=float, metavar="TIME", help="Render one frame at TIME seconds")
    parser.add_argument("-o", "--output", type=Path, help="Output file (overwritten if present)")
    options = parser.parse_args()
    if options.still is not None and not 0 <= options.still <= SECONDS:
        parser.error("--still must be between 0 and 20")
    render(options)
