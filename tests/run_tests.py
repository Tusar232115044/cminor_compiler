#!/usr/bin/env python3
import os
import platform
import random
import shutil
import stat
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COMPILER = os.path.join(ROOT, "cminorcc")

IS_LINUX_X86_64 = (
    platform.system() == "Linux"
    and platform.machine() in ("x86_64", "amd64")
)
IS_MAC_ARM64 = (
    platform.system() == "Darwin"
    and platform.machine() == "arm64"
)

# ---------------------------------------------------------------------------
# 30 Positive Test Cases (all must compile, assemble, link, and exit with 0)
# ---------------------------------------------------------------------------
POSITIVE_TESTS = [
    ("pos_01_appendix_b1_precedence_comments", """
int main(void) {
    // A directive-looking #include is just a comment.
    int a = 10 /* a non-nested block comment */;
    int/**/b = 2;
    int total = a + b * 3;
    if (total != 16) return 1;
    return 0;
}
"""),
    ("pos_02_appendix_b2_prototype_recursion", """
int fact(int n);

int main(void) {
    if (fact(5) != 120) return 1;
    return 0;
}

int fact(int n) {
    if (n <= 1) return 1;
    return n * fact(n - 1);
}
"""),
    ("pos_03_appendix_b3_loops_shadow_shortcircuit", """
int main(void) {
    int sum = 0;
    int touched = 0;
    for (int i = 1; i <= 5; i = i + 1) {
        if (i == 3) continue;
        { int sum = 9; sum = sum + 1; }
        sum = sum + i;
    }
    if (0 && (touched = 1)) return 1;
    if (1 || (touched = 2)) { ; }
    if (sum != 12) return 1;
    if (touched != 0) return 1;
    return 0;
}
"""),
    ("pos_04_appendix_b4_void_and_args", """
void noop(void) { return; }
int add(int a, int b) { return a + b; }
int main(void) {
    noop();
    if (add(19, 23) != 42) return 1;
    return 0;
}
"""),
    ("pos_05_minimal_main", """
int main(void) {
    return 0;
}
"""),
    ("pos_06_arithmetic_and_unary", """
int main(void) {
    int a = +15;
    int b = -4;
    if (a + b != 11) return 1;
    if (a - b != 19) return 2;
    if (a * b != -60) return 3;
    if (-(-a) != 15) return 4;
    return 0;
}
"""),
    ("pos_07_signed_div_and_mod_trunc_zero", """
int main(void) {
    int a = -7;
    int b = 2;
    int q = a / b;
    int r = a % b;
    if (q != -3) return 1;
    if (r != -1) return 2;
    if (a != q * b + r) return 3;
    if (7 / -2 != -3) return 4;
    if (7 % -2 != 1) return 5;
    return 0;
}
"""),
    ("pos_08_precedence_and_parens", """
int main(void) {
    int x = (2 + 3) * (4 - 1) - 10 / 2;
    if (x != 10) return 1;
    int y = 20 - 5 - 3;
    if (y != 12) return 2;
    int z = 24 / 4 / 2;
    if (z != 3) return 3;
    return 0;
}
"""),
    ("pos_09_relational_and_equality_norm", """
int main(void) {
    if ((3 < 5) != 1) return 1;
    if ((5 < 3) != 0) return 2;
    if ((4 <= 4) != 1) return 3;
    if ((5 > 2) != 1) return 4;
    if ((2 >= 3) != 0) return 5;
    if ((7 == 7) != 1) return 6;
    if ((7 != 7) != 0) return 7;
    return 0;
}
"""),
    ("pos_10_logical_not_and_bool_norm", """
int main(void) {
    if (!0 != 1) return 1;
    if (!5 != 0) return 2;
    if (!(-3) != 0) return 3;
    if ((5 && 7) != 1) return 4;
    if ((5 && 0) != 0) return 5;
    if ((0 || 9) != 1) return 6;
    if ((0 || 0) != 0) return 7;
    return 0;
}
"""),
    ("pos_11_short_circuit_with_side_effects", """
int bump(int x) {
    return x + 1;
}
int main(void) {
    int flag = 0;
    int a = 1 && (flag = bump(flag));
    if (a != 1 || flag != 1) return 1;
    int b = 0 && (flag = 99);
    if (b != 0 || flag != 1) return 2;
    int c = 1 || (flag = 88);
    if (c != 1 || flag != 1) return 3;
    int d = 0 || (flag = 42);
    if (d != 1 || flag != 42) return 4;
    return 0;
}
"""),
    ("pos_12_right_assoc_chained_assignment", """
int main(void) {
    int a = 0;
    int b = 0;
    int c = 0;
    a = b = c = 7;
    if (a != 7 || b != 7 || c != 7) return 1;
    return 0;
}
"""),
    ("pos_13_parenthesized_lvalue_assign", """
int main(void) {
    int x = 1;
    (x) = 10;
    ((x)) = x + 5;
    if (x != 15) return 1;
    return 0;
}
"""),
    ("pos_14_left_to_right_eval_order", """
int main(void) {
    int x = 1;
    int r = (x = x + 2) + (x = x * 10);
    // Left operand sets x=3 (yields 3), right operand sets x=30 (yields 30), sum = 33
    if (r != 33 || x != 30) return 1;
    return 0;
}
"""),
    ("pos_15_dangling_else_binding", """
int main(void) {
    int res = 0;
    if (0)
        if (1)
            res = 1;
        else
            res = 2;
    if (res != 0) return 1;

    if (1)
        if (0)
            res = 3;
        else
            res = 4;
    if (res != 4) return 2;
    return 0;
}
"""),
    ("pos_16_while_break_continue", """
int main(void) {
    int i = 0;
    int sum = 0;
    while (i < 10) {
        i = i + 1;
        if (i % 2 == 0) continue;
        if (i > 7) break;
        sum = sum + i;
    }
    // 1 + 3 + 5 + 7 = 16
    if (sum != 16) return 1;
    return 0;
}
"""),
    ("pos_17_for_optional_clauses", """
int main(void) {
    int i = 0;
    int total = 0;
    for (;;) {
        if (i == 5) break;
        total = total + i;
        i = i + 1;
    }
    if (total != 10) return 1;

    int k = 0;
    for (; k < 4; ) {
        k = k + 1;
    }
    if (k != 4) return 2;
    return 0;
}
"""),
    ("pos_18_for_expr_init_and_nested_loops", """
int main(void) {
    int i = 0;
    int count = 0;
    for (i = 0; i < 4; i = i + 1) {
        for (int j = 0; j < 4; j = j + 1) {
            if (j == 2) break;
            count = count + 1;
        }
    }
    if (count != 8) return 1;
    return 0;
}
"""),
    ("pos_19_six_parameters_and_call_order", """
int combine(int a, int b, int c, int d, int e, int f) {
    return a * 1 + b * 2 + c * 3 + d * 4 + e * 5 + f * 6;
}
int main(void) {
    int v = combine(1, 2, 3, 4, 5, 6);
    // 1 + 4 + 9 + 16 + 25 + 36 = 91
    if (v != 91) return 1;
    int x = 1;
    int w = combine((x = x + 1), (x = x + 1), (x = x + 1), 0, 0, 0);
    // args: 2, 3, 4 => 2*1 + 3*2 + 4*3 = 20
    if (w != 20 || x != 4) return 2;
    return 0;
}
"""),
    ("pos_20_mutual_recursion", """
int is_even(int n);
int is_odd(int n);

int is_even(int n) {
    if (n == 0) return 1;
    return is_odd(n - 1);
}

int is_odd(int n) {
    if (n == 0) return 0;
    return is_even(n - 1);
}

int main(void) {
    if (!is_even(10)) return 1;
    if (!is_odd(9)) return 2;
    if (is_even(7)) return 3;
    return 0;
}
"""),
    ("pos_21_unnamed_prototype_params", """
int sub3(int, int, int);

int main(void) {
    if (sub3(20, 5, 3) != 12) return 1;
    return 0;
}

int sub3(int a, int b, int c) {
    return a - b - c;
}
"""),
    ("pos_22_void_implicit_fallthrough", """
void do_nothing(int x) {
    int y = x + 1;
    if (y > 10) return;
    ;
}

int main(void) {
    do_nothing(5);
    do_nothing(20);
    return 0;
}
"""),
    ("pos_23_deep_shadowing_and_for_scope", """
int main(void) {
    int x = 100;
    {
        int x = 50;
        {
            int x = 25;
            if (x != 25) return 1;
        }
        if (x != 50) return 2;
    }
    for (int x = 0; x < 3; x = x + 1) {
        if (x > 2) return 3;
    }
    if (x != 100) return 4;
    return 0;
}
"""),
    ("pos_24_uninitialized_decl_then_assign", """
int main(void) {
    int x;
    int y;
    x = 12;
    y = 30;
    if (x + y != 42) return 1;
    return 0;
}
"""),
    ("pos_25_max_int_literal", """
int main(void) {
    int m = 2147483647;
    if (m - 2147483647 != 0) return 1;
    int z = 0;
    if (z != 0) return 2;
    return 0;
}
"""),
    ("pos_26_comments_with_directives_and_tokens", """
/* #include <stdio.h>
   %:define FOO 1
   \\\\ backslash inside comment is fine */
int/*a*/add1(/*b*/int/*c*/x/*d*/)/*e*/{
    // %:pragma something
    return x + 1;
}
int main(void) {
    if (add1(41) != 42) return 1;
    return 0;
}
"""),
    ("pos_27_crlf_line_endings",
     "int main(void) {\r\n    int a = 7;\r\n    int b = 6;\r\n    if (a * b != 42) return 1;\r\n    return 0;\r\n}\r\n"),
    ("pos_28_fibonacci_recursion", """
int fib(int n) {
    if (n <= 1) return n;
    return fib(n - 1) + fib(n - 2);
}
int main(void) {
    if (fib(10) != 55) return 1;
    return 0;
}
"""),
    ("pos_29_gcd_loop", """
int gcd(int a, int b) {
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}
int main(void) {
    if (gcd(48, 18) != 6) return 1;
    return 0;
}
"""),
    ("pos_30_early_return_and_nested_calls", """
int double_val(int x) { return x * 2; }
int inc(int x) { return x + 1; }
int check(int n) {
    if (n < 0) return -1;
    if (n == 0) return 0;
    return double_val(inc(n));
}
int main(void) {
    if (check(-5) != -1) return 1;
    if (check(0) != 0) return 2;
    if (check(9) != 20) return 3;
    return 0;
}
"""),
]

