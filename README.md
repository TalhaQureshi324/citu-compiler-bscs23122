# Citu Compiler — Lexer, Parser, Semantic Analyzer, Code Generator and Optimizer

Citu is a Roman Urdu-inspired, statically typed language with structured control flow, fixed-layout classes with single field inheritance, switch/case selection and simple output. This repository contains the complete front end plus the first code generation phase, written entirely in C++ with rule and condition based code (no libraries, no generated code).

Everything follows the language specification in `Citu_Phase1_BSCS23122.docx`: a 79-production LL(1) grammar (39 nonterminals, 44 terminals including EOF, 333 predictive-table cells), its lexical and semantic rules, and its three-address code contract (section 6.4). Excluded by the spec and therefore rejected here: methods, dynamic allocation, aliasing, whole-object assignment, multiple inheritance, arrays, strings, floating point and input.

## Files

- `lexer.h` — token definition and the scanner: keywords, identifiers, integer and character literals, operators, separators `( ) ; . :`, `//` comments and 1-based line/column tracking. Rejects `==`, `++`, `--`, malformed numeric tokens such as `12abc`, invalid character escapes and unsupported characters.
- `lexer.cpp` — standalone lexical analyzer. Prints the full token table and stops at the first lexical error.
- `parser.h` — AST definition, the complete 79-production grammar, the LL(1) predictive lookup table, the table-driven stack parser and parse tree to AST conversion. Member access is a single level only (`room.width`), so chained access such as `a.b.c` is a syntax error.
- `parser.cpp` — standalone syntax analyzer. Prints the AST on success and stops at the first syntax error.
- `semantic.h` — shared Phase 3 analysis used by both front-end tools: class table with parent-first field flattening, scoped symbol table, object declarations bound to scalar field slots, exact-integer type checking, definite initialization tracking by slot ID, switch validation and print type checking. It also annotates AST declarations and references with their symbol IDs.
- `semantic_analyzer.cpp` — standalone semantic analyzer. Prints the symbol table (kinds: scalar, object, field — object entries have no slot, fields are owned by their object), the class table with flattened field offsets, and all diagnostics.
- `codegen.cpp` — Code Gen 1, a one-to-one (unoptimized) generator from the validated AST to three-address code exactly per the specification: operands `#N`, `#cN`, `#b0/#b1`, `sN`, `tN` (each declared once with `TEMP`) and `LN` labels; opcodes `DECL, MOV, ADD, SUB, MUL, DIV, NEG, NOT, EQ, NE, LT, LE, GT, GE, JZ, JNZ, JMP, LABEL, PRINT, HALT`. Loops lower to test/exit labels, `and`/`or` to conditional jumps with a boolean temporary assigned on every path, switch to selector capture plus per-case compare-and-jump with no fall-through, and break/continue to the nearest loop-or-switch exit and nearest loop's update/test respectively. If any earlier stage fails, diagnostics are reported and no code is generated.
- `optimizer.cpp` — Code Gen 2 + Optimizer 1 + Optimizer 2, reads `ir.tac` and writes `optimized.tac` in the same TSV format. Passes (all strictly semantics-preserving, run to a fixpoint): constant folding of arithmetic and negation on literal operands; block-local constant and copy propagation; dead temporary elimination (an unused temporary is removed together with its `TEMP` declaration); unreachable code removal (statements between an unconditional jump and the next label); jump threading (jumps redirected through labels that jump again); redundant jump removal (a jump whose target label immediately follows it); dead and consecutive label cleanup (unreferenced labels removed, adjacent labels merged with references redirected); global data-flow propagation — a control-flow graph with a reaching-definitions worklist analysis drives cross-block copy and constant propagation, substituting any operand whose single reaching definition is a `MOV` from a constant, symbol or temporary; algebraic simplification (`x+0`, `0+x`, `x-0`, `x*1`, `1*x`, `x*0 → 0`, `x/1`, `0-x → NEG x`, `x-x → 0`, and self-comparisons such as `x=x → #b1`); constant branch folding (`JZ #b1` deleted, `JZ #b0` becomes `JMP`, and vice versa for `JNZ`); and block-level common subexpression elimination — repeated identical computations within a basic block are rewritten to copies of the first result, with commutative operand normalization for `ADD`/`MUL`/`EQ`/`NE`, relational normalization (`x<y` matches `y>x` via `LT`↔`GT`, `LE`↔`GE` swaps), and invalidation of any cached expression whose operands are redefined; and loop-invariant code motion — backward jumps identify loop regions (processed innermost-first), a computation inside a loop whose operands have no definitions within the loop region is hoisted to the loop preheader together with its `TEMP` declaration, with the loop header's condition and all `DIV` instructions excluded from hoisting. Traps are preserved: division by constant zero, signed 64-bit overflow and negation overflow are never folded, and `0/x` is never folded because the divisor may be zero at runtime. All local data-flow facts are restricted to basic blocks, and global facts are computed over the CFG with proper kill at redefinitions, so loop-carried values are never mis-propagated.
- `exegen.cpp` — Exe Gen, the first stage of target generation. Reads `optimized.tac` and emits an object file (`CITU-OBJ 1`) containing a slot table (`SLOT sN scalar` / `SLOT tN temp`, scalars first) and a stack bytecode instruction stream translated one-to-one from the TAC: `DECL` for declarations, `PUSH_INT`/`PUSH_CHAR`/`PUSH_BOOL` plus `STORE` for assignments, `LOAD` for operand reads, `ADD SUB MUL DIV NEG NOT EQ NE LT LE GT GE` for computations, `JZ`/`JNZ`/`JMP` with symbolic label targets, `LABEL` pseudo-instructions marking branch positions, and `PRINT`/`HALT`. Binary operations push their left operand first so the stack contract (right operand popped first) holds.
- `linker.cpp` — the second stage of target generation. Reads the object file and emits the final `program.bc` (`CITU-BC 1` header): assigns final slot indices to the slots actually referenced by instructions (scalars first, then temporaries, contiguous from zero; declared-but-unused slots are pruned), resolves symbolic labels to zero-based instruction indices (labels do not count as instructions), and patches `DECL`/`LOAD`/`STORE` operands to final slot numbers and `JZ`/`JNZ`/`JMP` targets to branch indices. Reports link errors for duplicate or undefined labels, undeclared slots, malformed records, and unknown slot types, and produces no `program.bc` on failure.
- `asmgen.cpp` — assembly generation, the third stage of target generation. Reads `optimized.tac` and emits real **x86-64 NASM assembly** (`program.asm`) that assembles with `nasm -f win64` and links with `gcc` into a native executable. Scalars, fields and temporaries become quadword slots in `.bss`; TAC operations become `mov/add/sub/imul/cqo+idiv/neg/xor/cmp+setcc`; control flow becomes `test/jz/jnz/jmp` with real labels; `print` calls C's `printf` with the correct format per value type — integer `%lld`, char `%c`, bool `true/false` — using a store-based type inference over the TAC (`MOV #cN` marks a char slot, comparison results mark bool temps). The generated code follows the Windows x64 ABI (stack aligned to 16 bytes, 32-byte shadow space, `al = 0` for varargs) and returns 0 from `main`.
- `program1.citu`, `program2.citu`, `program3.citu` — the three specification example programs (classes and inheritance, loops and conditions, switch with break/continue and print).

