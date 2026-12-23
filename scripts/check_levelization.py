#!/usr/bin/env python3
"""
Detect Lakos levelization violations in Zancle utility modules.

The rule: a module at level N may only `#include` from modules at levels
strictly less than N. Same-level cross-module includes are violations
(modules at the same level are siblings, not a dependency chain).

Multimedia modules (Audio, GLUtils, Graphics, ImGui, Main, Network, PCH, Window) live
above the utility hierarchy. They can freely include any utility module;
strict ordering between them is not enforced here (the .clang-format
priorities for that range are alphabetical, not topological).

The order of the includes follows the levels, so the script also checks that
`.clang-format` lists the utility modules by descending level.

Usage:
    scripts/check_levelization.py
    scripts/check_levelization.py --root /path/to/repo
"""

import argparse
import re
import sys
from pathlib import Path

# Utility module levels: one more than the highest level that the module includes.
UTILITY_LEVELS = {
    # Level 8
    "Mixin":       8,
    # Level 7
    "Geometry":    7,
    "IO":          7,
    "Lifetime":    7,
    # Level 6
    "Err":         6,
    # Level 5
    "Fmt":         5,
    "Reflection":  5,
    "Scn":         5,
    # Level 4
    "Concurrency": 4,
    "String":      4,
    # Level 3
    "Container":   3,
    "Random":      3,
    # Level 2
    "Algorithm":   2,
    "Chrono":      2,
    "Math":        2,
    "Vocabulary":  2,
    # Level 1
    "Base":        1,
    # Level 0
    "Trait":       0,
}

# Multimedia / framework modules. Outside the strict utility hierarchy --
# any utility module is fair game. Cross-multimedia checks are not enforced
# (would require its own levelization decision).
MULTIMEDIA_MODULES = {
    "Audio", "GLUtils", "Graphics", "ImGui", "Main", "Network", "PCH",
    "Window",
}

INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"Zancle/([^/"]+)/')


def module_of_file(path: Path, repo_root: Path) -> str | None:
    """Return the Zancle/<Module> name a file belongs to, or None if outside."""
    try:
        rel = path.relative_to(repo_root)
    except ValueError:
        return None
    parts = rel.parts
    # include/Zancle/<Module>/... or src/Zancle/<Module>/...
    if len(parts) < 4:
        return None
    if parts[0] not in ("include", "src") or parts[1] != "Zancle":
        return None
    return parts[2]


def find_files(repo_root: Path):
    """All Zancle C++ source files we care about."""
    roots = [repo_root / "include" / "Zancle", repo_root / "src" / "Zancle"]
    exts = {".hpp", ".cpp", ".inl"}
    for root in roots:
        if not root.exists():
            continue
        for f in root.rglob("*"):
            if f.is_file() and f.suffix in exts:
                yield f


def check_clang_format(repo_root: Path) -> bool:
    """Check that `.clang-format` lists the utility modules by descending level, and alphabetically within a level."""
    text = (repo_root / ".clang-format").read_text(encoding="utf-8")
    actual = [m for m in re.findall(r"Zancle\\/(\w+)\\/'", text) if m not in MULTIMEDIA_MODULES]
    expected = sorted(UTILITY_LEVELS, key=lambda m: (-UTILITY_LEVELS[m], m))

    if actual == expected:
        return True

    print(".clang-format: the order of the utility modules does not follow their levels")
    print(f"    is:        {', '.join(actual)}")
    print(f"    should be: {', '.join(expected)}")
    return False


def check_file(path: Path, owner_module: str) -> list[tuple[int, str, str]]:
    """
    Inspect `path` and return a list of (line_number, included_module, reason)
    tuples for each levelization violation.
    """
    owner_level = UTILITY_LEVELS.get(owner_module)
    violations: list[tuple[int, str, str]] = []

    # Files in multimedia modules are not subject to the utility-level
    # check on what they include (multimedia is above all utility levels).
    is_multimedia_owner = owner_module in MULTIMEDIA_MODULES

    try:
        with path.open("r", encoding="utf-8", errors="replace") as f:
            for line_no, line in enumerate(f, start=1):
                m = INCLUDE_RE.match(line)
                if not m:
                    continue
                inc_module = m.group(1)

                # Own-module includes are always fine.
                if inc_module == owner_module:
                    continue

                # Utility module including a multimedia module is forbidden
                # (utility cannot depend on the multimedia layer).
                if not is_multimedia_owner and inc_module in MULTIMEDIA_MODULES:
                    violations.append((
                        line_no, inc_module,
                        f"utility module '{owner_module}' depends on multimedia '{inc_module}'"
                    ))
                    continue

                # Cross-utility checks only apply when the owner IS a utility module.
                if owner_level is None:
                    continue

                inc_level = UTILITY_LEVELS.get(inc_module)
                if inc_level is None:
                    violations.append((line_no, inc_module, f"module '{inc_module}' has no level in this script"))
                    continue

                if inc_level >= owner_level:
                    rel_owner = f"{owner_module}(level {owner_level})"
                    rel_inc = f"{inc_module}(level {inc_level})"
                    if inc_level == owner_level:
                        reason = f"same-level sibling include: {rel_owner} <- {rel_inc}"
                    else:
                        reason = f"upward include: {rel_owner} <- {rel_inc}"
                    violations.append((line_no, inc_module, reason))
    except OSError as e:
        print(f"warning: could not read {path}: {e}", file=sys.stderr)

    return violations


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository root (default: parent of scripts/)",
    )
    args = parser.parse_args()

    repo_root = args.root.resolve()
    if not (repo_root / "include" / "Zancle").exists():
        print(f"error: {repo_root} does not look like a Zancle repo", file=sys.stderr)
        return 2

    total_violations = 0
    files_with_violations = 0

    for path in find_files(repo_root):
        owner = module_of_file(path, repo_root)
        if owner is None:
            continue
        if owner not in UTILITY_LEVELS and owner not in MULTIMEDIA_MODULES:
            violations = [(1, owner, f"module '{owner}' has no level in this script")]
        else:
            violations = check_file(path, owner)

        if not violations:
            continue

        rel = path.relative_to(repo_root)
        files_with_violations += 1
        total_violations += len(violations)
        for line_no, _, reason in violations:
            print(f"{rel}:{line_no}: {reason}")

    is_format_ok = check_clang_format(repo_root)

    print()
    if total_violations == 0 and is_format_ok:
        print("OK: no levelization violations found.")
        return 0

    print(f"FAIL: {total_violations} violation(s) across {files_with_violations} file(s).")
    return 1


if __name__ == "__main__":
    sys.exit(main())