# ---------------------------------------------------------------------------
# 30 Negative Test Cases (must fail with exit 1 and expected error category)
# ---------------------------------------------------------------------------
NEGATIVE_TESTS = [
    ("neg_01_hash_include", "#include <stdio.h>\nint main(void) { return 0; }\n",
     "UNSUPPORTED_PREPROCESSING_DIRECTIVE"),
    ("neg_02_digraph_directive", "%:define X 5\nint main(void) { return 0; }\n",
     "UNSUPPORTED_PREPROCESSING_DIRECTIVE"),
    ("neg_03_line_splicing_lf", "int main(void) { \\\n return 0; }\n",
     "UNSUPPORTED_LINE_SPLICING"),
    ("neg_04_line_splicing_crlf", "int main(void) { \\\r\n return 0; }\r\n",
     "UNSUPPORTED_LINE_SPLICING"),
    ("neg_05_unterminated_block_comment", "int main(void) { /* oops return 0; }\n",
     "LEXICAL_ERROR"),
    ("neg_06_hex_literal", "int main(void) { int x = 0x10; return x; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_07_literal_overflow", "int main(void) { int x = 2147483648; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_08_leading_zero_octal", "int main(void) { int x = 012; return x; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_09_leading_zero_00", "int main(void) { int x = 00; return x; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_10_float_literal", "int main(void) { int x = 1.5; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_11_int_suffix", "int main(void) { int x = 4u; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_12_string_literal", 'int main(void) { "hello"; return 0; }\n',
     "UNSUPPORTED_FEATURE"),
    ("neg_13_char_literal", "int main(void) { int c = 'a'; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_14_increment_op", "int main(void) { int x = 2; x++; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_15_compound_assign", "int main(void) { int x = 2; x += 1; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_16_shift_and_ternary", "int main(void) { int x = 1 << 2; return x; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_17_unsupported_type_float", "int main(void) { float x; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_18_array_decl", "int main(void) { int x[2]; return 0; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_19_global_var", "int g = 5;\nint main(void) { return g; }\n",
     "UNSUPPORTED_FEATURE"),
    ("neg_20_empty_parens_func", "int main() { return 0; }\n",
     "SYNTAX_ERROR"),
    ("neg_21_bare_decl_in_if", "int main(void) { if (1) int x = 1; return 0; }\n",
     "SYNTAX_ERROR"),
    ("neg_22_duplicate_local", "int main(void) { int x = 5; int x = 6; return x; }\n",
     "NAME_ERROR"),
    ("neg_23_undeclared_var", "int main(void) { return y; }\n",
     "NAME_ERROR"),
    ("neg_24_for_var_out_of_scope", "int main(void) { for (int i = 0; i < 2; i = i + 1) { ; } return i; }\n",
     "NAME_ERROR"),
    ("neg_25_undefined_function", "int f(void);\nint main(void) { return 0; }\n",
     "NAME_ERROR"),
    ("neg_26_wrong_arg_count", "int add(int a, int b) { return a + b; }\nint main(void) { return add(1); }\n",
     "CALL_ERROR"),
    ("neg_27_too_many_params", "int f(int a,int b,int c,int d,int e,int f2,int g) { return a; }\nint main(void) { return 0; }\n",
     "CALL_ERROR"),
    ("neg_28_void_as_value", "void v(void) { return; }\nint main(void) { int x = v(); return 0; }\n",
     "TYPE_ERROR"),
    ("neg_29_assign_non_lvalue", "int main(void) { int x = 1; (x + 1) = 2; return 0; }\n",
     "TYPE_ERROR"),
    ("neg_30_break_outside_loop", "int main(void) { break; return 0; }\n",
     "CONTROL_FLOW_ERROR"),
    ("neg_31_continue_outside_loop", "int main(void) { continue; return 0; }\n",
     "CONTROL_FLOW_ERROR"),
    ("neg_32_missing_final_return", "int main(void) { if (1) return 0; }\n",
     "RETURN_ERROR"),
    ("neg_33_empty_return_in_int", "int main(void) { return; }\n",
     "RETURN_ERROR"),
    ("neg_34_value_return_in_void", "void f(void) { return 1; }\nint main(void) { f(); return 0; }\n",
     "RETURN_ERROR"),
    ("neg_35_wrong_main_sig", "void main(void) { return; }\n",
     "TYPE_ERROR"),
]


