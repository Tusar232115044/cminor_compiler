#!/usr/bin/env python3
"""
C Minor Compiler Web UI Server (zero external dependencies).
Works both locally (http://127.0.0.1:8080) and on cloud platforms
like Render / Railway / Codespaces (via PORT env var).
"""
import json
import os
import platform
import shutil
import subprocess
import sys
import tempfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI_DIR = os.path.dirname(os.path.abspath(__file__))
COMPILER = os.path.join(ROOT, "cminorcc")
TEST_RUNNER = os.path.join(ROOT, "tests", "run_tests.py")
MAX_BODY_BYTES = 128 * 1024  # 128 KiB safety cap

IS_LINUX_X86_64 = (
    platform.system() == "Linux"
    and platform.machine() in ("x86_64", "amd64")
)
IS_MAC_ARM64 = (
    platform.system() == "Darwin"
    and platform.machine() == "arm64"
)

SAMPLES = [
    {
        "id": "trace_sample",
        "name": "Loop + Recursion (Trace Sample)",
        "kind": "positive",
        "code": """int fact(int n);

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
    },
    {
        "id": "b1_precedence",
        "name": "Appendix B.1: Precedence & Comments",
        "kind": "positive",
        "code": """int main(void) {
    // A directive-looking #include is just a comment.
    int a = 10 /* a non-nested block comment */;
    int/**/b = 2;
    int total = a + b * 3;
    if (total != 16) return 1;
    return 0;
}
"""
    },
    {
        "id": "b3_loops_shadow",
        "name": "Appendix B.3: Shadowing & Short-Circuit",
        "kind": "positive",
        "code": """int main(void) {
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
"""
    },
    {
        "id": "b4_void_funcs",
        "name": "Appendix B.4: Void & Arguments",
        "kind": "positive",
        "code": """void noop(void) { return; }
int add(int a, int b) { return a + b; }

int main(void) {
    noop();
    if (add(19, 23) != 42) return 1;
    return 0;
}
"""
    },
    {
        "id": "mutual_recursion",
        "name": "Mutual Recursion (Even / Odd)",
        "kind": "positive",
        "code": """int is_even(int n);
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
    return 0;
}
"""
    },
    {
        "id": "err_directive",
        "name": "Error Demo: #include Rejected",
        "kind": "negative",
        "code": """#include <stdio.h>

int main(void) {
    return 0;
}
"""
    },
    {
        "id": "err_hex_op",
        "name": "Error Demo: Hex Literal & ++ Operator",
        "kind": "negative",
        "code": """int main(void) {
    int x = 0x10;
    x++;
    return x;
}
"""
    },
    {
        "id": "err_semantic",
        "name": "Error Demo: Semantic (break & return)",
        "kind": "negative",
        "code": """int main(void) {
    break;
    if (1) return 0;
}
"""
    },
]


def run_cmd(cmd, env=None, timeout=10):
    try:
        r = subprocess.run(
            cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            env=env,
            timeout=timeout,
            cwd=ROOT,
        )
        return r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired:
        return -1, "", "Execution timed out (limit exceeded)."
    except FileNotFoundError as e:
        return 127, "", f"Executable not found: {e}"


def parse_tokens_text(text):
    rows = []
    for line in text.splitlines():
        parts = line.split("\t")
        if len(parts) == 3:
            loc, kind, lexeme = parts
            loc_parts = loc.rsplit(":", 2)
            pos = f"{loc_parts[1]}:{loc_parts[2]}" if len(loc_parts) == 3 else loc
            rows.append({"loc": pos, "kind": kind, "lexeme": lexeme})
    return rows


def compile_pipeline(code, execute=True):
    if not os.path.exists(COMPILER):
        return {
            "ok": False,
            "failed_stage": "setup",
            "diagnostics": f"Compiler binary not found at {COMPILER}. Run 'make' first.",
            "stages": {},
        }

    tmpdir = tempfile.mkdtemp(prefix="cminor_ui_")
    try:
        src_path = os.path.join(tmpdir, "input.cm")
        with open(src_path, "w", encoding="utf-8") as f:
            f.write(code)

        result = {
            "ok": True,
            "failed_stage": None,
            "diagnostics": "",
            "host": f"{platform.system()} {platform.machine()}",
            "stages": {
                "tokens": {"status": "pending", "text": "", "rows": []},
                "ast": {"status": "pending", "text": ""},
                "symbols": {"status": "pending", "text": ""},
                "ir": {"status": "pending", "text": ""},
                "qbe": {"status": "pending", "text": ""},
                "asm": {"status": "pending", "text": ""},
                "run": {"status": "pending", "exit_code": None, "note": ""},
            },
        }

        # 1. Tokens
        rc, out, err = run_cmd([COMPILER, "--dump-tokens", src_path])
        if rc != 0:
            result["ok"] = False
            result["failed_stage"] = "tokens"
            result["diagnostics"] = err.strip() or f"Lexer failed (exit {rc})"
            result["stages"]["tokens"]["status"] = "error"
            return result
        result["stages"]["tokens"]["status"] = "ok"
        result["stages"]["tokens"]["text"] = out
        result["stages"]["tokens"]["rows"] = parse_tokens_text(out)

        # 2. AST
        rc, out, err = run_cmd([COMPILER, "--dump-ast", src_path])
        if rc != 0:
            result["ok"] = False
            result["failed_stage"] = "ast"
            result["diagnostics"] = err.strip() or f"Parser failed (exit {rc})"
            result["stages"]["ast"]["status"] = "error"
            return result
        result["stages"]["ast"]["status"] = "ok"
        result["stages"]["ast"]["text"] = out

        # 3. Symbols
        rc, out, err = run_cmd([COMPILER, "--dump-symbols", src_path])
        if rc != 0:
            result["ok"] = False
            result["failed_stage"] = "symbols"
            result["diagnostics"] = err.strip() or f"Semantic analysis failed (exit {rc})"
            result["stages"]["symbols"]["status"] = "error"
            return result
        result["stages"]["symbols"]["status"] = "ok"
        result["stages"]["symbols"]["text"] = out

        # 4. Student IR
        rc, out, err = run_cmd([COMPILER, "--dump-ir", src_path])
        if rc != 0:
            result["ok"] = False
            result["failed_stage"] = "ir"
            result["diagnostics"] = err.strip() or f"IR generation failed (exit {rc})"
            result["stages"]["ir"]["status"] = "error"
            return result
        result["stages"]["ir"]["status"] = "ok"
        result["stages"]["ir"]["text"] = out

        # 5. QBE IL
        rc, out, err = run_cmd([COMPILER, "--emit-backend-ir", src_path])
        if rc != 0:
            result["ok"] = False
            result["failed_stage"] = "qbe"
            result["diagnostics"] = err.strip() or f"QBE lowering failed (exit {rc})"
            result["stages"]["qbe"]["status"] = "error"
            return result
        result["stages"]["qbe"]["status"] = "ok"
        result["stages"]["qbe"]["text"] = out

        # 6. Linux x86-64 Assembly (.s)
        asm_path = os.path.join(tmpdir, "out.s")
        rc, out, err = run_cmd([COMPILER, "--backend=qbe", src_path, "-o", asm_path])
        if rc != 0 or not os.path.exists(asm_path):
            result["ok"] = False
            result["failed_stage"] = "asm"
            result["diagnostics"] = err.strip() or f"QBE backend failed (exit {rc})"
            result["stages"]["asm"]["status"] = "error"
            return result
        with open(asm_path, "r", encoding="utf-8", errors="replace") as f:
            asm_text = f.read()
        result["stages"]["asm"]["status"] = "ok"
        result["stages"]["asm"]["text"] = asm_text

        # 7. Native execution
        if execute:
            if IS_LINUX_X86_64:
                obj = os.path.join(tmpdir, "out.o")
                exe = os.path.join(tmpdir, "out_bin")
                r1, _, e1 = run_cmd(["gcc", "-c", asm_path, "-o", obj])
                if r1 != 0:
                    result["stages"]["run"]["status"] = "error"
                    result["stages"]["run"]["note"] = f"gcc -c failed: {e1.strip()}"
                else:
                    r2, _, e2 = run_cmd(["gcc", "-no-pie", obj, "-o", exe])
                    if r2 != 0:
                        result["stages"]["run"]["status"] = "error"
                        result["stages"]["run"]["note"] = f"gcc link failed: {e2.strip()}"
                    else:
                        r3, _, e3 = run_cmd([exe], timeout=3)
                        result["stages"]["run"]["status"] = "ok" if r3 == 0 else "warn"
                        result["stages"]["run"]["exit_code"] = r3
                        result["stages"]["run"]["note"] = (
                            "Executed natively as Linux x86-64 ELF binary."
                            + (f" ({e3.strip()})" if e3.strip() else "")
                        )
            elif IS_MAC_ARM64:
                mac_s = os.path.join(tmpdir, "out_mac.s")
                obj = os.path.join(tmpdir, "out_mac.o")
                exe = os.path.join(tmpdir, "out_mac")
                env = os.environ.copy()
                env["CMINOR_QBE_TARGET"] = "arm64_apple"
                rc0, _, e0 = run_cmd([COMPILER, src_path, "-o", mac_s], env=env)
                if rc0 != 0:
                    result["stages"]["run"]["status"] = "error"
                    result["stages"]["run"]["note"] = f"arm64_apple codegen failed: {e0.strip()}"
                else:
                    r1, _, e1 = run_cmd(["cc", "-c", mac_s, "-o", obj])
                    r2, _, e2 = run_cmd(["cc", obj, "-o", exe]) if r1 == 0 else (r1, "", e1)
                    if r2 != 0:
                        result["stages"]["run"]["status"] = "error"
                        result["stages"]["run"]["note"] = f"macOS assemble/link failed: {e2.strip()}"
                    else:
                        r3, _, e3 = run_cmd([exe], timeout=3)
                        result["stages"]["run"]["status"] = "ok" if r3 == 0 else "warn"
                        result["stages"]["run"]["exit_code"] = r3
                        result["stages"]["run"]["note"] = (
                            "Assembly tab shows Linux x86-64 (amd64_sysv). "
                            "Native test run executed on macOS ARM64 via qbe -t arm64_apple."
                        )
            else:
                result["stages"]["run"]["status"] = "skipped"
                result["stages"]["run"]["note"] = "Linux x86-64 assembly generated; native run skipped on this host."

        return result
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)


class UIHandler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        sys.stderr.write("[ui] " + (fmt % args) + "\n")

    def send_json(self, obj, status=200):
        data = json.dumps(obj).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            index_path = os.path.join(UI_DIR, "index.html")
            with open(index_path, "rb") as f:
                data = f.read()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return

        if self.path == "/healthz":
            self.send_json({"status": "ok"})
            return

        if self.path == "/api/samples":
            self.send_json({"samples": SAMPLES})
            return

        if self.path == "/api/capabilities":
            rc1, ver, _ = run_cmd([COMPILER, "--version"])
            rc2, cap, err2 = run_cmd([COMPILER, "--capabilities"])
            self.send_json({
                "ok": rc1 == 0 and rc2 == 0,
                "version": ver.strip(),
                "capabilities": cap if rc2 == 0 else err2,
                "host": f"{platform.system()} {platform.machine()}",
            })
            return

        self.send_error(404, "Not found")

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        if length > MAX_BODY_BYTES:
            self.send_json({"ok": False, "diagnostics": "Request body too large."}, status=413)
            return
        body = self.rfile.read(length) if length > 0 else b"{}"
        try:
            payload = json.loads(body.decode("utf-8"))
        except Exception:
            self.send_json({"ok": False, "diagnostics": "Invalid JSON payload"}, status=400)
            return

        if self.path == "/api/compile":
            code = payload.get("code", "")
            execute = bool(payload.get("execute", True))
            res = compile_pipeline(code, execute=execute)
            self.send_json(res)
            return

        if self.path == "/api/run-tests":
            rc, out, err = run_cmd([sys.executable, TEST_RUNNER], timeout=60)
            self.send_json({
                "ok": rc == 0,
                "exit_code": rc,
                "output": (out + ("\n" + err if err else "")).strip(),
            })
            return

        self.send_error(404, "Not found")


def main():
    port = int(os.environ.get("PORT") or os.environ.get("CMINOR_UI_PORT") or "8080")
    host = os.environ.get("CMINOR_UI_HOST", "0.0.0.0")
    server = ThreadingHTTPServer((host, port), UIHandler)
    print(f"C Minor Compiler Studio running at: http://{host}:{port}")
    print("Press Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")
        server.server_close()


if __name__ == "__main__":
    main()
