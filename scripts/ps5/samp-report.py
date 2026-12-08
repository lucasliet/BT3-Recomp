"""Turns a ps2x_sampler dump into a profile: samp-report.py <dump file> <binary> [addr2line] [top N]

The dump holds "<count> <address>" lines (addresses relative to the image base) from one sampled thread,
and "#code <address> <bytes>" lines with the machine code around its hottest counters, or on the PS5
"#sys <address> <count>" lines for the samples taken in the console's kernel libraries.
Prints the share of every function, and of the top program counters by source line; lines need a binary
built with line tables (-gline-tables-only is enough), otherwise only function names appear.
"""

import collections
import subprocess
import sys


def read_dump(path):
    """Reads a dump.
    :param path: dump file written by the sampler
    :return: header line, list of (count, address) sorted by count, list of (address, code bytes), list of
             (address, count) of the samples the PS5 took in its kernel libraries
    """
    header = ""
    rows = []
    code = []
    system = []
    with open(path) as dump:
        for line in dump:
            if line.startswith("#code "):
                fields = line.split()
                code.append((int(fields[1], 16), bytes(int(value, 16) for value in fields[2:])))
            elif line.startswith("#sys "):
                fields = line.split()
                system.append((int(fields[1], 16), int(fields[2])))
            elif line.startswith("#"):
                header = header or line.strip()
            else:
                count, address = line.split()
                rows.append((int(count), int(address, 16)))
    return header, rows, code, system


def syscalls(code, before):
    """Finds the system call instructions of a code window.
    :param code: bytes written around a counter
    :param before: bytes of the window that precede the counter
    :return: list of (offset of the instruction from the counter, number loaded into eax before it)
    """
    found = []
    for i in range(2, len(code) - 1):
        if code[i:i + 2] != b"\x0f\x05":
            continue
        numbers = [int.from_bytes(code[j + 1:j + 5], "little") for j in range(max(0, i - 8), i - 4) if code[j] == 0xB8]
        found.append((i - before, numbers[0] if numbers else None))
    return found


def resolve(tool, binary, addresses):
    """Resolves addresses to their inline stacks, innermost frame first.
    :param tool: addr2line executable
    :param binary: unstripped image the addresses were taken from
    :param addresses: image-relative addresses
    :return: one list of (function, location) per address, without the unknown functions
    """
    output = subprocess.run(
        [tool, "-a", "-f", "-C", "-i", "-e", binary] + [hex(address) for address in addresses],
        capture_output=True, text=True, check=False,
    ).stdout
    blocks = [[]]
    for line in output.split("\n"):
        if line.startswith("0x"):
            blocks.append([])
        elif line:
            blocks[-1].append(line)
    stacks = []
    for block in blocks[1:]:
        frames = [(block[i], block[i + 1] if i + 1 < len(block) else "??:0") for i in range(0, len(block) - 1, 2)]
        stacks.append([(name, "" if where == "??:0" else where)
                       for name, where in frames if name != "??"])
    return stacks


def call_site(frames):
    """Picks the frame of the project's own code that leads to the sampled one.
    :param frames: inline stack, innermost first
    :return: "function @ file:line" of the outermost frame inside ps2xRuntime, else of the outermost located one
    """
    for name, where in reversed(frames):
        if "ps2xRuntime/" in where:
            return f"{name} @ {where.split('ps2xRuntime/')[-1]}"
    for name, where in reversed(frames):
        if where:
            return f"{name} @ {where}"
    return ""


def print_counter(title, counter, total, top):
    """Prints a counter as percentages of the total.
    :param title: section title
    :param counter: maps a label to a sample count
    :param total: sample count the percentages relate to
    :param top: entries to print
    """
    print(f"== {title}")
    for label, count in counter.most_common(top):
        print(f"{100.0 * count / total:5.1f}%  {label[:160]}")


def main():
    """Entry point."""
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    tool = sys.argv[3] if len(sys.argv) > 3 else "addr2line"
    top = int(sys.argv[4]) if len(sys.argv) > 4 else 25
    header, rows, code, system = read_dump(sys.argv[1])
    total = sum(count for count, _ in rows) + sum(count for _, count in system)
    print(header)
    print(f"listed samples={total}")
    for address, count in sorted(system, key=lambda item: item[1], reverse=True)[:16]:
        print(f"{100.0 * count / total:5.1f}%  kernel library code {address:#x}")
    print("== system call instructions around the hottest counters (offset from the counter, number)")
    for address, window in code:
        print(f"{address:#x} " + " ".join(f"syscall@{offset:+d}" + (f"={number}" if number is not None else "")
                                          for offset, number in syscalls(window, 16)))
    stacks = resolve(tool, sys.argv[2], [address for _, address in rows[:400]])
    leaf = collections.Counter()
    site = collections.Counter()
    chains = []
    for (count, address), frames in zip(rows[:400], stacks):
        if not frames:
            leaf["<unresolved>"] += count
            continue
        leaf[frames[0][0]] += count
        label = call_site(frames)
        site[label] += count
        if count >= total * 0.004:
            chains.append((count, address, frames))
    print_counter("innermost function", leaf, total, top)
    print_counter("project call site (outermost project frame of the inline stack)", site, total, top * 2)
    print("== top counters: address, then the inline stack, innermost first")
    for count, address, frames in chains:
        print(f"{100.0 * count / total:5.1f}%  {address:#x}  " +
              " <- ".join(name[:48] + (f" @ {where.split('ps2xRuntime/')[-1]}" if where else "") for name, where in frames[:5]))


if __name__ == "__main__":
    main()