def run_cmd(cmd, env=None, timeout=5):
    return subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        env=env,
        timeout=timeout,
    )


def test_positive(tmpdir):
    passed = 0
    failed = []
    for name, code in POSITIVE_TESTS:
        cm_path = os.path.join(tmpdir, f"{name}.cm")
        with open(cm_path, "wb") as f:
            f.write(code.encode("ascii"))

        # 1. Always verify default Linux x86-64 (.s) generation succeeds
        linux_s = os.path.join(tmpdir, f"{name}_linux.s")
        res = run_cmd([COMPILER, cm_path, "-o", linux_s])
        if res.returncode != 0 or not os.path.exists(linux_s):
            failed.append((name, f"default compile failed rc={res.returncode}: {res.stderr.strip()}"))
            continue

        # 2. Assemble, link, and execute natively (Linux x86-64 or macOS ARM64)
        if IS_LINUX_X86_64:
            obj = os.path.join(tmpdir, f"{name}.o")
            exe = os.path.join(tmpdir, f"{name}.out")
            r_as = run_cmd(["gcc", "-c", linux_s, "-o", obj])
            r_ld = run_cmd(["gcc", "-no-pie", obj, "-o", exe]) if r_as.returncode == 0 else r_as
            if r_ld.returncode != 0:
                failed.append((name, f"gcc assemble/link failed: {r_ld.stderr.strip()}"))
                continue
            r_run = run_cmd([exe])
            if r_run.returncode != 0:
                failed.append((name, f"executable exited with {r_run.returncode}, expected 0"))
                continue
        elif IS_MAC_ARM64:
            mac_s = os.path.join(tmpdir, f"{name}_mac.s")
            obj = os.path.join(tmpdir, f"{name}_mac.o")
            exe = os.path.join(tmpdir, f"{name}_mac.out")
            env = os.environ.copy()
            env["CMINOR_QBE_TARGET"] = "arm64_apple"
            r_c = run_cmd([COMPILER, cm_path, "-o", mac_s], env=env)
            if r_c.returncode != 0:
                failed.append((name, f"mac compile failed: {r_c.stderr.strip()}"))
                continue
            r_as = run_cmd(["cc", "-c", mac_s, "-o", obj])
            r_ld = run_cmd(["cc", obj, "-o", exe]) if r_as.returncode == 0 else r_as
            if r_ld.returncode != 0:
                failed.append((name, f"cc assemble/link failed: {r_ld.stderr.strip()}"))
                continue
            r_run = run_cmd([exe])
            if r_run.returncode != 0:
                failed.append((name, f"executable exited with {r_run.returncode}, expected 0"))
                continue

        passed += 1
    return passed, failed


