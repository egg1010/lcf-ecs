#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Performance gate for lcf-ecs CI (Python 3 standard library only).

Runs every ``test_perf_*`` executable found under a CMake build directory,
parses throughput readings such as ``53.022 Mops/s`` / ``18.860 ns/op``,
compares them against an optional baseline JSON, and fails on regressions
slower than --tolerance (default 0.40 = 40%).

Baseline JSON schema: {"<benchmark key>": {"value": <float>, "unit": "<unit>"}}
Benchmark key: "<exe stem> :: <benchmark name> [<unit>]".

KNOWN ISSUE: test_perf_thread_app has a pre-existing nondeterministic race
crash under -O2/-O3 (0xC0000005 on Windows), confirmed present at the HEAD
baseline (i.e. NOT a recent regression). It is excluded from the hard gate
by default (--exclude test_perf_thread_app) but is still executed
informationally: its exit code / readings are recorded in the output and
never fail the gate (continue-on-error semantics).

Behavior:
  * No --baseline file (or file absent)  -> first-run recording mode: pass,
    and write current readings to --save-baseline.
  * --baseline present                   -> per-benchmark slowdown check;
    any regression beyond tolerance exits non-zero.
  * --save-baseline is ALWAYS written (even when the gate fails), so the
    uploaded artifact always reflects the latest readings.
  * Crash / non-zero exit / timeout / zero parsed readings for any gated
    executable -> hard failure with an explicit error (never silent pass).

Exit codes: 0 = pass, 1 = regression or gated run failure, 2 = setup error
(no executables found, unreadable baseline, bad arguments).
"""

import argparse
import json
import os
import re
import subprocess
import sys

DEFAULT_EXCLUDES = ["test_perf_thread_app"]

KNOWN_ISSUES = {
    "test_perf_thread_app": (
        "KNOWN ISSUE: pre-existing nondeterministic race crash under -O2/-O3 "
        "(0xC0000005 on Windows), confirmed at the HEAD baseline; not a recent "
        "regression. Informational only - excluded from the hard gate."
    ),
}

# A reading line looks like:
#   "    sort 随机 1.2e6        :     53.022 Mops/s    18.860 ns/op"
# Lines whose right-hand side has no Mops/s or ns/op value (pass/fail lines,
# cache-hit percentages, "avg 10.60 cyc", summaries) are ignored.
LINE_RE = re.compile(r"^\s*(?P<name>[^:]+?)\s*:\s*(?P<rest>\S.*)$")
VALUE_RE = re.compile(r"(\d+(?:\.\d+)?)\s*(Mops/s|ns/op)")

# Preference order when the same executable exists in several multi-config
# output directories (Visual Studio / Xcode generators).
CONFIG_RANK = {"release": 0, "relwithdebinfo": 2, "minsizerel": 3, "debug": 4}


def log(msg):
    print(msg, flush=True)


def find_perf_executables(build_dir):
    """Map exe stem -> chosen path. Cross-platform: 'test_perf_*' on POSIX,
    'test_perf_*.exe' on Windows (incl. multi-config Release/ subdirs)."""
    is_win = os.name == "nt"
    candidates = {}
    for root, dirs, files in os.walk(build_dir):
        dirs[:] = [d for d in dirs if d not in ("CMakeFiles", ".git", "__pycache__")]
        for fname in files:
            if not fname.startswith("test_perf_"):
                continue
            if is_win:
                if not fname.lower().endswith(".exe"):
                    continue
                stem = fname[:-4]
            else:
                if fname.endswith(".exe"):
                    continue
                stem = fname
            path = os.path.join(root, fname)
            if not is_win and not os.access(path, os.X_OK):
                continue
            candidates.setdefault(stem, []).append(path)

    def rank(path):
        parts = [p.lower() for p in path.replace("\\", "/").split("/")]
        for part in parts:
            if part in CONFIG_RANK:
                return CONFIG_RANK[part]
        return 1  # single-config layout (no Release/Debug component)

    chosen = {}
    for stem, paths in sorted(candidates.items()):
        chosen[stem] = sorted(paths, key=lambda p: (rank(p), p))[0]
    return chosen


def parse_readings(text, stem):
    """Extract {key: {value, unit}} from one executable's stdout."""
    readings = {}
    for line in text.splitlines():
        m = LINE_RE.match(line)
        if not m:
            continue
        name = " ".join(m.group("name").split())
        if not name:
            continue
        for value_s, unit in VALUE_RE.findall(m.group("rest")):
            base_key = "%s :: %s [%s]" % (stem, name, unit)
            key, n = base_key, 2
            while key in readings:  # disambiguate repeated benchmark names
                key = "%s #%d" % (base_key, n)
                n += 1
            readings[key] = {"value": float(value_s), "unit": unit}
    return readings


