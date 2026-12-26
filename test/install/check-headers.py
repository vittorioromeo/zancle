"""Check each installed Zancle header in its own TU using a GCC-compatible driver."""

import argparse
import concurrent.futures
import pathlib
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=pathlib.Path, help="cmake --install prefix")
    parser.add_argument("--compiler", default="c++")
    parser.add_argument("--shared", action="store_true")
    parser.add_argument("-j", type=int, default=4)
    args = parser.parse_args()
    include = (args.prefix / "include").resolve()
    headers = sorted((include / "Zancle").rglob("*.hpp"))
    if not headers:
        parser.error(f"No Zancle headers found under {include}")

    flags = [args.compiler, "-std=c++23", "-DNDEBUG", "-I" + str(include)]
    if not args.shared:
        flags.append("-DZA_STATIC")
    flags.extend(["-fsyntax-only", "-x", "c++", "-"])

    def check(header):
        name = header.relative_to(include).as_posix()
        result = subprocess.run(flags, input=f"#include <{name}>\n", text=True,
                                stderr=subprocess.PIPE, errors="replace")
        if result.returncode:
            print(f"{name}\n{result.stderr}", file=sys.stderr)
        return bool(result.returncode)

    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        failures = sum(pool.map(check, headers))
    print(f"{len(headers)} headers checked, {failures} failed")
    return int(failures != 0)


if __name__ == "__main__":
    sys.exit(main())
