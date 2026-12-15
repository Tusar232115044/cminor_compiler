# C Minor Compiler (`cminorcc`) — Developer Report

## 1. Architecture Overview

`cminorcc` is implemented in portable C11 using a strictly staged pipeline with clean data boundaries and deterministic textual dumps at every stage:

```text
Source (.cm)
  -> Lexer (src/lexer.c)                                 [--dump-tokens]
  -> Recursive-Descent Parser (src/parser.c, src/ast.c)  [--dump-ast]
  -> Semantic Analyzer (src/semantics.c)                 [--dump-symbols / --check]
  -> Student TAC IR Builder (src/ir.c)                   [--dump-ir]
  -> QBE IL Lowering (src/lower_qbe.c)                   [--emit-backend-ir]
  -> Native Backend (qbe -t amd64_sysv via fork/execvp in src/main.c) -> Assembly (.s)
```

## 2. Stage-by-Stage Implementation & Code Pointers

### 2.1 Diagnostics (`src/diagnostics.h`, `src/diagnostics.c`)
- Centralized `DiagContext` tracks error count and suppresses cascading output after 50 diagnostics (`max_errors`).
- Every source diagnostic includes file path, 1-based line, 1-based column, stable category code (`DiagCode`), severity (`error`), and optional `note` pointing to prior declarations (`diag_note`).

### 2.2 Lexical Analysis (`src/lexer.h`, `src/lexer.c`)
- Handwritten single-pass scanner (`lex_source`) tracking 1-based line and column across both LF and CRLF endings (`advance_char`).
- **Comments & Token Boundaries:** Ignores `//` and non-nested `/* ... */` comments while preserving boundaries (`a/**/b` emits two `IDENT` tokens). Comments may freely contain `#` or `%:`.
- **Preprocessing & Line Splicing Rejection:** Tracks `line_has_code` per line; `#` or `%:` at the first non-whitespace, non-comment position emits `UNSUPPORTED_PREPROCESSING_DIRECTIVE`. Backslash immediately followed by LF/CRLF outside comments emits `UNSUPPORTED_LINE_SPLICING`.
- **Literals & Unsupported Operators:** Longest-match operator scanning distinguishes supported tokens from unsupported C operators (`++`, `--`, `+=`, `<<`, `?`, etc.). Numeric scanning consumes full malformed tokens (`0x10`, `012`, `00`, `4u`, `1.5`, `2147483648`) as single `UNSUPPORTED_FEATURE` diagnostics rather than splitting them. Reserved C23 keywords are rejected via `is_unsupported_c23_keyword`.

### 2.3 Syntax Analysis & AST (`src/ast.h`, `src/ast.c`, `src/parser.h`, `src/parser.c`)
- Handwritten recursive-descent parser implementing every production in SRS Appendix A with exact operator precedence and associativity (`parse_assignment_expr` down to `parse_primary`).
- Retains `SourceLoc` spans on all `Expr`, `Stmt`, `Param`, and `FuncDecl` nodes.
- **Dangling `else`:** `parse_if_stmt` greedily attaches `else` to the innermost unmatched `if`.
- **Error Recovery & Guards:** Enforces nesting limits (`CM_MAX_NESTING = 256`) to prevent stack overflow on malicious/fuzzed inputs. Uses statement-level (`sync_to_stmt_end`) and top-level (`sync_to_top_level`) synchronization to report independent errors without hanging or generating output.

### 2.4 Semantic Analysis & Symbol Tables (`src/semantics.h`, `src/semantics.c`)
- Hierarchical lexical scope tree (`SCOPE_FILE`, `SCOPE_FUNC`, `SCOPE_BLOCK`, `SCOPE_FOR`) stored in `SymTable` with unique integer `sym_id`s for every function, parameter, and local variable.
- Records all variable, assignment-target, and call resolutions (`SymRef`) for deterministic `--dump-symbols`.
- Enforces:
  - Declaration-before-use, same-scope uniqueness, inner shadowing, and `for`-initializer scoping.
  - Parameter scope shared with outermost function body block so locals cannot shadow parameters in the same scope.
  - Prototype/definition signature compatibility, no redefinitions, no undefined functions, and exact `int main(void)` definition.
  - Expression type annotation (`TYPE_INT` / `TYPE_VOID`), modifiable identifier lvalue preservation across parentheses (`(x) = 1`), and rejection of `void` used as a value.
  - Call arity (`0..6` `int` arguments), loop-only `break`/`continue`, return-value type matching, and the SRS `CM-STM-006` rule requiring an explicit top-level `return <expr>;` as the last item of every `int` function.

### 2.5 Student Intermediate Representation (`src/ir.h`, `src/ir.c`)
- Distinct, human-readable **Three-Address Code (TAC)** IR (`IRProgram`, `IRFunc`, `IRInst`) independent of both the AST and QBE IL.
- Uses unique variable identities (`v<sym_id>(name)`), numbered temporaries (`t0`, `t1`, ...), and explicit control-flow labels (`L0:`, `goto`, `ifz`, `ifnz`).
- **Sequencing & Short-Circuiting:** Evaluates binary operands and call arguments strictly left-to-right (`gen_expr`), evaluates assignment RHS before storing to LHS, and lowers `&&`/`||` using explicit conditional jumps (`ifz`/`ifnz`) and boolean normalization (`IR_NEZ`) so the RHS is never evaluated when short-circuited.
- **Loop Lowering:** Maintains a loop-target stack (`LoopTarget`) so `continue` targets the condition in `while` loops and the update label (`lbl_cont`) in `for` loops.

### 2.6 QBE Backend Lowering & Driver Integration (`src/lower_qbe.h`, `src/lower_qbe.c`, `src/main.c`)
- **QBE Choice:** Selected QBE 1.3 (`qbe -t amd64_sysv`) for its clean 32-bit `w` word model, direct signed comparison instructions (`csltw`, `cslew`, `csgtw`, `csgew`, `ceqw`, `cnew`) yielding `0`/`1`, and minimal SSA surface area.
- **Memory-Backed Slot Lowering:** Allocates 4-byte stack slots (`alloc4 4`) in the `@start` block for each parameter, local variable (`%v_<id>`), and student IR temporary (`%ts_<id>`). This guarantees valid SSA dominance across arbitrary control flow and short-circuit paths without manual phi placement, while letting QBE perform register allocation, stack layout, and AMD64 SysV ABI lowering.
- **Safe Process Execution & Atomic Output (`src/main.c`):**
  - Invokes `qbe` via POSIX `fork()` + `execvp()` (zero shell command interpolation, satisfying `CM-NFR-005`).
  - Writes QBE IL to a secure temporary file (`mkstemp`) and writes assembly to a sibling temporary file before atomically replacing the destination `.s` via `rename()`. Any failure cleans up temporary files and preserves any pre-existing destination `.s` (`CM-CG-007`).

## 3. Disclosures & Academic Integrity (EXT-009 / CM-DEL-005)

- **Third-Party Tools Used:** Standard C11 library + POSIX process APIs, GCC/Clang (compiler build and `.s`/`.o` assembling/linking only), GNU Make, QBE 1.3 (MIT License), Python 3 (test runner only). No third-party parser generators, C frontends, or AST/IR libraries were used.
- **AI Assistance Disclosure:** An AI assistant (Gemini) was used for step-by-step architectural guidance, C implementation assistance, test-suite generation, and documentation drafting. All compiler source code, build steps, tests, and stage outputs were compiled, executed, and verified by the student author, who takes full responsibility for explaining all compulsory components during project review.