## How to build

Each tool compiles standalone:

```cmd
g++ lexer.cpp -o lexer.exe
g++ parser.cpp -o parser.exe
g++ semantic_analyzer.cpp -o semantic_analyzer.exe
g++ codegen.cpp -o codegen.exe
g++ optimizer.cpp -o optimizer.exe
g++ exegen.cpp -o exegen.exe
g++ linker.cpp -o linker.exe
g++ asmgen.cpp -o asmgen.exe
```

## How to run

Every stage writes its artifact to a file (a second argument overrides the default name):

```cmd
lexer.exe program1.citu                rem -> tokens.tsv
parser.exe program1.citu               rem -> ast.txt + parse_tree.txt
semantic_analyzer.exe program1.citu    rem -> symbols.tsv
codegen.exe program1.citu ir1.tac      rem -> ir1.tac (1-1 three-address code)
optimizer.exe ir1.tac opt1.tac         rem -> opt1.tac (optimized TAC)
exegen.exe opt1.tac prog1.obj          rem -> prog1.obj (stack bytecode)
linker.exe prog1.obj prog1.bc          rem -> prog1.bc (linked executable image)
asmgen.exe opt1.tac prog1.asm          rem -> prog1.asm (x86-64 assembly)
```

The generated assembly is real, runnable code:

```cmd
nasm -f win64 prog1.asm -o prog1_asm.obj
gcc prog1_asm.obj -o prog1_native.exe
prog1_native.exe
```

## One-command pipeline runner

`run_all.ps1` (or double-click `run_all.bat`) runs all eight stages on a source file and collects everything into a `results` folder — each stage's artifact (numbered: `1_tokens.tsv`, `2_ast.txt`, `3_symbols.tsv`, `4_ir.tac`, `5_optimized.tac`, `6_program.obj`, `7_program.bc`, `8_program.asm`), each stage's full console output as a numbered report file, and a `summary.txt` with status and per-stage timing. The pipeline stops at the first failing stage and says which one.

```powershell
powershell -ExecutionPolicy Bypass -File run_all.ps1 program3.citu
run_all.bat program1.citu
```

