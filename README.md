# VECTx

A small compiled, statically typed language with dynamic support, written in C++17.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

## AI disclaimer

This compiled versoin od VECTx were created with substantial AI assistance. The code
was reviewed and tested, but that is not a guarantee of correctness. Generated
programs are machine-produced output: read them before relying on them. See
[DISCLAIMER.md](DISCLAIMER.md) for the full notice.

I went over most of the code quickly, but I didn't do a detailed review. I checked if it works, 
it does, so I don't care.

## BIG IMPORTANT UPDATE

VECTx is now a **compiled** language. `vectx` translates a `.vex` file to C++
and invokes the system C++ compiler to produce a native executable; the result
does not need VECTx at run time. External `.vex` files are still the input
format.
> This part was heavily vibecoded. I'm kind of completely done with this project, I'm going to take a break from it for a while
> Well, this brake was really long...... Anyways, I'm just going to make simple changes here and there, so don't expect big stuff

## Quick notice
VECTx finally entered a pre-alpha stage. Yay! You can build tiny and basic scripts in it now.

> This project was originally to learn interpreted programming languages, but there were times, 
> where I was just in a really bad state and just vibecoded some parts of VECTx, but I always reviewed
> the code from the AI and later even read it carefully und tried to understand it.

---

VECTx is a work in progress. It has variables, arithmetic, comparison, logical
operators, reassignment, functions, `if` statements, and `conout()` and
`conin()` builtins — enough to write small branching programs. Programs are
compiled ahead of time into native executables. See
[Not implemented yet](#not-implemented-yet) for what is missing.

While development, I also used AI for explaining certain code I didn't understood or explaining 
why my code didn't work, instead of me trying to understand it and failing. 

## Reason
Why did I make VECTx? I don't know either. "Why not?", I probably thought, before spending 3 hours 
understanding what even the error means. It literally has no point (apart from being faster than python). 
If you seriously plan to use this unfinished *thing*, I recommend seeing a Therapist. I will implement cool features in 
it though. So stay tuned.

## Build

Requires CMake 3.16+ and a C++17 compiler, plus `make` for CMake's default
generator. On NixOS, use [the flake](#nix) instead of installing these by hand.

```sh
cmake -B build -S .
```
```sh
cmake --build build
```

Reconfigure to change the build type:

```sh
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
```
```sh
cmake --build build
```

Or compile directly, without CMake:

```sh
g++ -std=c++17 -o vectx src/*.cpp
```

### Nix

If you are on NixOS, use the flake. It pins nixpkgs, so nothing outside the
repository can change the build.

Get a shell with CMake and a compiler already on PATH:

```sh
nix develop
```

Then build and test exactly as above — `cmake -B build -S .`, `cmake --build build`,
`ctest --test-dir build`.

Or skip the shell entirely and build the package. This runs the tests as part of
the build, so a failure stops it:

```sh
nix build
```

The result lands in the store. `nix build` also drops a symlink named `result` in
this directory pointing at it.

To run the binary straight from the flake:

```sh
nix run . -- script.vex
```

Without Nix, `nix-shell -p cmake gcc` gives you the same tools in a throwaway
shell. A bare `cmake` outside a Nix shell tends to fail on this project, because
CMake defaults to the Makefiles generator and expects `make` on PATH.

## Running

`vectx` is a compiler. Give it a `.vex` file and it produces a native
executable:

```sh
./build/bin/vectx script.vex -o script
./script
```

Without `-o`, the executable is named after the script: `calc.vex` produces
`./calc` in the current directory. The compiled program is standalone — it
does not need `vectx`, the interpreter, or any VECTx files at run time.

Or with Nix:

```sh
nix run . -- script.vex -o script
./script
```

To inspect what the compiler generates, ask it to emit C++ instead of a
binary:

```sh
./build/bin/vectx script.vex --emit-cpp -o script
# writes script.cpp
```

The old AST-walking interpreter is still available for comparison and
debugging, but it is no longer the default way to run a program:

```sh
./build/bin/vectx --interpret script.vex
```

Running without arguments prints a help message (which also carries a short
AI disclaimer):

```sh
./build/bin/vectx
# VECTx - a small compiled, statically typed language
#
# Usage: ./build/bin/vectx [options] <script.vex>
# ...
```

Compiled scripts can read from standard input using `conin()`, so you can pipe
data into the **produced binary**:

```sh
printf '21\nhello\n' | ./script
```

Example script (`hello.vex`):

```vectx
conout("What is your name?\n");
var string: name = conin();
conout("Hello, ");
conout(name);
conout("\n");
```

Compile and run it:

```sh
./build/bin/vectx hello.vex -o hello
printf 'World\n' | ./hello
# What is your name?
# Hello, World
```

### How compilation works

1. The lexer and parser build the same AST the interpreter uses.
2. `Compiler` walks that AST and emits one self-contained C++17 translation
   unit. It embeds a small runtime (tagged values, typed arithmetic, builtins)
   and translates functions into ordinary C++ functions, blocks into C++
   scopes, and `return` into a native `return`.
3. The `vectx` driver invokes the system C++ compiler (`g++` by default, or
   `$CXX`) with `-std=c++17 -O2` to produce the executable.

Undefined names, unknown functions and wrong argument counts are caught at
compile time. Type mismatches, overflow, bad conditions and invalid input are
checked by the generated runtime, with the same error messages the interpreter
produces.

## Tests

```sh
cmake -B build -S .
```
```sh
cmake --build build
```
```sh
ctest --test-dir build --output-on-failure
```

Or run the test binaries directly for per-check output:

```sh
./build/vectx_tests           # interpreter-level semantics
./build/vectx_compiler_tests  # compiles and runs real native binaries
```

The language suite has 114 checks covering `conin()` in both its forms,
functions and their scoping, if statements, type checks, logical operators,
reassignment, conditions, scoping, syntax errors and arithmetic. The compiler
suite adds 35 end-to-end checks: it compiles programs with the system C++
compiler, runs the resulting executables and compares their output, stdout,
stderr and exit status. It also checks that undefined names, unknown functions,
wrong argument counts and `return` outside a function are compile errors.

## Language

### Values

`int`, `float`, `string`, `bool`, and a null value produced by builtins that
return nothing.

### Variables

```
var <type>: <name> = <initializer>;
```

```vectx
var int: count = 5;
var float: pi = 3.14;
var string: greeting = "Pineapples";
var bool: truthy = true;
```

The declared type is checked at the point of declaration, and again on every
later [reassignment](#reassignment). A mismatch raises a `Type mismatch` error.

### `any`

`any` is the dynamic type. It applies no static constraint, so the initializer
may be of any type and the variable keeps whatever runtime type the initializer
produced:

```vectx
var any: value = 5;              // runtime type: int
var any: computed = value * 3;   // runtime type: int
var any: ratio = computed / 2;   // runtime type: float
```

Because the type is not known statically, it can be inspected at runtime with a
type check. An `any` variable is also the only kind that can change what it
holds after declaration, since it has no declared type to hold it to.

### Type checks

```
<expr> is(type: <type>)
```

Evaluates to a boolean, and works with `any` variables as well as concrete
ones. `is` is a postfix operator, so it binds tighter than every binary
operator: `a + b is(type: int)` parses as `a + (b is(type: int))`.

```vectx
var any: value = 5;
conout(value is(type: int));    // true
conout(value is(type: float));  // false
conout(value is(type: any));    // true
```

`is(type: any)` is true for any value that carries data. It is false for a
value with no data — such as the result of a builtin that returns nothing —
which has no type of its own to report.

Because `is` binds tighter than every other operator, be careful mixing it with
a comparison. `a == b is(type: int)` means `a == (b is(type: int))`, which
compares a value against a boolean and so is false. Wrap the comparison in
parentheses, or check the type in a separate statement.

### Reassignment

```
<name> = <value>;
```

Assignment writes a new value into an existing variable. It is a statement, not
an expression, so it cannot be chained like `a = b = 1`. The name must already
exist; assigning to an undefined one raises `Undefined variable`.

A concretely typed variable keeps its type, so the new value has to match it or
the assignment raises `Type mismatch`. An `any` variable imposes no such
constraint, which is how one changes what it holds:

```vectx
var any: value = 5;
value = "five";               // allowed: any takes a value of any type
conout(value is(type: string));   // true

var int: count = 1;
count = count + 4;            // still an int
count = "many";               // Type mismatch in assignment to 'count'
```

`==` remains a comparison, so `count == 1` is a test and not an assignment.

### Logical operators

```
<expr> && <expr>
<expr> || <expr>
```

Both operands **must be a bool**, exactly like an `if` condition. There is no
truthiness: `1 && true` is an error that reports what it got. `&&` binds tighter
than `||`, and both bind looser than every comparison, so `a || b && c` means
`a || (b && c)`. Use parentheses when in doubt.

This is what lets a condition combine a comparison with a type check:

```vectx
var any: value = 5;

if (value is(type: int) && value > 3) {
    conout("a big int");
}
```

Both short-circuit, so the right operand is not evaluated when the left one
already decides the result. That is how a check can guard an expression that
would otherwise fail:

```vectx
var any: divisor = 0;

if (divisor is(type: int) && divisor != 0) {
    conout(100 / divisor);    // never runs
}
```

### If statements

```
if ( <condition> ) <then> [ else <otherwise> ]
```

The condition **must be a bool**. There is no truthiness: `if (1)` is an error
that reports what it got, not something that quietly means `true`.

```vectx
var int: number = 5;

if (number == 5) {
    conout("five");
} else {
    conout("not five");
}
```

`else if` chains work as expected:

```vectx
var any: label = "Pineapples";

if (label is(type: int)) {
    conout("an int");
} else if (label is(type: string)) {
    conout("a string");
} else {
    conout("something else");
}
```

Type checks return a bool, so they drop straight into a condition — this is the
main way to inspect an `any` value. Where a condition needs more than one test,
combine them with [`&&` and `||`](#logical-operators).

Braces are optional around a single statement, as in C++:

```vectx
if (true) conout("one statement");
```

Blocks may nest to any depth.

### Scoping

Each braced block is a scope. A variable declared inside one is gone once the
block ends, and an inner declaration of the same name shadows the outer one
without changing it.

```vectx
var int: x = 1;

if (true) {
    var int: x = 99;   // shadows
    conout(x);         // 99
}

conout(x);             // 1, the outer x is untouched
```

A variable declared outside is visible inside, so blocks can read, shadow and
reassign what came before them — see
[Reassignment in blocks](#reassignment-in-blocks).

If a statement throws part way through a block, that block's scope is still
discarded rather than left behind.

### Arithmetic

`int op int` stays an `int`, so arithmetic can be used directly in an `int`
declaration:

```vectxch-to-configuration /nix/store/xwlsicdqf0jq0vjdm53r0i5i146r68cm-nixos-system-nixos-26.05.11045.774debe7a0d1/bin/switch-to-configuration switch
var int: a = 5 + 3;   // 8, an int
var int: b = 5 * 3;   // 15, an int
```

Division is the exception: it always widens to `float`, because `5 / 2` has no
integer answer.

```vectx
var float: c = 7 / 2;   // 3.5
```

Any operation involving a `float` produces a `float`. Results that fall outside
the range of an `int` raise an `Integer overflow` error rather than wrapping.

### Operators

| Operators   | Notes                                       |
| ----------- | ------------------------------------------- |
| `+ - * /`   | arithmetic; numeric operands only           |
| `== !=`     | equality; differing types are never equal   |
| `< <= > >=` | comparison; numeric operands only           |
| `&& \|\|`   | logical; bool operands only, short-circuits |
| `is(type:)` | type check; postfix, binds tightest         |
| `name(...)` | call; the argument count must match          |

Builtins are called the same way: `conout(value)` prints one value, `conin()`
reads one line as a string, and `conin(type: int)` reads one line as an int.
| `=`         | assignment; a statement, not an expression  |
| `( )`       | grouping                                    |

Loosest to tightest: `||`, `&&`, `== !=`, `< <= > >=`, `+ -`, `* /`, `is`.

### Functions

```
def func <name>( <type>: <arg>, ... ) [-> <type>: <ret_glob>] { <body> }
```

The signature's `-> <type>: <ret_glob>` declares the **return variable**. It is optional —
you can write `def func name() { }` without it. When it is present, it is a real variable
in the function's scope, and it is what the call yields — which is what makes it worth
declaring instead of only a return type:

```vectx
def func describe(int: n) -> string: verdict {
    if (n > 7) {
        verdict = "big";
    } else {
        verdict = "small";
    }
}

conout(describe(4 + 5));   // big
```

A function without a return variable can still `return <expr>;` directly:

```vectx
def func double(int: n) {
    return n * 2;
}

conout(double(21));   // 42
```

When there is no return variable, `return;` or falling off the end yields a value
with no data (`null`). A `return <expr>;` has no declared type to match, so any
value is fine.

Note there is no `return` there. Assigning to the declared variable is enough;
it starts out as its type's zero (`0`, `0.0`, `""`, `false`, or a value with no
data for `any`), so a function that never assigns still returns something of the
right type.

`return` is available when an expression should be the result directly:

```vectx
def func add(int: a, int: b) -> int: result {
    return a + b;
}
```

`return <expr>;` yields `<expr>`, which must match the declared return type when
one is given. A bare `return;` yields the return variable, so it requires a
declared return variable. `return` leaves the whole function
straight away, skipping whatever is left of the body however deeply it is
nested, which is what makes early exit work:

```vectx
def func clamp(int: n, int: limit) -> int: out {
    if (n > limit) {
        return limit;
    }

    out = n;
}

conout(clamp(99, 10));   // 10
```

This is also what lets a function compute a value without going through the
return variable at all:

```vectx
def func add(int: a, int: b) -> int: result {
    result = a + b;
}

def func pick(int: a, int: b) -> int: out {
    return a * 10 + b;
}
```

Both styles may be mixed, so a function can `return` on one path and fall off
the end on another. Recursion works, since each call pushes a fresh scope:

Arguments are typed and checked at the call. A value of the wrong type raises
`Type mismatch in argument`, and the wrong number of arguments raises
`<name>() expects N argument(s), got M`:

```vectx
def func is_text(any: value) -> bool: out {
    out = value is(type: string);
}

conout(is_text("hello"));   // true
conout(is_text(5));         // false
```

An `any` parameter takes any value, and the return variable can be `any` too,
in which case it keeps whatever runtime type the body gave it.

Functions are hoisted: a call may name a function declared further down the
file, and functions may call each other in either order.

A call gets its own scope, holding the parameters and — when one is declared —
the return variable. Both are gone when it returns, so neither leaks:

```vectx
def func f(int: a) -> int: out {
    var int: tmp = a;
    out = tmp;
}

conout(out);    // Undefined variable: out
```

A function still sees the variables it was called from, since its scope is
nested inside the caller's:

```vectx
def func fact(int: n) -> int: out {
    if (n <= 1) {
        out = 1;
    } else {
        out = n * fact(n - 1);
    }
}

conout(fact(5));   // 120
```

In compiled mode, top-level variables become global variables in the generated
program, so a function can read and write them — including variables declared
later in the file. Variables that are local to a *block* of the caller are not
visible inside a compiled function; the legacy `--interpret` mode keeps the
original dynamically scoped behaviour and does see them.

### Reassignment in blocks

Assignment resolves the name the same way a read does, so a block that did not
shadow the name writes to the variable outside it. That is what makes a variable
a counter or an accumulator:

```vectx
var int: total = 0;

if (true) {
    total = total + 5;
}

conout(total);   // 5
```

### Builtins

`conout(value)` prints a single value **without a trailing newline**. It requires
exactly one argument. To add a newline, include `\n` in a string:

```vectx
conout("Hello\n");   // prints "Hello" and a newline
conout("world");     // prints "world" with no newline
```

### String escapes

Strings support a few escape sequences, written with a backslash:

| Escape | Result        |
| ------ | ------------- |
| `\n`   | newline       |
| `\t`   | tab           |
| `\"`   | double quote  |
| `\\`   | backslash     |

Any other `\x` is treated as the literal character `x`. For example,
`conout("a\\b");` prints `a\b`, while `conout("a\nb");` prints `a` then a
newline then `b`.

### conin

`conin()` reads one line from standard input and returns it as a **string**. It
takes no arguments. The trailing newline is not part of the value, so a line
typed at a prompt comes back without it:

```vectx
conout("What is your name?\n");
var string: name = conin();
conout("Hello, " + name);   // an error: + only works on numbers
```

Since string concatenation does not exist yet, printing the pieces separately
is the way to do it:

```vectx
conout("Hello, ");
conout(name);
conout("\n");
```

Bare `conin()` always yields a `string`, whatever was typed. `5` comes back as
a string, not an int, so declaring an `int` from it is a `Type mismatch`. Check
the type first, then decide what to make of it:

```vectx
var any: answer = conin();

if (answer is(type: string) && answer != "") {
    conout("you typed something");
}
```

To read a number, name the type you want. The `type: <type>` argument reuses
the same syntax as a type check, and the line is converted as it is read:

```
conin(type: <type>)
```

```vectx
var int: num = conin(type: int);
conout(num * 2);           // no conversion step, no type check needed

var float: ratio = conin(type: float);
var bool: agreed = conin(type: bool);
```

`int`, `float`, `string`, `bool` and `any` are all accepted. `string` and `any`
behave exactly like bare `conin()`. Conversion is strict:

- The whole line must be the number, so `12abc` is refused rather than read as
  `12`. Surrounding spaces are trimmed first, so ` 7 ` is fine.
- An `int` too large to fit is refused. There is no silent widening: reading
  `4` with `conin(type: int)` and assigning it to a `float` is a `Type
  mismatch`, and `conin(type: float)` is how you get a `float`.
- `bool` accepts exactly `true` or `false`.
- Anything that will not convert raises an error naming what was expected and
  what arrived, e.g. `conin(type: int) expected a number, got "hello"`.

A blank line is skipped by every type except `string` and `any`, where an empty
string is a legitimate answer. So a stray newline cannot be read as `0`.

Reaching the end of the input with no line left at all is an error, so a program
that reads more lines than were supplied stops rather than looping on nothing.

Both builtins are ordinary calls, so they appear anywhere an expression does —
including inside a condition or as a function argument:

```vectx
def func double_it(int: a) -> int: out {
    out = a * 2;
}

conout(double_it(conin(type: int)));   // type "21" gives 42
```

### Reserved words

`var`, `if`, `else`, `def`, `func`, `return`, `int`, `float`, `string`, `bool`,
`any`, `is`, `type`, `true`, `false`

These cannot be used as identifiers.

### Comments

`//` starts a line comment, which runs to the end of the line:

```vectx
// This whole line is a comment
var int: x = 5; // this part is also a comment
```

`/* ... */` starts a block comment, which runs until the matching `*/`. Block
comments can span multiple lines:

```vectx
/* This comment
   spans several lines */
var int: x = 5;
```

Comments are ignored by the lexer and produce no tokens, so they do not affect
the program in any way. An unterminated block comment (one that never reaches
its `*/`) is a parse error.

## Not implemented yet

Known gaps, so you do not have to go looking for them:

- **No unary minus.** Write `0 - 5`; `-5` is a parse error.
- **No logical negation.** `!` and `not` do not exist; write
  `x == false`.
- **No compound assignment.** `+=` and friends do not exist; write `x = x + 1`.
- **No loops.** `while` and `for` do not exist, so recursion is the only way to
  repeat.
- **No string concatenation.** `+` only works on numbers, so a name read with
  `conin()` cannot be greeted with `conout("Hello, " + name)`.
- **No `null` literal.** `null` parses as an undefined variable name.

## Nix

`flake.nix` exposes three things:

- `nix develop` — a `devShell` with `cmake`, `gcc` and `gnumake`
- `nix build` — a package that runs the test suite via `doCheck`
- `nix run .` — an app that runs the built binary

Systems come from `nixpkgs.lib.systems.flakeExposed` rather than a hardcoded
string, so the flake evaluates on aarch64 and darwin too, and `nix flake check
--all-systems` passes on all of them. Only x86_64-linux was actually built here.

The nixpkgs revision is pinned in `flake.lock`, so the shell and the package
agree with each other and neither shifts under you. Commit `flake.lock` — without
it, a pull gets whatever nixos-unstable is that day.

`gnumake` is listed explicitly even though `gcc`'s stdenv already drags it in.
That transitive path is not a contract; naming it means a future nixpkgs cannot
break the build by dropping it.

## Layout

```
CMakeLists.txt
DISCLAIMER.md   AI disclaimer
flake.nix       Nix dev shell and package
flake.lock      pinned nixpkgs revision
LICENSE
src/
  Token.hpp         token types
  Lexer.{hpp,cpp}   source text -> tokens
  AST.hpp           expression and statement nodes
  Parser.{hpp,cpp}  tokens -> AST
  Value.{hpp,cpp}   runtime value (a std::variant)
  Environment.{hpp,cpp}  variable storage, as a stack of scopes
  Interpreter.{hpp,cpp}  AST -> execution (legacy --interpret mode)
  Compiler.{hpp,cpp}     AST -> self-contained C++ translation unit
  CompilerRuntime.hpp    runtime text embedded in generated programs
  main.cpp          entry point (compiler driver, plus --interpret)
tests/
  test_language.cpp     interpreter-level semantics tests
  test_compiler.cpp     compiles programs and checks the native binaries
```

## License

MIT — see [LICENSE](LICENSE).

## Roadmap

- Loops
- Unary minus
- Logical negation, `!`
- Compound assignment, `+=` and friends
- String concatenation, so `conin()` output can be used with `+`
