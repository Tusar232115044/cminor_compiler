# C Minor Compiler — Requirement Traceability Ledger

Verification run summary (`python3 tests/run_tests.py` + `python3 tests/make_trace.py`):
- Positive tests: **30/30 passed**
- Negative diagnostic tests: **35/35 passed**
- Quality minima / boundary limit tests: **3/3 passed**
- CLI / driver / determinism / atomic-preservation tests: **15/15 passed**
- Mutated / malformed fuzz robustness tests (5s timeout): **120/120 passed**
- Total automated checks passed: **203/203**

| Req ID | Summary | Implementation Pointer | Verification / Evidence | Status |
| :--- | :--- | :--- | :--- | :--- |
| CM-SCP-001 | Accept valid C Minor, reject invalid, preserve behavior | All `src/*.c` | `tests/run_tests.py` (30 pos + 35 neg) | Pass |
| CM-SCP-002 | Student-owned lexer, parser/AST, sema, student IR, lowering | `src/lexer.c`, `parser.c`, `semantics.c`, `ir.c`, `lower_qbe.c` | Code inspection + `docs/TRACE_EVIDENCE.md` | Pass |
| CM-SCP-003 | Single `.cm`/`.c` input; reject directives & line splicing | `src/main.c`, `src/lexer.c` | `neg_01`..`neg_04`, `bad_cli_5` | Pass |
| CM-SCP-004 | Default produces `.s`; external assemble/link/run | `src/main.c` (`run_qbe_backend`) | `test_positive`, `README.md` Linux recipe | Pass |
| CM-SCP-005 | Course C Minor profile (not full ISO C23) | `src/main.c` (`print_capabilities`) | `docs/USER_GUIDE.md`, `neg_06`..`neg_19` | Pass |
| CM-SCP-006 | End-to-end trace with loop & function call | `tests/trace_sample.cm`, `tests/make_trace.py` | `docs/TRACE_EVIDENCE.md` | Pass |
| CM-SCP-007 | Standard public dependencies only; reproducible build | `Makefile`, `README.md` | Clean `make` + `run_tests.py` | Pass |
| EXT-001 | Implemented in C11 with standard libraries | `Makefile`, `src/*.c` | `cc -std=c11 -Wall -Wextra` clean build | Pass |
| EXT-002 | Handwritten lexer & recursive-descent parser | `src/lexer.c`, `src/parser.c` | Code inspection (no 3rd-party C parser) | Pass |
| EXT-003 | Student-owned semantics, IR, and backend-IL emission | `src/semantics.c`, `src/ir.c`, `src/lower_qbe.c` | Code inspection + `--dump-ir` vs `.ssa` | Pass |
| EXT-004 | Approved backend QBE 1.3 (`qbe -t amd64_sysv`) | `src/lower_qbe.c`, `src/main.c` | `qbe -h`, `--capabilities` | Pass |
| EXT-005 | QBE used only for codegen/regalloc/ABI; no opt credit claimed | `src/lower_qbe.c`, `docs/DEVELOPER_REPORT.md` | Inspection | Pass |
| EXT-006 | GCC/assembler never receives `.cm` source | `src/main.c`, `tests/run_tests.py` | `run_tests.py` invokes `gcc` only on `.s`/`.o` | Pass |
| EXT-007 | No preprocessing in C Minor pipeline | `src/lexer.c`, `src/main.c` | `neg_01`, `neg_02` | Pass |
| EXT-008 | Reproducible build & test commands documented | `Makefile`, `README.md`, `tests/run_tests.py` | Recorded tool versions & test outputs | Pass |
| EXT-009 | Third-party & AI assistance disclosed; student ownership | `docs/DEVELOPER_REPORT.md` §3 | Disclosure section + walkthrough prep | Pass |
| EXT-010 | No custom runtime library required | `src/lower_qbe.c` | `pos_01`..`pos_30` link with system startup only | Pass |
| CM-LANG-001 | Signed 32-bit `int` and restricted `void` | `src/parser.c`, `src/semantics.c` | `pos_04`, `neg_17`, `neg_28` | Pass |
| CM-LANG-002 | Exactly one `int main(void)`, no globals, all funcs defined | `src/parser.c`, `src/semantics.c` | `neg_19`, `neg_25`, `neg_35` | Pass |
| CM-LANG-003 | 0..6 `int` params, prototypes, direct/mutual recursion | `src/semantics.c` | `pos_02`, `pos_19`, `pos_20`, `neg_27` | Pass |
| CM-LANG-004 | Single scalar local decl, inner shadowing, `for` scope | `src/parser.c`, `src/semantics.c` | `pos_03`, `pos_23`, `neg_22`, `neg_24` | Pass |
| CM-LANG-005 | `main` exit status is sole compulsory output | `tests/run_tests.py` | `pos_01`..`pos_30` verify exit `0` | Pass |
| CM-LANG-006 | Document exclusions & limits in `--capabilities` | `src/main.c` (`print_capabilities`) | `cli_--capabilities` | Pass |
| CM-LEX-001 | ASCII identifiers, 1-based line/col, C Minor keywords | `src/lexer.c` | `--dump-tokens`, `neg_17` | Pass |
| CM-LEX-002 | Decimal literals `0..2147483647`; reject malformed forms | `src/lexer.c` | `pos_25`, `neg_06`..`neg_11` | Pass |
| CM-LEX-003 | Whitespace, `//`, non-nested `/* */`, token boundaries | `src/lexer.c` | `pos_01`, `pos_26`, `neg_05` | Pass |
| CM-LEX-004 | Longest-match operators; reject unsupported operators | `src/lexer.c` | `neg_14`..`neg_16` | Pass |
| CM-LEX-005 | Reject `#` and `%:` directives outside comments | `src/lexer.c` | `neg_01`, `neg_02`, `pos_26` | Pass |
| CM-LEX-006 | Reject backslash-newline splicing; LF/CRLF; non-ASCII | `src/lexer.c` | `neg_03`, `neg_04`, `pos_27`, `fuzz` | Pass |
| CM-LEX-007 | Controlled errors for strings/chars/unknown tokens | `src/lexer.c` | `neg_12`, `neg_13`, `fuzz` | Pass |
| CM-SYN-001 | Full Appendix A EBNF grammar & precedence | `src/parser.c` | `pos_01`..`pos_30`, `neg_20`, `neg_21` | Pass |
| CM-SYN-002 | Inspectable AST for all compulsory constructs | `src/ast.h`, `src/ast.c` | `--dump-ast`, `docs/TRACE_EVIDENCE.md` | Pass |
| CM-SYN-003 | Retain source spans; deterministic `--dump-ast` | `src/ast.c` | `determinism_--dump-ast` | Pass |
| CM-SYN-004 | Decls only in blocks/`for`-init; closest-`if` `else` | `src/parser.c` | `pos_15`, `neg_21` | Pass |
| CM-SYN-005 | Controlled syntax recovery; never emit `.s` on error | `src/parser.c`, `src/main.c` | `test_negative`, `test_fuzz_robustness` | Pass |
| CM-SEM-001 | File, param, block, and `for` scopes & resolution | `src/semantics.c` | `pos_23`, `--dump-symbols` | Pass |
| CM-SEM-002 | Decl-before-use, uniqueness, shadowing, compat defs | `src/semantics.c` | `neg_22`..`neg_25` | Pass |
| CM-SEM-003 | Annotate `int`/`void` & lvalue; reject invalid uses | `src/semantics.c` | `pos_13`, `neg_28`, `neg_29` | Pass |
| CM-SEM-004 | Call arity, loop-only jumps, returns, `main` signature | `src/semantics.c` | `neg_26`, `neg_30`..`neg_35` | Pass |
| CM-SEM-005 | Report semantic errors before backend; no `.s` emitted | `src/main.c` | `test_negative` checks no `.s` created | Pass |
| CM-SEM-006 | Deterministic `--dump-symbols` with scopes & resolutions | `src/semantics.c` (`dump_symbols`) | `determinism_--dump-symbols` | Pass |
| CM-SEM-007 | Defined-behavior contract (no UB proof required) | `src/semantics.c` | `pos_24` | Pass |
| CM-EXP-001 | All compulsory expression kinds & operators | `src/parser.c`, `src/ir.c` | `pos_06`..`pos_14` | Pass |
| CM-EXP-002 | Precedence, associativity, parenthesized lvalue | `src/parser.c`, `src/semantics.c` | `pos_08`, `pos_12`, `pos_13`, `neg_29` | Pass |
| CM-EXP-003 | `int` results; `0`/`1` comparisons/logicals; `!x` | `src/ir.c`, `src/lower_qbe.c` | `pos_09`, `pos_10` | Pass |
| CM-EXP-004 | Signed `/` truncates toward zero & `%` identity | `src/lower_qbe.c` (`div`/`rem`) | `pos_07` | Pass |
| CM-EXP-005 | Short-circuit `&&` and `||` skip RHS side effects | `src/ir.c` (`gen_expr`) | `pos_03`, `pos_11` | Pass |
| CM-EXP-006 | Left-to-right binary/call evaluation; RHS before store | `src/ir.c` (`gen_expr`) | `pos_14`, `pos_19` | Pass |
| CM-EXP-007 | Sequencing preserved through student IR & backend IL | `src/ir.c`, `src/lower_qbe.c` | `pos_14`, `pos_19`, `pos_30` | Pass |
| CM-EXP-008 | Signed 32-bit `w` operations & `0`/`1` normalization | `src/lower_qbe.c` | `pos_06`..`pos_11`, `pos_25` | Pass |
| CM-STM-001 | All compulsory statements supported | `src/parser.c`, `src/ir.c` | `pos_03`, `pos_15`..`pos_18` | Pass |
| CM-STM-002 | `for` optional clauses, true default cond, `for` scope | `src/parser.c`, `src/semantics.c`, `src/ir.c` | `pos_17`, `pos_18`, `neg_24` | Pass |
| CM-STM-003 | `break` & `continue` targets (`while` vs `for`); loop-only | `src/semantics.c`, `src/ir.c` | `pos_03`, `pos_16`, `neg_30`, `neg_31` | Pass |
| CM-STM-004 | `int`/`void` funcs, 0..6 args, early returns, recursion | `src/semantics.c`, `src/ir.c` | `pos_02`, `pos_19`, `pos_20`, `pos_30` | Pass |
| CM-STM-005 | Return expression matching for `int` and `void` funcs | `src/semantics.c` | `pos_22`, `neg_33`, `neg_34` | Pass |
| CM-STM-006 | Explicit top-level final `return <expr>;` in `int` funcs | `src/semantics.c` (`check_function`) | `neg_32` | Pass |
| CM-IR-001 | Distinct student TAC IR separate from AST & QBE IL | `src/ir.h`, `src/ir.c` | `--dump-ir` vs `--emit-backend-ir` | Pass |
| CM-IR-002 | Represents constants, vars, ops, branches, calls, returns | `src/ir.h`, `src/ir.c` | `docs/TRACE_EVIDENCE.md` §5 | Pass |
| CM-IR-003 | Preserves control flow, recursion, short-circuiting | `src/ir.c` | `pos_02`, `pos_03`, `pos_11`, `pos_16`..`pos_20` | Pass |
| CM-IR-004 | Deterministic `--dump-ir` (not renamed QBE IL) | `src/ir.c` (`dump_ir`) | `determinism_--dump-ir` | Pass |
| CM-CG-001 | Student-written IR -> valid QBE `.ssa` lowering | `src/lower_qbe.c` | `test_positive`, `--emit-backend-ir` | Pass |
| CM-CG-002 | Translates vars, temps, branches, calls, entry/exit | `src/lower_qbe.c` (`alloc4`/`loadw`/`storew`) | `docs/TRACE_EVIDENCE.md` §6 | Pass |
| CM-CG-003 | QBE `w` 32-bit signed operations & valid control flow | `src/lower_qbe.c` | `pos_06`..`pos_11`, `pos_28`, `pos_29` | Pass |
| CM-CG-004 | Produces `.s` artifact; assemble/link with external tools | `src/main.c` | `test_positive`, `docs/TRACE_EVIDENCE.md` §7 | Pass |
| CM-CG-005 | Declares QBE in `--capabilities`; rejects unsupported backend | `src/main.c` | `cli_--capabilities`, `bad_cli_4` | Pass |
| CM-CG-006 | Baseline invocation `qbe -t amd64_sysv` | `src/main.c` (`run_qbe_backend`) | Default mode generates x86-64 `.s` | Pass |
| CM-CG-007 | Propagate backend failure; atomic `.s`; preserve old `.s` | `src/main.c` (`run_qbe_backend`) | `preserve_on_backend_error` | Pass |
| CM-CG-008 | Export `main` for standard Linux startup/linking | `src/lower_qbe.c` (`export function w $main`) | `docs/TRACE_EVIDENCE.md` §6–§7 | Pass |
| CM-CG-009 | Student-owned lowering; no third-party IR/lowering libs | `src/lower_qbe.c` | Code inspection | Pass |
| CM-CLI-001 | Runnable `cminorcc`; single input; `-o out.s` or default `.s` | `src/main.c` | `test_positive`, `test_driver_and_preservation` | Pass |
| CM-CLI-002 | All required CLI flags implemented | `src/main.c` | `test_driver_and_preservation` | Pass |
| CM-CLI-003 | Stage dumps to stdout, no `.s`; mutually exclusive flags | `src/main.c` | `cli_check`, `bad_cli_2`, `bad_cli_3` | Pass |
| CM-CLI-004 | Complete `--capabilities` output | `src/main.c` (`print_capabilities`) | `cli_--capabilities` | Pass |
| CM-CLI-005 | Exit codes `0`, `1`, `2`; diagnostics on `stderr` | `src/main.c`, `src/diagnostics.c` | `test_positive`, `test_negative`, `bad_cli_*` | Pass |
| CM-DIA-001 | Category, severity, file, 1-based line/col, notes, tool status | `src/diagnostics.c`, `src/main.c` | `docs/TRACE_EVIDENCE.md` §8 | Pass |
| CM-DIA-002 | Distinguishes all 13+ required diagnostic categories | `src/diagnostics.h`, `src/diagnostics.c` | `test_negative`, `test_driver_and_preservation` | Pass |
| CM-DIA-003 | Rejects directives outside comments; valid inside comments | `src/lexer.c` | `pos_01`, `pos_26`, `neg_01`, `neg_02` | Pass |
| CM-DIA-004 | Bounded error recovery; controlled I/O & backend failures | `src/diagnostics.c`, `src/parser.c`, `src/main.c` | `unwritable_dir_io_error`, `fuzz` (120/120) | Pass |
| CM-NFR-001 | Builds and runs offline on Linux x86-64 after tool install | `Makefile`, `src/*.c` | Zero network usage; Linux verification recipe | Pass |
| CM-NFR-002 | Meets/exceeds all baseline minima (32KiB, 4k tok, 16 nest, etc.) | `src/lexer.c`, `src/parser.c` | `test_limits_and_minima` (3/3) | Pass |
| CM-NFR-003 | No crashes/hangs across 100+ malformed inputs (5s timeout) | All `src/*.c` | `test_fuzz_robustness` (120/120) | Pass |
| CM-NFR-004 | Deterministic dumps, student IR, and emitted backend IL | All `src/*.c` | `determinism_*` (5/5) | Pass |
| CM-NFR-005 | Safe process invocation (`fork`+`execvp`, no shell interpolation) | `src/main.c` (`run_qbe_backend`) | Code inspection | Pass |
| CM-VER-001 | Traceability ledger for all compulsory requirements | `docs/TRACEABILITY.md` | This document | Pass |
| CM-VER-002 | >= 50 distinct positive & negative cases | `tests/run_tests.py` | 65 core + 3 limit + 15 CLI + 120 fuzz cases | Pass |
| CM-VER-003 | Full pipeline execution tests; GCC never compiles `.cm` | `tests/run_tests.py` | Verified in `test_positive` | Pass |
| CM-VER-004 | Reproducible build/test commands & tool versions recorded | `README.md`, `docs/TRACEABILITY.md` | Verified | Pass |
| CM-VER-005 | UB-free positive tests; nonzero + located negative tests | `tests/run_tests.py` | 30/30 pos, 35/35 neg | Pass |
| CM-VER-006 | Clean build, tests passed, evidence, docs, walkthrough | Entire repository | All artifacts present | Pass |
| CM-DEL-001 | Source, `cminorcc`, deps, build/test scripts, samples | Repository root + `src/` + `tests/` | Present | Pass |
| CM-DEL-002 | User guide submitted | `docs/USER_GUIDE.md` | Present | Pass |
| CM-DEL-003 | Developer report with code pointers submitted | `docs/DEVELOPER_REPORT.md` | Present | Pass |
| CM-DEL-004 | Full output evidence & failure diagnostics submitted | `docs/TRACE_EVIDENCE.md` | Present | Pass |
| CM-DEL-005 | Test results, traceability, reuse & AI disclosure | `docs/TRACEABILITY.md`, `docs/DEVELOPER_REPORT.md` | Present | Pass |
| CM-DEL-006 | Self-contained submission | Entire repository | Verified | Pass |
| CM-CHG-001 | Implements SRS Version 1.0 compulsory baseline | All `src/*.c` | Verified | Pass |
| CM-CHG-002 | Baseline preserved; no unverified optional extensions | `src/main.c` (`--capabilities`) | Verified | Pass |
| CM-CHG-003 | Automated regression suite for defects | `tests/run_tests.py` | Verified | Pass |