def test_negative(tmpdir):
    passed = 0
    failed = []
    for name, code, expected_diag in NEGATIVE_TESTS:
        cm_path = os.path.join(tmpdir, f"{name}.cm")
        out_s = os.path.join(tmpdir, f"{name}.s")
        with open(cm_path, "wb") as f:
            f.write(code.encode("utf-8"))

        res = run_cmd([COMPILER, cm_path, "-o", out_s])
        if res.returncode != 1:
            failed.append((name, f"expected rc=1, got rc={res.returncode}, stderr={res.stderr.strip()}"))
            continue
        if expected_diag not in res.stderr:
            failed.append((name, f"expected '{expected_diag}' in stderr, got: {res.stderr.strip()}"))
            continue
        if os.path.exists(out_s):
            failed.append((name, "unexpected .s file created on failing compile"))
            continue
        passed += 1
    return passed, failed


def test_limits_and_minima(tmpdir):
    failed = []
    # 1. >= 32 KiB valid input & >= 4,000 tokens
    lines = ["int main(void) {", "    int s = 0;"]
    for i in range(600):
        lines.append(f"    s = s + 1 + 0 + 0 + 0 + 0; /* padding comment {i:04d} */")
    lines.append("    if (s != 600) return 1;")
    lines.append("    return 0;")
    lines.append("}")
    big_code = "\n".join(lines) + "\n"
    assert len(big_code) >= 32768
    big_path = os.path.join(tmpdir, "limit_big.cm")
    big_s = os.path.join(tmpdir, "limit_big.s")
    with open(big_path, "w") as f:
        f.write(big_code)
    r = run_cmd([COMPILER, big_path, "-o", big_s])
    if r.returncode != 0:
        failed.append(("limit_32kib_4000tok", r.stderr.strip()))

    # 2. 16 levels of block nesting and 16 levels of expression nesting
    nested_expr = "(" * 20 + "1" + ")" * 20
    nested_code = "int main(void) {\n" + "{\n" * 20 + f"int x = {nested_expr};\n" + "}\n" * 20 + "return 0;\n}\n"
    p = os.path.join(tmpdir, "limit_nest.cm")
    with open(p, "w") as f:
        f.write(nested_code)
    r = run_cmd([COMPILER, "--check", p])
    if r.returncode != 0:
        failed.append(("limit_nesting_20", r.stderr.strip()))

    # 3. 32 user-defined functions with 6 params each + 64 locals in one block + 2048+ char line
    fn_lines = []
    for i in range(33):
        fn_lines.append(f"int f{i}(int a, int b, int c, int d, int e, int f) {{ return a + b + c + d + e + f; }}")
    fn_lines.append("int main(void) {")
    for i in range(66):
        fn_lines.append(f"    int loc_{i} = {i};")
    long_line = "    int big = " + " + ".join(["1"] * 600) + ";"
    assert len(long_line) >= 2048
    fn_lines.append(long_line)
    fn_lines.append("    if (f32(1, 2, 3, 4, 5, 6) != 21) return 1;")
    fn_lines.append("    return loc_0;")
    fn_lines.append("}")
    p2 = os.path.join(tmpdir, "limit_defs_locals_line.cm")
    s2 = os.path.join(tmpdir, "limit_defs_locals_line.s")
    with open(p2, "w") as f:
        f.write("\n".join(fn_lines) + "\n")
    r = run_cmd([COMPILER, p2, "-o", s2])
    if r.returncode != 0:
        failed.append(("limit_32fns_64locals_2048line", r.stderr.strip()))

    return 3 - len(failed), failed


