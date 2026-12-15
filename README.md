# C Minor Compiler (`cminorcc`)

A self-contained compiler for the course-defined **C Minor** language (SRS Version 1.0), implemented in C11 with a handwritten lexer, recursive-descent parser, semantic analyzer, student Three-Address Code (TAC) intermediate representation, and a QBE backend lowering pass targeting **Linux x86-64 (System V AMD64 ABI, ELF)**.

## Project Structure

```text
cminor-compiler/
├── Makefile                  # Reproducible C11 build rules for cminorcc
├── README.md                 # Build, dependencies, and verification instructions
├── src/
│   ├── diagnostics.h / .c    # Error categories, source locations, diagnostics formatting
│   ├── lexer.h / .c          # Tokenizer, comment handling, directive/splicing rejection
│   ├── ast.h / .c            # AST node definitions and deterministic --dump-ast
│   ├── parser.h / .c         # Recursive-descent parser (SRS Appendix A EBNF)
│   ├── semantics.h / .c      # Scope/symbol table, type/call/return checks, --dump-symbols
│   ├── ir.h / .c             # Student Three-Address Code (TAC) IR and --dump-ir
│   ├── lower_qbe.h / .c      # Student IR -> QBE IL (.ssa) lowering
│   └── main.c                # cminorcc CLI driver, atomic output, safe fork/execvp backend
├── tests/
│   ├── demo.cm               # Minimal acceptance sample (Appendix B.1)
│   ├── trace_sample.cm       # Loop + recursive function trace sample
│   ├── run_tests.py          # Automated verification suite (65+ tests + limits + 120 fuzz)
│   └── make_trace.py         # Generates docs/TRACE_EVIDENCE.md
└── docs/
    ├── USER_GUIDE.md         # Language profile, CLI flags, exit codes, limits
    ├── DEVELOPER_REPORT.md   # Architecture, design decisions, code pointers, disclosures
    ├── TRACEABILITY.md       # Requirement-to-test traceability ledger
    └── TRACE_EVIDENCE.md     # Full stage-by-stage trace and diagnostic evidence
```

## Dependencies & Recorded Versions

All dependencies are publicly available standard tools authorized by SRS Section 2:

| Tool | Role | Recorded Version / Environment | Download / Source |
| :--- | :--- | :--- | :--- |
| **C Compiler (`cc` / `gcc`)** | Build `cminorcc`; assemble `.s` and link `.o` (never compiles `.cm`) | Apple clang 14.0.3 (macOS ARM64 dev) / GCC (Linux x86-64 target) | https://gcc.gnu.org/ |
| **GNU Make** | Build automation | System `make` | https://www.gnu.org/software/make/ |
| **QBE (`qbe`)** | Native backend (`qbe -t amd64_sysv`) | QBE 1.3 | https://c9x.me/compile/releases.html |
| **GNU Binutils (`as`, `ld`)** | Assembler & linker (invoked via `gcc`) | System Linux x86-64 toolchain | https://www.gnu.org/software/binutils/ |
| **Python 3** | Automated test & trace scripts | System `python3` | https://www.python.org/ |

## Reproducible Build & Test Commands

### 1. Build `cminorcc`
```bash
make clean && make
```

### 2. Inspect Compiler Capabilities & Version
```bash
./cminorcc --version
./cminorcc --capabilities
```

### 3. Run the Full Automated Verification Suite
Runs 30 positive tests, 35 negative diagnostic tests, 3 quality/minima limit tests, 15 CLI/determinism/atomic-preservation tests, and 120 mutated/malformed fuzz inputs (5-second timeout per case):
```bash
python3 tests/run_tests.py
```

### 4. Compile, Assemble, Link, and Execute (Linux x86-64)
Note: `gcc` only receives backend-generated `.s` and `.o` files, never C Minor source.
```bash
./cminorcc --backend=qbe tests/trace_sample.cm -o trace_sample.s
gcc -c trace_sample.s -o trace_sample.o
gcc -no-pie trace_sample.o -o trace_sample
./trace_sample
printf 'exit=%s\n' "$?"
```

### 5. Regenerate Full Stage Trace Evidence
```bash
python3 tests/make_trace.py
```
