# Citu Compiler — Lexer, Parser and Semantic Analyzer

Citu is a Roman Urdu-inspired, statically typed language with structured control flow, fixed-layout classes with single field inheritance, switch/case selection and simple output. This repository contains the complete front end, written entirely in C++ with rule and condition based code (no libraries, no generated code).

Everything follows the language specification in `Citu_Phase1_BSCS23122.docx`: a 79-production LL(1) grammar (39 nonterminals, 44 terminals including EOF, 333 predictive-table cells), its lexical rules and its semantic rules. Excluded by the spec and therefore rejected here: methods, dynamic allocation, aliasing, whole-object assignment, multiple inheritance, arrays, strings, floating point and input.

## Files

- `lexer.h` — token definition and the scanner: keywords, identifiers, integer and character literals, operators, separators `( ) ; . :`, `//` comments and 1-based line/column tracking. Rejects `==`, `++`, `--`, malformed numeric tokens such as `12abc`, invalid character escapes and unsupported characters.
- `lexer.cpp` — standalone lexical analyzer. Prints the full token table and stops at the first lexical error.
- `parser.h` — AST definition, the complete 79-production grammar, the LL(1) predictive lookup table, the table-driven stack parser and parse tree to AST conversion. Member access is a single level only (`room.width`), so chained access such as `a.b.c` is a syntax error.
- `parser.cpp` — standalone syntax analyzer. Prints the AST on success and stops at the first syntax error.
- `semantic_analyzer.cpp` — full semantic analysis: class table with parent-first field flattening, scoped symbol table, object declarations bound to scalar field slots, exact-integer type checking, definite initialization tracking by slot ID, switch validation and print type checking.
- `program1.citu`, `program2.citu`, `program3.citu` — the three specification example programs (classes and inheritance, loops and conditions, switch with break/continue and print).

## How to build

Each tool compiles standalone:

```cmd
g++ lexer.cpp -o lexer.exe
g++ parser.cpp -o parser.exe
g++ semantic_analyzer.cpp -o semantic_analyzer.exe
```

## How to run

```cmd
lexer.exe program1.citu
parser.exe program2.citu
semantic_analyzer.exe program3.citu
```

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