def test_driver_and_preservation(tmpdir):
    failed = []
    sample = os.path.join(tmpdir, "driver_sample.cm")
    with open(sample, "w") as f:
        f.write("int main(void) { int a = 3; return a - 3; }\n")

    # Info flags
    for flag in ("--help", "--version", "--capabilities"):
        r = run_cmd([COMPILER, flag])
        if r.returncode != 0 or not r.stdout.strip():
            failed.append((f"cli_{flag}", f"rc={r.returncode}"))

    # Stage dumps & determinism check (CM-NFR-004)
    for flag in ("--dump-tokens", "--dump-ast", "--dump-symbols", "--dump-ir", "--emit-backend-ir"):
        r1 = run_cmd([COMPILER, flag, sample])
        r2 = run_cmd([COMPILER, flag, sample])
        if r1.returncode != 0 or r1.stdout != r2.stdout or not r1.stdout.strip():
            failed.append((f"determinism_{flag}", f"rc={r1.returncode}"))

    # --check creates no .s
    default_s = os.path.join(tmpdir, "driver_sample.s")
    r = run_cmd([COMPILER, "--check", sample])
    if r.returncode != 0 or os.path.exists(default_s):
        failed.append(("cli_check", f"rc={r.returncode}"))

    # Invalid CLI combinations -> exit 2
    bad_clis = [
        [COMPILER],
        [COMPILER, "--unknown-flag", sample],
        [COMPILER, "--dump-tokens", "--dump-ast", sample],
        [COMPILER, "--check", "-o", default_s, sample],
        [COMPILER, "--backend=llvm", sample],
        [COMPILER, sample, sample],
    ]
    for idx, cmd in enumerate(bad_clis):
        r = run_cmd(cmd)
        if r.returncode != 2:
            failed.append((f"bad_cli_{idx}", f"expected rc=2, got {r.returncode}"))

    # Backend failure preserves existing .s (CM-CG-007)
    existing_s = os.path.join(tmpdir, "preserve.s")
    with open(existing_s, "w") as f:
        f.write("ORIGINAL_CONTENT\n")
    env = os.environ.copy()
    env["CMINOR_QBE_BIN"] = "nonexistent_qbe_binary_xyz"
    r = run_cmd([COMPILER, sample, "-o", existing_s], env=env)
    with open(existing_s, "r") as f:
        after = f.read()
    if r.returncode != 1 or "BACKEND_ERROR" not in r.stderr or after != "ORIGINAL_CONTENT\n":
        failed.append(("preserve_on_backend_error", f"rc={r.returncode}, stderr={r.stderr.strip()}"))

    # Unwritable directory -> IO_ERROR
    ro_dir = os.path.join(tmpdir, "ro_dir")
    os.mkdir(ro_dir)
    os.chmod(ro_dir, stat.S_IRUSR | stat.S_IXUSR)
    try:
        unwritable_s = os.path.join(ro_dir, "out.s")
        r = run_cmd([COMPILER, sample, "-o", unwritable_s])
        if r.returncode != 1 or "IO_ERROR" not in r.stderr:
            failed.append(("unwritable_dir_io_error", f"rc={r.returncode}, stderr={r.stderr.strip()}"))
    finally:
        os.chmod(ro_dir, stat.S_IRWXU)

    return 15 - len(failed), failed


