#!/usr/bin/env python3
"""
Rebuild SwitchRecomp's native code module from existing translated C files.

Place this script in the same directory as switchrecomp.py, then run:
    python3 rebuild_lom.py

Defaults:
    source directory: ./LoM_build
    output module:    ./LoM_code.so
    compiler:         gcc
    optimization:     -O2
    parallel jobs:    8

This does NOT load the game or translate ARM64 again. Existing object files
are reused when they are up to date and were built with the same flags.
"""

import argparse
import os
import sys

import switchrecomp as swr


def main():
    parser = argparse.ArgumentParser(
        description="Rebuild LoM_code.so from existing LoM_build/*.c files."
    )
    parser.add_argument("--root", default=os.path.dirname(os.path.abspath(__file__)),
                        help="SwitchRecomp project directory (default: script directory)")
    parser.add_argument("--build-dir", default="LoM_build",
                        help="translated C source directory (default: LoM_build)")
    parser.add_argument("--output", default="LoM_code.so",
                        help="output shared library (default: LoM_code.so)")
    parser.add_argument("--cc", default="gcc", help="C compiler (default: gcc)")
    parser.add_argument("-O", "--opt", default="2", choices=["0", "1", "2", "3"],
                        help="optimization level (default: 2)")
    parser.add_argument("--jobs", type=int, default=8,
                        help="parallel compiler jobs (default: 8)")
    parser.add_argument("--native", action="store_true",
                        help="add -march=native; use only if the original build used it")
    args = parser.parse_args()

    root = os.path.abspath(args.root)
    build_dir = os.path.join(root, args.build_dir)
    output = os.path.join(root, args.output)

    if not os.path.isdir(build_dir):
        raise SystemExit("Build directory not found: " + build_dir)

    # module.c must be included, followed by all translated code_*.c files.
    module_c = os.path.join(build_dir, "module.c")
    code_files = [
        os.path.join(build_dir, name)
        for name in sorted(os.listdir(build_dir))
        if name.startswith("code_") and name.endswith(".c")
    ]
    if not os.path.isfile(module_c):
        raise SystemExit("module.c not found in " + build_dir)
    if not code_files:
        raise SystemExit("No translated code_*.c files found in " + build_dir)

    files = [module_c] + code_files

    def say(message):
        print(message, flush=True)

    cc = swr.find_cc(args.cc, target_win=False)
    if not cc:
        raise SystemExit("C compiler not found: " + args.cc)

    extra_flags = []
    if args.native:
        extra_flags.append("-march=native")
    if os.environ.get("SWR_CFLAGS"):
        extra_flags.extend(os.environ["SWR_CFLAGS"].split())

    say("SwitchRecomp rebuild-only")
    say("C source files: %d" % len(files))
    say("Compiler: %s | -O%s | jobs: %d" % (os.path.basename(cc), args.opt, args.jobs))
    say("Output: " + output)
    say("Close the game before rebuilding the module.")

    swr.check_writable(output)
    objects = swr.compile_all(
        files, cc, args.opt, build_dir, False, args.jobs, say, extra_flags
    )

    say("Linking module...")
    swr.link_module(objects, cc, output, False, say)
    say("Done: " + output)


if __name__ == "__main__":
    main()
