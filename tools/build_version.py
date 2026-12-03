#!/usr/bin/env python3
"""Reserve the next Shanghai-date firmware revision for one chipset."""

import argparse
from datetime import datetime, timedelta, timezone
import fcntl
from pathlib import Path
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("chipset", choices=("RTL8372", "RTL8373"))
    parser.add_argument("directory", type=Path)
    parser.add_argument("--release", help="revision already reserved for a multi-machine release")
    args = parser.parse_args()

    if args.release:
        if not re.fullmatch(r"[0-9]{8}-r[1-9][0-9]*", args.release):
            parser.error("release must use YYYYMMDD-rN")
        print(args.release)
        return

    shanghai = timezone(timedelta(hours=8))
    day = datetime.now(shanghai).strftime("%Y%m%d")
    directory = args.directory / args.chipset
    directory.mkdir(parents=True, exist_ok=True)
    counter = directory / day

    with counter.with_suffix(".lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            previous = int(counter.read_text())
        except FileNotFoundError:
            previous = 0
        if previous < 0:
            raise ValueError(f"invalid release counter in {counter}")

        revision = previous + 1
        temporary = counter.with_suffix(".tmp")
        temporary.write_text(f"{revision}\n")
        temporary.replace(counter)

    print(f"{day}-r{revision}")


if __name__ == "__main__":
    main()
