#!/usr/bin/env python3
"""Reserve the next Shanghai-date firmware revision for one chipset."""

import argparse
from datetime import datetime, timedelta, timezone
import fcntl
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("chipset", choices=("RTL8372", "RTL8373"))
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()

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