Results of Program 3 (last verified run): all 8 stages OK in ~1.2 s, and the generated assembly prints `1, 0, 3, 0, B, 0` then breaks at `i = 5` when executed — exactly the specification's expected output.

The code generator prints the TAC quadruples to the console and, when a second argument is given, writes them as a TSV file (`op, arg1, arg2, result` with `-` for unused fields), matching the `ir.tac` contract. The optimizer reads that file and writes `optimized.tac` (or the file named as its second argument) in the same format.

The semantic analyzer prints the symbol table (kinds: scalar, object, field — object entries have no slot, fields are owned by their object), the class table with flattened field offsets, and all diagnostics, then reports whether analysis passed.

## What the semantic analyzer checks

- Class names unique; a parent must be declared before its child (this rules out inheritance cycles); parents flattened before child fields are appended; duplicate field names rejected, including inherited ones; empty classes allowed.
- An object declaration creates a fixed group of scalar slots, one per flattened field. The object entry itself has no slot. No `new`, no aliasing, no upcasting.
- Whole-object assignment rejected; a bare object name is not a value; only `object.field` is a valid read or assignment target; unknown fields and member access on scalars rejected.
- Scoped declarations with shadowing; duplicate names in one scope rejected; undeclared names rejected.
- Definite initialization by slot ID: scalar and field slots start uninitialized on every declaration execution; assigning a field initializes only that field; reads of possibly uninitialized slots rejected. Branch joins intersect facts including the no-branch path; loops keep only entry facts; the for update is checked against the intersection of normally completing body paths and continue paths; switch conservatively keeps entry facts.
- Type checking with internal checked signed 64-bit integers: arithmetic requires integers; ordering accepts two integers or two chars; equality also accepts bool pairs; conditions accept integer (zero is false) or bool; assignments enforce destination ranges; constant expressions with overflow, negation overflow, division overflow or a zero divisor are compile-time errors; no implicit char/bool-to-integer conversion.
- switch: integer selector; case labels are nonnegative integer literals that fit signed 64-bit; duplicate numeric labels rejected (even `2` and `02`); at most one default and it is last; no fall-through.
- break exits the nearest loop or switch and is illegal outside both; continue targets the nearest loop's update (for) or test (jabtak), ignoring intervening switches, and is illegal outside loops.
- print(EX) accepts integer, char or bool and rejects everything else.

## Three-address code lowering (Code Gen 1, one-to-one)

| Construct | Lowering |
|---|---|
| Scalar or field slot declaration | `DECL -,-,sN` (one per flattened field for an object declaration) |
| Assignment / member store | evaluate RHS once, then `MOV value,-,sN` (constants store directly, e.g. `MOV #6,-,s1`) |
| Member access | plain slot operand `sN` — no special instruction |
| `+ - * /` | `ADD SUB MUL DIV arg1,arg2 → tN` |
| Comparisons | `EQ NE LT LE GT GE arg1,arg2 → bool tN` |
| Unary `-` / `not` | `NEG` / `NOT` |
| `and` / `or` | conditional jumps; boolean temporary assigned on every path (short-circuit) |
| `jabtak` | `Ltest:` cond; `JZ Lend`; body; `JMP Ltest`; `Lend:` |
| `for` | init; `Ltest:` cond; `JZ Lend`; body; `Lupdate:` update; `JMP Ltest`; `Lend:` |
| `agr / wrna / wrna_phir` | cond; `JZ Lnext`; body; `JMP Lend`; repeated per branch; optional fallback |
| `switch` | selector captured in a temporary; per case `EQ` + `JNZ LcaseN`; bodies exit to `LswitchEnd`; no fall-through |
| `break` / `continue` | `JMP` to nearest loop-or-switch exit / nearest loop's update or test, ignoring intervening switches |
| `print(EX)` | evaluate, then `PRINT` |
| end of program | `HALT` |

## Language quick reference

| Construct | Citu notation |
|---|---|
| Types | `int16`, `int32`, `uint16`, `uint32`, `char` |
| Declaration | `TYPE ID` |
| Object declaration | `object ClassName var` |
| Assignment / equality | `medalo` / `=` (single equals) |
| While loop | `jabtak (EX) shuru ... khtm` |
| Count-controlled loop | `for (AS ; EX ; AS) shuru ... khtm` |
| Conditional chain | `agr (EX) ... wrna (EX) ... wrna_phir ...` |
| Selection | `switch (EX) shuru case 2: shuru ... khtm ... default: shuru ... khtm khtm` |
| Loop control | `break`, `continue` |
| Output | `print(EX)` |
| Blocks | `shuru` / `khtm` |
| Classes | `class Name [extends Parent] shuru <fields> khtm` |
| Expressions | `+ - * /`, `not`, unary `-`, comparisons, `and`, `or` |