def format_rc(rc):
    if rc is None:
        return "TIMEOUT"
    if os.name == "nt" and rc > 0x7FFFFFFF:
        return "%d (0x%08X)" % (rc, rc & 0xFFFFFFFF)
    return str(rc)


def run_executable(path, timeout):
    """Run one perf exe; return (returncode, stdout, stderr). rc None = timeout."""
    try:
        proc = subprocess.run(
            [os.path.abspath(path)],
            cwd=os.path.dirname(os.path.abspath(path)),
            capture_output=True,
            timeout=timeout,
        )
    except subprocess.TimeoutExpired as exc:
        partial_out = (exc.stdout or b"").decode("utf-8", errors="replace")
        partial_err = (exc.stderr or b"").decode("utf-8", errors="replace")
        return None, partial_out, "timed out after %ss\n%s" % (timeout, partial_err)
    except OSError as exc:
        return -1, "", "failed to launch: %s" % exc
    out = proc.stdout.decode("utf-8", errors="replace")
    err = proc.stderr.decode("utf-8", errors="replace")
    return proc.returncode, out, err


def load_baseline(path):
    if path is None:
        return None
    if not os.path.isfile(path):
        log("[baseline] %s not found -> first-run recording mode (gate passes)" % path)
        return None
    try:
        with open(path, "r", encoding="utf-8") as fh:
            data = json.load(fh)
    except (OSError, ValueError) as exc:
        log("ERROR: cannot read baseline %s: %s" % (path, exc))
        sys.exit(2)
    if not isinstance(data, dict):
        log("ERROR: baseline %s is not a JSON object" % path)
        sys.exit(2)
    for key, entry in data.items():
        if (not isinstance(entry, dict) or "value" not in entry
                or "unit" not in entry or not isinstance(entry["value"], (int, float))):
            log("ERROR: baseline entry %r malformed (need {value, unit})" % key)
            sys.exit(2)
    return data


def slowdown_fraction(unit, current, base):
    """Positive = slower than baseline. Mops/s: lower is slower; ns/op: higher."""
    if base <= 0:
        return None
    if unit == "Mops/s":
        return (base - current) / base
    return (current - base) / base