def test_fuzz_robustness(tmpdir):
    rng = random.Random(20261009)
    base_corpus = [
        "int main(void) { int a = 1; return a; }",
        "int f(int x) { if (x) return x; return 0; } int main(void) { return f(1); }",
        "int main(void) { for (int i = 0; i < 3; i = i + 1) { break; } return 0; }",
    ]
    special_malformed = [
        "",
        "   \n\t\r\n",
        "/* unterminated",
        "#include <a.h>\n",
        "int main(void) { " + "(" * 400 + "1" + ")" * 400 + "; return 0; }",
        "int main(void) { " + "{" * 400 + "}" * 400 + " return 0; }",
        "\x00\x01\x02\xff\xfe",
        "int 123abc = @@@;",
        "int main(void) { return 999999999999999999999999999999; }",
        "void f(int a, int b, int c) { return;;; } /*",
    ]

    cases = list(special_malformed)
    alphabet = "abcdefghijklmnopqrstuvwxyz0123456789 (){};,+-*/%<>=!&|#\\/*\"'\n\r\t?:"
    while len(cases) < 120:
        src = rng.choice(base_corpus)
        arr = list(src)
        for _ in range(rng.randint(1, 8)):
            op = rng.randint(0, 3)
            if op == 0 and arr:
                del arr[rng.randrange(len(arr))]
            elif op == 1:
                arr.insert(rng.randrange(len(arr) + 1), rng.choice(alphabet))
            elif op == 2 and arr:
                arr[rng.randrange(len(arr))] = rng.choice(alphabet)
            else:
                i = rng.randrange(len(arr) + 1)
                j = rng.randrange(len(arr) + 1)
                arr = arr[:min(i, j)] + arr[max(i, j):]
        cases.append("".join(arr))

    failed = []
    for idx, text in enumerate(cases):
        p = os.path.join(tmpdir, f"fuzz_{idx:03d}.cm")
        out_s = os.path.join(tmpdir, f"fuzz_{idx:03d}.s")
        with open(p, "wb") as f:
            f.write(text.encode("latin-1", errors="replace"))
        try:
            r = run_cmd([COMPILER, p, "-o", out_s], timeout=5)
            # Must exit cleanly with 0 or 1 (never negative signal crash or hang)
            if r.returncode not in (0, 1):
                failed.append((f"fuzz_{idx:03d}", f"crashed with rc={r.returncode}"))
        except subprocess.TimeoutExpired:
            failed.append((f"fuzz_{idx:03d}", "timed out (>5s)"))

    return len(cases) - len(failed), len(cases), failed


