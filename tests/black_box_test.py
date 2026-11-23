#!/usr/bin/env python3
"""Black-box test runner for ifj26_compiler + ic26int."""

from __future__ import annotations

import argparse
import difflib
import os
import shutil
import signal
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

# Adjust semantic codes (3-10, etc.) to match your src/error.h
COMPILER_ERRORS: dict[int, str] = {
    1: "Lexical error (chyba v rámci lexikální analýzy)",
    2: "Syntax error (chyba v rámci syntaktické analýzy)",
    3: "Semantic error – undefined function/variable",
    4: "Semantic error – wrong number/type of arguments or return value",
    5: "Semantic error – redefinition or assignment to non-modifiable variable",
    6: "Semantic error – missing/extra expression in return statement",
    7: "Semantic error – type compatibility error in expressions",
    8: "Semantic error – type cannot be inferred",
    9: "Semantic error – unused variable",
    10: "Semantic error – other semantic error",
    99: "Internal compiler error (interní chyba překladače)",
}

INTERPRETER_ERRORS: dict[int, str] = {
    50: "chybně zadané vstupní parametry na příkazovém řádku při spouštění interpretu",
    51: "chyba při analýze (lexikální, syntaktické) vstupního kódu v IFJcode26",
    52: "chyba při sémantických kontrolách vstupního kódu v IFJcode26 "
        "(redefinice symbolu či návěští; neexistující návěští vč. nenalezení při interpretaci)",
    53: "běhová chyba interpretace – špatné typy operandů",
    54: "běhová chyba interpretace – přístup k neexistující proměnné (rámec existuje)",
    55: "běhová chyba interpretace – rámec neexistuje (např. čtení z prázdného zásobníku rámců)",
    56: "běhová chyba interpretace – chybějící hodnota "
        "(v proměnné, na datovém zásobníku, v prvku pole nebo v zásobníku volání)",
    57: "běhová chyba interpretace – špatná hodnota operandu "
        "(např. dělení nulou, špatná návratová hodnota instrukce EXIT)",
    58: "běhová chyba interpretace – chybná práce s řetězcem či polem",
    60: "interní chyba interpretu (např. chyba alokace paměti, chyba při otvírání souboru)",
}


class Color:
    def __init__(self, enabled: bool) -> None:
        self.reset = "\033[0m" if enabled else ""
        self.red = "\033[31m" if enabled else ""
        self.green = "\033[32m" if enabled else ""
        self.yellow = "\033[33m" if enabled else ""
        self.cyan = "\033[36m" if enabled else ""
        self.dim = "\033[2m" if enabled else ""
        self.bold = "\033[1m" if enabled else ""


@dataclass
class TestResult:
    name: str
    passed: bool
    stage: str  # "ok", "compiler", "interpreter", "output", "setup"
    summary: str
    details: str = ""


def describe_rc(rc: int, table: dict[int, str], tool_name: str) -> str:
    if rc == 0:
        return "0 (OK)"
    if rc < 0:
        sig_num = -rc
        try:
            sig_name = signal.Signals(sig_num).name
        except ValueError:
            sig_name = f"SIG{sig_num}"
        return f"{rc} (CRASH: killed by {sig_name})"
    desc = table.get(rc, f"unknown {tool_name} error code")
    return f"{rc} ({desc})"


def read_expected_rc(path: Path, default: int = 0) -> int:
    if not path.exists():
        return default
    raw = path.read_text(encoding="utf-8").strip()
    return int(raw)


def format_diff(expected_bytes: bytes, actual_bytes: bytes, exp_name: str, act_name: str) -> str:
    exp_text = expected_bytes.decode("utf-8", errors="replace")
    act_text = actual_bytes.decode("utf-8", errors="replace")

    exp_lines = exp_text.splitlines(keepends=True)
    act_lines = act_text.splitlines(keepends=True)

    diff = list(difflib.unified_diff(exp_lines, act_lines, fromfile=exp_name, tofile=act_name))
    out = "".join(diff)

    if not out:
        # Byte mismatch not visible in line diff (e.g., invalid UTF-8 bytes)
        out = f"Binary mismatch: expected {len(expected_bytes)} bytes, got {len(actual_bytes)} bytes."
    elif exp_text.splitlines() == act_text.splitlines():
        out += "\n[Hint: Line contents match; difference is only in trailing newline or CRLF/LF.]"

    return out.rstrip("\n")


def resolve_executable(candidate: str) -> Path | None:
    p = Path(candidate)
    if p.is_file() and os.access(p, os.X_OK):
        return p.resolve()
    found = shutil.which(candidate)
    return Path(found).resolve() if found else None


