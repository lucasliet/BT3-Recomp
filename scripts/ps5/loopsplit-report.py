"""Aggregates the [loopsplit] report of a game log: loopsplit-report.py <game log> [renderer source] [seconds]

With PS2X_LOOPSPLIT=1 the renderer prints one [loopsplit] line per second. Per command class it lists the CPU
time of the replay loop, the share spent inside rlgl flushes, the commands walked and the flush count, and then
that class's three busiest flush sites ("geomRun@L10022=3476+L16933=1094"), where the numbers are the source
lines passed to flushBatch(). This prints the per-second average of the last seconds that contain fight classes
(default 40) and, given the renderer source, the statement of every listed site. A flush counted at a site only
reaches the driver when vertices were pending, so a class's site counts can add up to more than its flush count.
"""

import sys
from collections import defaultdict
from pathlib import Path

CLASSES = ("transfer", "decal", "effectTri", "effectSpr", "geomRun", "geomOne", "composite", "hud2d")


def fight_reports(path, keep):
    """Collects the reports to aggregate.
    :param path: game log written by the runner
    :param keep: how many of the latest reports that name a fight class to keep
    :return: list of report lines
    """
    reports = []
    for line in Path(path).read_text(errors="replace").splitlines():
        if not line.startswith("[loopsplit]"):
            continue
        # A concurrent writer can splice a second tag into a report; its remaining classes are lost.
        if line.find("[", len("[loopsplit]")) >= 0:
            continue
        reports.append(line)
    return [line for line in reports if "geomRun" in line or "decal" in line][-keep:]


def aggregate(reports):
    """Sums the per-class numbers and the flush sites of the reports.
    :param reports: report lines from fight_reports()
    :return: per class, the summed (ms, flush ms, commands, flushes) and the flush count of every listed site
    """
    totals = defaultdict(lambda: [0.0, 0.0, 0.0, 0.0])
    sites = defaultdict(lambda: defaultdict(int))
    for report in reports:
        tokens = report.split(" ")
        for index, token in enumerate(tokens[:-1]):
            if token in CLASSES:
                for slot, value in enumerate(tokens[index + 1].split("/")):
                    totals[token][slot] += float(value)
            elif "@" in token:
                name, body = token.split("@", 1)
                for item in body.split("+"):
                    if item:
                        line, count = item[1:].split("=")
                        sites[name][int(line)] += int(count)
    return totals, sites


def print_totals(totals, sites, seconds, source):
    """Prints one block per command class, busiest first, with its six busiest flush sites.
    :param totals: per class, the summed (ms, flush ms, commands, flushes)
    :param sites: per class, the flush count of every listed site
    :param seconds: number of reports aggregated
    :param source: lines of the renderer source, or None to omit the statements
    """
    lines = source.read_text(errors="replace").splitlines() if source else []
    whole_ms = sum(row[0] for row in totals.values()) / seconds
    whole_flushes = sum(row[3] for row in totals.values()) / seconds
    for name, row in sorted(totals.items(), key=lambda item: -item[1][0]):
        ms, flush_ms, commands, flushes = (value / seconds for value in row)
        listed = sum(sites[name].values())
        print(f"{name:10s} {ms:7.1f} ms/s ({ms / 60:5.3f} ms/frame) flush {flush_ms:6.2f} ms/s | "
              f"cmds {commands:9.0f}/s flushes {flushes:7.0f}/s "
              f"({100 * flushes / whole_flushes:4.1f}% of flushes, {100 * ms / whole_ms:4.1f}% of loop)")
        for line, count in sorted(sites[name].items(), key=lambda item: -item[1])[:6]:
            statement = lines[line - 1].strip()[:150] if line <= len(lines) else ""
            print(f"      L{line} {count:8d} ({100 * count / listed if listed else 0:4.1f}% of listed)  {statement}")


def main():
    """Reads the arguments and prints the aggregate."""
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    source = Path(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2] else None
    keep = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3] else 40
    reports = fight_reports(sys.argv[1], keep)
    if not reports:
        raise SystemExit("no [loopsplit] line with a fight class in the log (needs PS2X_LOOPSPLIT=1)")
    totals, sites = aggregate(reports)
    print(f"{sys.argv[1]}: {len(reports)} seconds with fight classes")
    print_totals(totals, sites, len(reports), source)


if __name__ == "__main__":
    main()
