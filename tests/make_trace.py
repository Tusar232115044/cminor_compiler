#!/usr/bin/env python3
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COMPILER = os.path.join(ROOT, "cminorcc")
SAMPLE_CM = os.path.join(ROOT, "tests", "trace_sample.cm")
SAMPLE_S = os.path.join(ROOT, "tests", "trace_sample.s")
OUT_MD = os.path.join(ROOT, "docs", "TRACE_EVIDENCE.md")

SAMPLE_CODE = """int fact(int n);

int main(void) {
    int sum = 0;
    for (int i = 1; i <= 4; i = i + 1) {
        sum = sum + fact(i);
    }
    if (sum != 33) return 1;
    return 0;
}

int fact(int n) {
    if (n <= 1) return 1;
    return n * fact(n - 1);
}
"""

def run(cmd):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

with open(SAMPLE_CM, "w", encoding="utf-8") as f:
    f.write(SAMPLE_CODE)

sections = []
sections.append("# C Minor Compiler - Full Stage Trace Evidence\n")
sections.append("## 1. Source Program (`tests/trace_sample.cm`)\n```c\n" + SAMPLE_CODE + "```\n")

stages = [
    ("2. Tokens (`--dump-tokens`)", "--dump-tokens", "text"),
    ("3. AST (`--dump-ast`)", "--dump-ast", "text"),
    ("4. Symbol Table (`--dump-symbols`)", "--dump-symbols", "text"),
    ("5. Student IR (`--dump-ir`)", "--dump-ir", "text"),
    ("6. QBE Backend IL (`--emit-backend-ir`)", "--emit-backend-ir", "text"),
]

for title, flag, lang in stages:
    res = run([COMPILER, flag, SAMPLE_CM])
    sections.append(f"## {title}\n```{lang}\n{res.stdout}```\n")

res_asm = run([COMPILER, "--backend=qbe", SAMPLE_CM, "-o", SAMPLE_S])
asm_text = ""
if res_asm.returncode == 0 and os.path.exists(SAMPLE_S):
    with open(SAMPLE_S, "r", encoding="utf-8") as f:
        asm_text = f.read()
    os.remove(SAMPLE_S)
sections.append(f"## 7. Generated Linux x86-64 Assembly (`.s`)\n```asm\n{asm_text}```\n")

bad_cases = [
    ("bad_directive.cm", "#include <stdio.h>\nint main(void) { return 0; }\n"),
    ("bad_hex.cm", "int main(void) { int x = 0x10; return x; }\n"),
    ("bad_break.cm", "int main(void) { break; return 0; }\n"),
    ("bad_return.cm", "int main(void) { if (1) return 0; }\n"),
]
diag_out = []
for name, code in bad_cases:
    p = os.path.join("/tmp", name)
    s = os.path.join("/tmp", name + ".s")
    with open(p, "w", encoding="utf-8") as f:
        f.write(code)
    r = run([COMPILER, p, "-o", s])
    diag_out.append(f"$ cminorcc {name} (exit={r.returncode})\n{r.stderr.strip()}\n")
    if os.path.exists(p):
        os.remove(p)

sections.append("## 8. Representative Failure Diagnostics\n```text\n" + "\n".join(diag_out) + "```\n")

with open(OUT_MD, "w", encoding="utf-8") as f:
    f.write("\n".join(sections))

print("OK! Created:", OUT_MD)