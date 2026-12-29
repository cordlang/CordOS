"""Time F9 redraw batches from a live QEMU -serial file:PATH stream."""
import argparse
import json
import time
from pathlib import Path


def measure(path, samples, timeout):
    # A new reader must never report historical markers as fresh measurements.
    with path.open("rb", buffering=0) as log:
        log.seek(0, 2)
        start = None
        pending = b""
        deadline = time.monotonic() + timeout
        while samples:
            if time.monotonic() >= deadline:
                raise TimeoutError("No complete benchmark received within the time limit")
            chunk = log.read(4096)
            if not chunk:
                time.sleep(.001)
                continue
            now = time.monotonic_ns()
            pending += chunk
            while b"\n" in pending:
                line, pending = pending.split(b"\n", 1)
                parts = line.split()
                if parts in ([b"bench:", b"dark", b"begin"], [b"bench:", b"light", b"begin"]):
                    start = now
                    theme = parts[1].decode()
                elif parts == [b"bench:", b"cancelled"]:
                    start = None
                elif parts == [b"bench:", b"60", b"presented"] and start is not None:
                    seconds = (now - start) / 1e9
                    if not seconds:
                        raise RuntimeError("Serial output was buffered. Repeat the sample")
                    yield dict(theme=theme, frames=60, seconds=round(seconds, 4),
                               fps=round(60 / seconds, 2))
                    start = None
                    samples -= 1
                    if not samples:
                        return


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--samples", type=int, default=1)
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()
    if min(args.samples, args.timeout) < 1:
        parser.error("samples and timeout must be positive")
    for record in measure(args.log, args.samples, args.timeout):
        print(json.dumps(record), flush=True)
