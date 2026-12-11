"""Replay separate MSR Cambridge volumes through the compiled C++ benchmark."""
import argparse
import csv
import gzip
import io
import itertools
from pathlib import Path
import subprocess
import tempfile


def replay(trace, simulator, limit):
    opener = gzip.open if trace.suffix == ".gz" else open
    volume = None
    count = 0
    with opener(trace, "rt", newline="") as source, tempfile.TemporaryFile() as blocks:
        for count, row in enumerate(itertools.islice(csv.reader(source), limit), 1):
            try:
                _, host, disk, operation, offset, size, _ = row
                offset, size = int(offset), int(size)
                if operation not in {"Read", "Write"} or offset < 0 or size <= 0:
                    raise ValueError("invalid operation or byte range")
                if volume is None:
                    volume = host, disk
                if volume != (host, disk):
                    raise ValueError("expected one logical volume per trace")
                last = (offset + size - 1) // 4096
                if last >= 2**64:
                    raise ValueError("block ID exceeds 64 bits")
            except ValueError as exc:
                raise ValueError(f"{trace}, row {count}: {exc}") from exc
            for block in range(offset // 4096, last + 1):
                blocks.write(f"{block}\n".encode("ascii"))
        if not count:
            raise ValueError(f"{trace} is empty")
        blocks.seek(0)
        output = subprocess.check_output([simulator], stdin=blocks, text=True)
    rows = csv.DictReader(io.StringIO(output))
    for row in rows:
        yield {"trace": trace.name, "io_requests": count, **row}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("simulator", type=Path)
    parser.add_argument("traces", type=Path, nargs="+")
    parser.add_argument("--limit", type=int, default=25000,
                        help="first N I/O requests per volume (default 25000)")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.limit <= 0:
        parser.error("--limit must be positive")
    if args.output.resolve() in {p.resolve() for p in [args.simulator, *args.traces]}:
        parser.error("output must be a separate file")
    results = []
    for trace in args.traces:
        results.extend(replay(trace, args.simulator.resolve(), args.limit))
    with args.output.open("w", newline="") as out:
        writer = csv.DictWriter(out, fieldnames=results[0])
        writer.writeheader()
        writer.writerows(results)


if __name__ == "__main__":
    main()
