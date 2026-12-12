#!/usr/bin/env python3
# Run OpenCoarrays' Fortran test programs against libcaf_gaspi or GCC's
# libcaf_shmem.
#
# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
#
# OpenCoarrays (BSD-3-Clause) is not part of this repository; point
# --oc-src at a checkout, e.g. of tag 2.11.0:
#
#   git clone --branch 2.11.0 --depth 1 \
#       https://github.com/sourceryinstitute/OpenCoarrays ~/src/OpenCoarrays
#
# The script reads the test programs (caf_compile_executable) and test
# runs (add_caf_test) from OpenCoarrays' CMake files, compiles each
# program with the chosen library and runs it with the image count
# OpenCoarrays uses.  Like OpenCoarrays, a run passes when it prints
# "Test passed.".  Results go to OUT/results.txt.

import argparse
import concurrent.futures
import os
import re
import subprocess
import sys
from pathlib import Path

UTILITIES = [
    "opencoarrays_object_interface.f90",
    "oc_assertions_interface.F90",
    "oc_assertions_implementation.F90",
]
DEFINES = [
    "-DHAVE_ERROR_STOP_IN_PURE",
    "-DHAVE_VARIABLE_STOP_CODE",
    "-DUSE_ASSERTIONS=.true.",
]


def strip_comments(text):
    return "\n".join(line.split("#", 1)[0] for line in text.splitlines())


def find_programs(oc_src):
    """Map test target -> list of source files."""
    programs = {}
    for cmake in sorted((oc_src / "src" / "tests").rglob("CMakeLists.txt")):
        text = strip_comments(cmake.read_text())
        for m in re.finditer(r"caf_compile_executable\(\s*([^\s)]+)\s+([^)]*)\)", text):
            target, rest = m.group(1), m.group(2).split()
            sources = [cmake.parent / s for s in rest if not s.startswith("$")]
            if all(s.exists() for s in sources):
                programs.setdefault(target, sources)
    return programs


# Programs built from several targets (add_library + add_executable),
# which find_programs does not parse: target -> (directory, sources,
# extra compiler options).  Burgers needs its compiler-capabilities
# include file, copied into the output directory.
MULTI_FILE = {
    "co_heat": ("src/tests/integration/pde_solvers/coarrayHeatSimplified",
                ["local_field.f90", "global_field.f90", "main.f90"], []),
    "coarray_burgers_pde": (
        "src/tests/integration/pde_solvers/coarrayBurgers",
        ["library/object_interface.F90",
         "library/ForTrilinos_assertion_utility.F90",
         "library/co_object_interface.F90",
         "local_field.F90", "global_field.F90", "main.F90"],
        ["-I", "{out}"]),
}


def find_tests(oc_src):
    """List of (name, images, target, args) from the top CMakeLists."""
    text = strip_comments((oc_src / "CMakeLists.txt").read_text())
    tests, seen = [], set()
    for m in re.finditer(r"add_caf_test\(\s*(\S+)\s+(\d+)\s+(\S+?)((?:\s+[^)\s]+)*)\s*\)", text):
        name = m.group(1)
        if name in seen or "$" in name:
            continue
        seen.add(name)
        tests.append((name, int(m.group(2)), m.group(3), m.group(4).split()))
    return tests


