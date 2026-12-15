# C Minor Compiler (`cminorcc`) — User Guide

## 1. Overview & Target Environment

`cminorcc` compiles a single self-contained C Minor source file (`.cm` or `.c`) into GNU-compatible **Linux x86-64 (System V AMD64 ABI, ELF)** assembly (`.s`) using the **QBE** native backend (`qbe -t amd64_sysv`, reference version 1.3).

- **Input:** Exactly one `.cm` or `.c` source file. No preprocessor is executed.
- **Output:** `.s` assembly file (default mode) or textual stage dumps / QBE `.ssa` IR.
- **Execution Contract:** Baseline C Minor programs produce no standard output; the process exit status of `int main(void)` is the sole execution result (`0` for pass, nonzero for failure).

## 2. Accepted C Minor Language Profile

### Supported Features
- **Types:** Signed 32-bit `int` for locals, parameters, and expression values; `void` strictly as function return type or empty parameter marker `(void)`.
- **Literals:** Decimal integers `0` and `[1-9][0-9]*` in the range `0..2147483647`.
- **Identifiers & Keywords:** ASCII `[A-Za-z_][A-Za-z0-9_]*`. Keywords: `int`, `void`, `if`, `else`, `while`, `for`, `break`, `continue`, `return`.
- **Operators (by precedence, highest to lowest):**
  1. Primary: literals, identifiers, `f(args)`, `(expr)`
  2. Unary (right-to-left): `+`, `-`, `!`
  3. Multiplicative (left-to-right): `*`, `/`, `%`
  4. Additive (left-to-right): `+`, `-`
  5. Relational (left-to-right): `<`, `<=`, `>`, `>=`
  6. Equality (left-to-right): `==`, `!=`
  7. Logical AND (left-to-right, short-circuiting): `&&`
  8. Logical OR (left-to-right, short-circuiting): `||`
  9. Assignment (right-to-left, modifiable `int` identifier lvalue): `=`
- **Statements:** `{ ... }` blocks, single-variable local `int` declarations (optional initializer), expression/empty statements, `if`/`else` (closest-if binding), `while`, `for` (optional init/cond/update, `for`-scoped local declaration), `break`, `continue`, `return`.
- **Functions:** Forward prototypes (`int f(int);` or `int f(int x);`), definitions, `0..6` `int` parameters, direct and mutual recursion, exactly one `int main(void)`. Every `int`-returning function must end with an explicit top-level `return <expr>;` statement.
- **Comments & Line Endings:** `//` line comments, non-nested `/* ... */` block comments, ASCII whitespace, LF and CRLF line endings.

### Excluded Features (Diagnosed as Errors)
- Preprocessing directives (`#include`, `#define`, `%:...`) and backslash-newline line splicing (`\` + LF/CRLF).
- Types: `char`, `bool`, `unsigned`, `float`, `double`, pointers, arrays, structs, unions, enums, global variables.
- Literals: hex (`0x...`), octal/leading-zero (`012`, `00`), binary (`0b...`), floating-point, integer suffixes (`4u`), string/character literals, and literals `> 2147483647`.
- Operators: `++`, `--`, compound assignments (`+=`, etc.), bitwise/shifts, ternary `?:`, casts, comma operator.
- Statements/Functions: `do-while`, `switch`/`case`, `goto`/labels, empty `f()` declarations, variadics, function pointers, external library calls, `printf`.

## 3. Command-Line Driver Usage

```text
cminorcc [options] <input.cm> [-o <output.s>]
```

| Option | Behavior |
| :--- | :--- |
| *(default)* | Compile `<input.cm>` to Linux x86-64 assembly. Writes to `-o <path>` or `<input>.s` by default. |
| `-o <path>` | Specify output file path (`.s` in default mode, `.ssa` with `--emit-backend-ir`). |
| `--check` | Run lexing, parsing, and semantic analysis only; does not invoke QBE or create `.s`. |
| `--dump-tokens` | Print deterministic token stream to `stdout` (no `.s` created). |
| `--dump-ast` | Print deterministic AST to `stdout` (no `.s` created). |
| `--dump-symbols` | Print scopes, symbol table, and name resolutions to `stdout` (no `.s` created). |
| `--dump-ir` | Print student Three-Address Code IR to `stdout` (no `.s` created). |
| `--emit-backend-ir` | Emit textual QBE IL (`.ssa`) to `stdout`, or to `-o <path>` if provided. |
| `--backend=qbe` | Explicitly select the supported QBE backend (default). |
| `--capabilities` | Report language version, target, supported backend, exclusions, limits, and extensions. |
| `--version` | Display compiler version. |
| `--help` | Display usage help. |

*Note: `--check`, `--dump-*`, `--emit-backend-ir`, `--capabilities`, `--help`, and `--version` are mutually exclusive. Incompatible combinations exit with code `2`.*

## 4. Exit Codes & Diagnostics

| Exit Code | Meaning |
| :---: | :--- |
| `0` | Requested action succeeded. |
| `1` | Source error, unsupported feature, I/O error, limit exceeded, or backend failure. |
| `2` | Invalid command-line arguments or incompatible flag combination. |

Diagnostics are written to `stderr` in the format:
`<file>:<line>:<col>: error[<CATEGORY>]: <explanation>`

Supported categories: `LEXICAL_ERROR`, `SYNTAX_ERROR`, `NAME_ERROR`, `TYPE_ERROR`, `CALL_ERROR`, `RETURN_ERROR`, `CONTROL_FLOW_ERROR`, `UNSUPPORTED_FEATURE`, `UNSUPPORTED_PREPROCESSING_DIRECTIVE`, `UNSUPPORTED_LINE_SPLICING`, `LIMIT_ERROR`, `IO_ERROR`, `BACKEND_ERROR`, and `COMMAND_ERROR`.

## 5. Resource Limits & Optional Extensions

| Dimension | `cminorcc` Limit | SRS Baseline Minimum |
| :--- | :--- | :--- |
| Input size | 16 MiB | 32 KiB |
| Tokens | 1,000,000 | 4,000 |
| Block / Expression nesting | 256 levels | 16 levels |
| User-defined functions | Dynamic (memory-bound) | 32 |
| Parameters per function | 6 (language rule) | 6 |
| Locals per block | Dynamic (memory-bound) | 64 |
| Line length | 65,536 chars | 2,048 chars |

- **Optional Extensions:** None implemented (strict SRS 1.0 compulsory baseline).