def main():
    if not os.path.exists(COMPILER):
        print(f"ERROR: compiler binary not found at {COMPILER}. Run 'make' first.")
        sys.exit(1)

    env_label = "Linux x86-64 (native ELF run)" if IS_LINUX_X86_64 else (
        "macOS ARM64 (default amd64_sysv .s + arm64_apple native run)" if IS_MAC_ARM64
        else f"{platform.system()} {platform.machine()} (amd64_sysv .s check)"
    )
    print(f"=== C Minor Compiler Verification Suite ===")
    print(f"Environment: {env_label}\n")

    tmpdir = tempfile.mkdtemp(prefix="cminor_tests_")
    total_fail = 0
    try:
        pos_ok, pos_fail = test_positive(tmpdir)
        print(f"[Positive Tests]     {pos_ok}/{len(POSITIVE_TESTS)} passed")
        for n, msg in pos_fail:
            print(f"  FAIL {n}: {msg}")
        total_fail += len(pos_fail)

        neg_ok, neg_fail = test_negative(tmpdir)
        print(f"[Negative Tests]     {neg_ok}/{len(NEGATIVE_TESTS)} passed")
        for n, msg in neg_fail:
            print(f"  FAIL {n}: {msg}")
        total_fail += len(neg_fail)

        lim_ok, lim_fail = test_limits_and_minima(tmpdir)
        print(f"[Limit/Minima Tests] {lim_ok}/3 passed")
        for n, msg in lim_fail:
            print(f"  FAIL {n}: {msg}")
        total_fail += len(lim_fail)

        cli_ok, cli_fail = test_driver_and_preservation(tmpdir)
        print(f"[CLI/Driver/Atomic]  {cli_ok}/15 passed")
        for n, msg in cli_fail:
            print(f"  FAIL {n}: {msg}")
        total_fail += len(cli_fail)

        fz_ok, fz_total, fz_fail = test_fuzz_robustness(tmpdir)
        print(f"[Fuzz Robustness]    {fz_ok}/{fz_total} passed (5s timeout)")
        for n, msg in fz_fail:
            print(f"  FAIL {n}: {msg}")
        total_fail += len(fz_fail)
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)

    print("\n" + ("ALL TESTS PASSED!" if total_fail == 0 else f"FAILED: {total_fail} test(s)"))
    sys.exit(0 if total_fail == 0 else 1)


if __name__ == "__main__":
    main()