def run(cmd, env=None, timeout=None, cwd=None):
    # Own process group, so that a timeout kills every image.
    p = subprocess.Popen(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                         text=True, errors="replace", start_new_session=True)
    try:
        out, _ = p.communicate(timeout=timeout)
        return p.returncode, out
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, 9)
        out, _ = p.communicate()
        return None, out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--oc-src", type=Path, default=Path.home() / "src" / "OpenCoarrays")
    ap.add_argument("--lib", choices=["gaspi", "shmem"], default="gaspi")
    ap.add_argument("--build-dir", type=Path, default=Path("build"),
                    help="libcaf_gaspi build directory (for caf and cafrun)")
    ap.add_argument("--fc", default=None, help="Fortran compiler for --lib shmem")
    ap.add_argument("--out", type=Path, default=None)
    ap.add_argument("--timeout", type=int, default=180)
    ap.add_argument("-j", "--jobs", type=int, default=4)
    ap.add_argument("tests", nargs="*", help="only these test names")
    args = ap.parse_args()

    oc_src = args.oc_src.resolve()
    build = args.build_dir.resolve()
    out = (args.out or build / f"opencoarrays-{args.lib}").resolve()
    out.mkdir(parents=True, exist_ok=True)
    caf, cafrun = build / "bin" / "caf", build / "bin" / "cafrun"

    if args.lib == "gaspi":
        compile_cmd = [str(caf)]
        link_extra = []
    else:
        fc = args.fc or os.environ.get("FC", "gfortran")
        shmem = subprocess.run([fc, "-print-file-name=libcaf_shmem.a"],
                               capture_output=True, text=True).stdout.strip()
        if not os.path.isabs(shmem):
            sys.exit(f"{fc} has no libcaf_shmem.a")
        compile_cmd = [fc, "-fcoarray=lib"]
        link_extra = [shmem, "-pthread", "-lrt"]

    # Test utilities (assertion modules).
    moddir = out / "mod"
    moddir.mkdir(exist_ok=True)
    util_objs = []
    for u in UTILITIES:
        src = oc_src / "src" / "tests" / "utilities" / u
        obj = moddir / (Path(u).stem + ".o")
        rc, log = run(compile_cmd + ["-O2", "-c", *DEFINES, "-J", str(moddir),
                                     "-I", str(moddir), str(src), "-o", str(obj)])
        if rc != 0:
            sys.exit(f"cannot compile {u}:\n{log}")
        util_objs.append(str(obj))

    programs = find_programs(oc_src)
    extra_opts = {}
    for target, (d, srcs, opts) in MULTI_FILE.items():
        paths = [oc_src / d / f for f in srcs]
        if all(p.exists() for p in paths):
            programs[target] = paths
            extra_opts[target] = [o.replace("{out}", str(out)) for o in opts]
    caps = oc_src / MULTI_FILE["coarray_burgers_pde"][0] / "include-files" / "gfortran_capabilities.txt"
    if caps.exists():
        (out / "compiler_capabilities.txt").write_text(caps.read_text())
    tests = [t for t in find_tests(oc_src) if not args.tests or t[0] in args.tests]

    built = {}

    def build_program(target):
        exe = out / target
        sources = [str(s) for s in programs[target]]
        rc, log = run(compile_cmd + ["-O2", "-w", *DEFINES, *extra_opts.get(target, []),
                                     "-I", str(moddir),
                                     "-J", str(out / ("mod_" + target)), *sources,
                                     *util_objs, "-o", str(exe), *link_extra],
                      cwd=out)
        (out / f"{target}.build.log").write_text(log)
        return rc == 0

    (out / "mod_dummy").mkdir(exist_ok=True)
    for t in {t[2] for t in tests if t[2] in programs}:
        (out / ("mod_" + t)).mkdir(exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        targets = sorted({t[2] for t in tests if t[2] in programs})
        for target, ok in zip(targets, pool.map(build_program, targets)):
            built[target] = ok

    def run_test(test):
        name, n, target, targs = test
        if target not in programs:
            return name, n, "UNSUPPORTED", "no source found"
        if not built.get(target):
            return name, n, "COMPILE-FAIL", f"see {target}.build.log"
        exe = str(out / target)
        if args.lib == "gaspi":
            cmd, env = [str(cafrun), "-n", str(n), exe, *targs], None
        else:
            cmd = [exe, *targs]
            env = dict(os.environ, GFORTRAN_NUM_IMAGES=str(n))
        rc, log = run(cmd, env=env, timeout=args.timeout)
        (out / f"{name}.run.log").write_text(log)
        if rc is None:
            return name, n, "TIMEOUT", ""
        return name, n, ("PASS" if re.search(r"Test passed.", log, re.S) else "FAIL"), f"exit {rc}"

    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(run_test, tests))

    with open(out / "results.txt", "w") as f:
        for name, n, status, note in results:
            f.write(f"{status} {name} {n} {note}\n")
    counts = {}
    for _, _, status, _ in results:
        counts[status] = counts.get(status, 0) + 1
    print(f"Results in {out / 'results.txt'}")
    for status in sorted(counts):
        print(f"{counts[status]:6d} {status}")


if __name__ == "__main__":
    main()