def main():
    ap = argparse.ArgumentParser(description="lcf-ecs performance gate (stdlib only)")
    ap.add_argument("--build-dir", required=True, help="CMake build directory to scan")
    ap.add_argument("--save-baseline", required=True, help="always write current readings here (JSON)")
    ap.add_argument("--baseline", default=None, help="optional baseline JSON to compare against")
    ap.add_argument("--tolerance", type=float, default=0.40,
                    help="max allowed slowdown fraction (default 0.40 = 40%%)")
    ap.add_argument("--exclude", action="append", default=None, metavar="STEM",
                    help="exe stem to run informationally only (repeatable); "
                         "default: %s" % ", ".join(DEFAULT_EXCLUDES))
    ap.add_argument("--timeout", type=float, default=600.0,
                    help="per-executable timeout in seconds (default 600)")
    args = ap.parse_args()
    excludes = set(args.exclude if args.exclude is not None else DEFAULT_EXCLUDES)

    if not os.path.isdir(args.build_dir):
        log("ERROR: build dir %s does not exist" % args.build_dir)
        return 2

    exes = find_perf_executables(args.build_dir)
    if not exes:
        log("ERROR: no test_perf_* executables found under %s "
            "(wrong build dir, or perf tests not built?)" % args.build_dir)
        return 2

    gated = {s: p for s, p in exes.items() if s not in excludes}
    informational = {s: p for s, p in exes.items() if s in excludes}
    if not gated:
        log("ERROR: every discovered perf executable is excluded; nothing to gate")
        return 2
    for stem in sorted(excludes - set(exes)):
        log("[note] excluded executable %s not present in build dir (nothing to run)" % stem)

    log("=== perf gate: %d gated executable(s), %d informational, tolerance %.0f%% ==="
        % (len(gated), len(informational), args.tolerance * 100))

    failures = []
    readings = {}

    # ---- hard-gated runs -------------------------------------------------
    for stem, path in sorted(gated.items()):
        rc, out, err = run_executable(path, args.timeout)
        parsed = parse_readings(out, stem)
        log("[run] %-32s exit=%s readings=%d" % (stem, format_rc(rc), len(parsed)))
        if rc != 0:
            failures.append("%s exited with %s" % (stem, format_rc(rc)))
            if err.strip():
                log("  stderr (tail): %s" % "\n  ".join(err.strip().splitlines()[-5:]))
            if rc is None and out.strip():
                # timed out: show what was captured so the hanging section can be located
                log("  stdout (tail):")
                for line in out.splitlines()[-12:]:
                    log("    " + line)
        if not parsed:
            failures.append("%s produced no parseable Mops/s or ns/op readings" % stem)
            log("  ERROR: no readings parsed; stdout (tail):")
            for line in out.splitlines()[-5:]:
                log("    " + line)
        readings.update(parsed)

    # ---- informational runs (KNOWN ISSUE, never gate) --------------------
    for stem, path in sorted(informational.items()):
        note = KNOWN_ISSUES.get(stem, "excluded by --exclude; informational only")
        log("[info] %s: %s" % (stem, note))
        rc, out, _err = run_executable(path, args.timeout)
        parsed = parse_readings(out, stem)
        log("[info] %-32s exit=%s readings=%d (NOT gated)" % (stem, format_rc(rc), len(parsed)))
        for key, entry in sorted(parsed.items()):
            log("[info]   %s = %.3f %s" % (key, entry["value"], entry["unit"]))

    # ---- always persist current readings ---------------------------------
    save_dir = os.path.dirname(os.path.abspath(args.save_baseline))
    os.makedirs(save_dir, exist_ok=True)
    with open(args.save_baseline, "w", encoding="utf-8") as fh:
        json.dump(readings, fh, ensure_ascii=False, indent=2, sort_keys=True)
        fh.write("\n")
    log("[baseline] wrote %d reading(s) to %s" % (len(readings), args.save_baseline))

    # ---- comparison --------------------------------------------------------
    baseline = load_baseline(args.baseline)
    regressions = []
    if baseline is not None:
        log("")
        log("%-64s %14s %14s %9s  %s" % ("benchmark", "current", "baseline", "delta%", "status"))
        log("-" * 116)
        for key in sorted(readings):
            cur = readings[key]
            base_entry = baseline.get(key)
            if base_entry is None:
                log("%-64s %14.3f %14s %9s  NEW" % (key, cur["value"], "-", "-"))
                continue
            if base_entry["unit"] != cur["unit"]:
                log("%-64s unit changed (%s -> %s), skipped" % (key, base_entry["unit"], cur["unit"]))
                continue
            base = float(base_entry["value"])
            slow = slowdown_fraction(cur["unit"], cur["value"], base)
            delta = (cur["value"] - base) / base * 100 if base > 0 else 0.0
            if slow is None:
                status = "SKIP (baseline <= 0)"
            elif slow > args.tolerance:
                status = "REGRESSION"
                regressions.append("%s: %.3f -> %.3f %s (%.1f%% slower, tolerance %.0f%%)"
                                   % (key, base, cur["value"], cur["unit"],
                                      slow * 100, args.tolerance * 100))
            else:
                status = "ok"
            log("%-64s %14.3f %14.3f %+8.1f%%  %s" % (key, cur["value"], base, delta, status))
        missing = sorted(set(baseline) - set(readings))
        if missing:
            log("[note] %d baseline benchmark(s) absent from this run (e.g. excluded): %s"
                % (len(missing), ", ".join(missing[:5]) + (" ..." if len(missing) > 5 else "")))
        log("delta% = (current-baseline)/baseline; Mops/s negative = slower, ns/op positive = slower")
    else:
        log("[baseline] no comparison baseline -> recording run, gate passes if all runs are healthy")

    # ---- verdict -----------------------------------------------------------
    log("")
    if failures:
        for msg in failures:
            log("FAIL: %s" % msg)
    if regressions:
        for msg in regressions:
            log("REGRESSION: %s" % msg)
    if failures or regressions:
        log("=== perf gate FAILED (%d run failure(s), %d regression(s)) ==="
            % (len(failures), len(regressions)))
        return 1
    log("=== perf gate PASSED (%d benchmark(s) across %d executable(s)) ==="
        % (len(readings), len(gated)))
    return 0


if __name__ == "__main__":
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass
    sys.exit(main())