def run_single_test(
    scala_path: Path,
    tests_root: Path,
    artifacts_root: Path,
    compiler: Path,
    interpreter: Path,
    timeout: float,
    keep_artifacts: bool,
) -> TestResult:
    try:
        rel = scala_path.relative_to(tests_root)
    except ValueError:
        rel = Path(scala_path.name)

    test_name = str(rel.with_suffix(""))
    stem = scala_path.with_suffix("")
    in_path = stem.with_suffix(".in")
    out_path = stem.with_suffix(".out")
    comp_rc_path = stem.with_suffix(".rc")        # optional: expected compiler exit code
    int_rc_path = stem.with_suffix(".int_rc")     # optional: expected interpreter exit code

    try:
        expected_comp_rc = read_expected_rc(comp_rc_path, default=0)
        expected_int_rc = read_expected_rc(int_rc_path, default=0)
    except ValueError as exc:
        return TestResult(test_name, False, "setup", f"Invalid expected return code file: {exc}")

    artifact_base = artifacts_root / rel.with_suffix("")
    artifact_base.parent.mkdir(parents=True, exist_ok=True)
    code_path = artifact_base.with_suffix(".code")
    res_out_path = artifact_base.with_name(f"{artifact_base.name}_res.out")

    def cleanup_if_needed() -> None:
        if not keep_artifacts:
            code_path.unlink(missing_ok=True)
            res_out_path.unlink(missing_ok=True)

    # 1. Run compiler: ./ifj26_compiler < "%.scala" > "%.code"
    try:
        with scala_path.open("rb") as fin, code_path.open("wb") as fout:
            comp_proc = subprocess.run(
                [str(compiler)],
                stdin=fin,
                stdout=fout,
                stderr=subprocess.PIPE,
                timeout=timeout,
            )
    except subprocess.TimeoutExpired:
        return TestResult(
            test_name,
            False,
            "compiler",
            f"Compiler timed out after {timeout:.1f}s",
            f"Input: {scala_path}",
        )

    comp_stderr = comp_proc.stderr.decode("utf-8", errors="replace").strip()

    if comp_proc.returncode != expected_comp_rc:
        details = [
            f"Expected compiler rc: {describe_rc(expected_comp_rc, COMPILER_ERRORS, 'compiler')}",
            f"Actual compiler rc:   {describe_rc(comp_proc.returncode, COMPILER_ERRORS, 'compiler')}",
            f"Generated code:       {code_path}",
        ]
        if comp_stderr:
            details.append(f"Compiler stderr:\n{comp_stderr}")
        return TestResult(
            test_name,
            False,
            "compiler",
            f"Compiler returned {describe_rc(comp_proc.returncode, COMPILER_ERRORS, 'compiler')}",
            "\n".join(details),
        )

    # Negative compiler test passed; skip interpretation
    if expected_comp_rc != 0:
        cleanup_if_needed()
        return TestResult(
            test_name,
            True,
            "ok",
            f"Expected compiler error {describe_rc(expected_comp_rc, COMPILER_ERRORS, 'compiler')}",
        )

    # 2. Run interpreter: ic26int "%.code" < "%.in" > "%_res.out"
    stdin_ctx = in_path.open("rb") if in_path.exists() else subprocess.DEVNULL
    try:
        if isinstance(stdin_ctx, int):
            with res_out_path.open("wb") as fout:
                int_proc = subprocess.run(
                    [str(interpreter), str(code_path)],
                    stdin=stdin_ctx,
                    stdout=fout,
                    stderr=subprocess.PIPE,
                    timeout=timeout,
                )
        else:
            with stdin_ctx as fin, res_out_path.open("wb") as fout:
                int_proc = subprocess.run(
                    [str(interpreter), str(code_path)],
                    stdin=fin,
                    stdout=fout,
                    stderr=subprocess.PIPE,
                    timeout=timeout,
                )
    except subprocess.TimeoutExpired:
        return TestResult(
            test_name,
            False,
            "interpreter",
            f"Interpreter timed out after {timeout:.1f}s (possible infinite loop)",
            f"Generated code: {code_path}",
        )

    int_stderr = int_proc.stderr.decode("utf-8", errors="replace").strip()

    if int_proc.returncode != expected_int_rc:
        details = [
            f"Expected interpreter rc: {describe_rc(expected_int_rc, INTERPRETER_ERRORS, 'interpreter')}",
            f"Actual interpreter rc:   {describe_rc(int_proc.returncode, INTERPRETER_ERRORS, 'interpreter')}",
            f"Generated code:          {code_path}",
            f"Actual output:           {res_out_path}",
        ]
        if int_stderr:
            details.append(f"Interpreter stderr:\n{int_stderr}")
        return TestResult(
            test_name,
            False,
            "interpreter",
            f"Interpreter returned {describe_rc(int_proc.returncode, INTERPRETER_ERRORS, 'interpreter')}",
            "\n".join(details),
        )

    # Negative runtime test passed; compare stdout only if %.out exists
    if expected_int_rc != 0 and not out_path.exists():
        cleanup_if_needed()
        return TestResult(
            test_name,
            True,
            "ok",
            f"Expected interpreter error {describe_rc(expected_int_rc, INTERPRETER_ERRORS, 'interpreter')}",
        )

    # 3. Compare %_res.out to %.out
    if not out_path.exists():
        return TestResult(
            test_name,
            False,
            "setup",
            f"Missing expected output file: {out_path}",
            f"Generated code: {code_path}\nActual output:  {res_out_path}",
        )

    expected_bytes = out_path.read_bytes()
    actual_bytes = res_out_path.read_bytes()

    if actual_bytes != expected_bytes:
        diff = format_diff(expected_bytes, actual_bytes, str(out_path), str(res_out_path))
        details = (
            f"Generated code: {code_path}\n"
            f"Actual output:  {res_out_path}\n"
            f"{diff}"
        )
        return TestResult(test_name, False, "output", "Output mismatch", details)

    cleanup_if_needed()
    return TestResult(test_name, True, "ok", "OK")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Black-box test runner for ifj26_compiler.")
    parser.add_argument(
        "tests",
        nargs="*",
        type=Path,
        help="Optional specific .scala test files to run (defaults to all tests in --tests-dir).",
    )
    parser.add_argument(
        "-c", "--compiler",
        default="./ifj26_compiler",
        help="Path to compiler executable (default: ./ifj26_compiler).",
    )
    parser.add_argument(
        "-i", "--interpreter",
        default="ic26int",
        help="Path or command name for interpreter (default: ./ic26int or ic26int in PATH).",
    )
    parser.add_argument(
        "-d", "--tests-dir",
        type=Path,
        default=Path("tests/black_box"),
        help="Directory containing .scala/.in/.out files (default: tests/black_box).",
    )
    parser.add_argument(
        "-a", "--artifacts-dir",
        type=Path,
        default=Path("tests/black_box_artifacts"),
        help="Directory for generated .code and _res.out files (default: tests/black_box_artifacts).",
    )
    parser.add_argument(
        "-t", "--timeout",
        type=float,
        default=5.0,
        help="Per-stage timeout in seconds (default: 5.0).",
    )
    parser.add_argument(
        "-k", "--keep",
        action="store_true",
        help="Keep .code and _res.out files even for passing tests (failed tests always keep them).",
    )
    parser.add_argument(
        "--no-color",
        action="store_true",
        help="Disable ANSI color output.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    c = Color(enabled=(not args.no_color and sys.stdout.isatty()))

    compiler = resolve_executable(args.compiler)
    if compiler is None:
        print(f"{c.red}ERROR:{c.reset} Compiler not found or not executable: {args.compiler}", file=sys.stderr)
        return 2

    interpreter = resolve_executable(args.interpreter)
    if interpreter is None and args.interpreter == "ic26int":
        interpreter = resolve_executable("./ic26int")
    if interpreter is None:
        print(f"{c.red}ERROR:{c.reset} Interpreter not found or not executable: {args.interpreter}", file=sys.stderr)
        return 2

    if args.tests:
        scala_files = [p.resolve() for p in args.tests]
    else:
        if not args.tests_dir.is_dir():
            print(f"{c.red}ERROR:{c.reset} Tests directory not found: {args.tests_dir}", file=sys.stderr)
            return 2
        scala_files = sorted(p.resolve() for p in args.tests_dir.rglob("*.scala"))

    if not scala_files:
        print(f"{c.yellow}WARNING:{c.reset} No .scala test files found in {args.tests_dir}", file=sys.stderr)
        return 2

    tests_root = args.tests_dir.resolve()
    artifacts_root = args.artifacts_dir.resolve()

    results: list[TestResult] = []
    for scala_file in scala_files:
        res = run_single_test(
            scala_path=scala_file,
            tests_root=tests_root,
            artifacts_root=artifacts_root,
            compiler=compiler,
            interpreter=interpreter,
            timeout=args.timeout,
            keep_artifacts=args.keep,
        )
        results.append(res)

        if res.passed:
            print(f"{c.green}[PASS]{c.reset} {res.name} {c.dim}({res.summary}){c.reset}")
        else:
            tag = res.stage.upper()
            print(f"{c.red}[FAIL:{tag}]{c.reset} {c.bold}{res.name}{c.reset} — {res.summary}")
            if res.details:
                for line in res.details.splitlines():
                    print(f"    {line}")

    passed = sum(1 for r in results if r.passed)
    failed = len(results) - passed

    print()
    summary_color = c.green if failed == 0 else c.red
    print(f"{summary_color}{c.bold}Summary: {passed}/{len(results)} passed, {failed} failed{c.reset}")

    if failed > 0:
        by_stage: dict[str, int] = {}
        for r in results:
            if not r.passed:
                by_stage[r.stage] = by_stage.get(r.stage, 0) + 1
        breakdown = ", ".join(f"{stage}: {count}" for stage, count in sorted(by_stage.items()))
        print(f"Failure breakdown: {breakdown}")

    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())