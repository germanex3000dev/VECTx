// End-to-end tests for the VECTx native compiler.
//
// Each test compiles a VECTx program to a real executable with the system C++
// compiler, runs it, and compares the bytes it prints. This checks the whole
// pipeline -- lexer, parser, compiler, generated runtime and process exit
// status -- rather than just the text of the generated C++.
//
// Run with `ctest --test-dir build` or execute this binary directly.

#include "Compiler.hpp"
#include "Lexer.hpp"
#include "Parser.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#ifndef VECTX_TEST_CXX
#define VECTX_TEST_CXX "g++"
#endif

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace {

int failures = 0;
int checks = 0;
std::string workDir;
int caseCounter = 0;

std::string shellQuote(const std::string& text) {
    std::string result = "'";
    for (char c : text) {
        if (c == '\'') result += "'\\''";
        else result += c;
    }
    result += "'";
    return result;
}

std::string readFile(const std::string& path) {
    std::ifstream file(path);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void writeFile(const std::string& path, const std::string& contents) {
    std::ofstream file(path);
    file << contents;
}

struct RunResult {
    int status = 0;
    std::string out;
    std::string err;
};

std::string newBase() {
    return workDir + "/case" + std::to_string(caseCounter++);
}

std::string compileToBinary(const std::string& source) {
    Lexer lexer(source);
    Parser parser(lexer.tokenize());
    Program program = parser.parse();

    Compiler compiler;
    std::string generated = compiler.generate(program);

    std::string base = newBase();
    std::string cppPath = base + ".cpp";
    std::string binary = base + ".bin";
    std::string log = base + ".build.log";
    writeFile(cppPath, generated);

    std::string command = std::string(VECTX_TEST_CXX) +
        " -std=c++17 -O0 -o " + shellQuote(binary) + " " + shellQuote(cppPath) +
        " > " + shellQuote(log) + " 2>&1";

    if (std::system(command.c_str()) != 0) {
        throw std::runtime_error(
            "native compilation failed:\n" + readFile(log)
        );
    }
    return binary;
}

RunResult runBinary(const std::string& binary, const std::string& input) {
    std::string base = binary.substr(0, binary.size() - 4); // drop ".bin"
    std::string in = base + ".in";
    std::string out = base + ".out";
    std::string err = base + ".err";
    writeFile(in, input);

    std::string command = shellQuote(binary) + " < " + shellQuote(in) +
        " > " + shellQuote(out) + " 2> " + shellQuote(err);
    int raw = std::system(command.c_str());
#ifdef _WIN32
    int status = raw;
#else
    int status = raw == -1 ? -1 : WEXITSTATUS(raw);
#endif

    return RunResult{status, readFile(out), readFile(err)};
}

void pass(const std::string& label) {
    ++checks;
    std::cout << "  ok    " << label << "\n";
}

void fail(const std::string& label, const std::string& detail) {
    ++checks;
    ++failures;
    std::cout << "  FAIL  " << label << "\n" << detail;
}

void expectOutput(
    const std::string& label,
    const std::string& source,
    const std::string& expected,
    const std::string& input = ""
) {
    try {
        RunResult result = runBinary(compileToBinary(source), input);
        if (result.status != 0) {
            fail(label, "          non-zero exit; stderr: " + result.err + "\n");
        } else if (result.out != expected) {
            fail(label, "          got: \"" + result.out +
                        "\", wanted: \"" + expected + "\"\n");
        } else {
            pass(label);
        }
    } catch (const std::exception& error) {
        fail(label, std::string("          ") + error.what() + "\n");
    }
}

void expectRuntimeError(
    const std::string& label,
    const std::string& source,
    const std::string& fragment
) {
    try {
        RunResult result = runBinary(compileToBinary(source), "");
        if (result.status == 0) {
            fail(label, "          expected a non-zero exit\n");
        } else if (result.err.find(fragment) == std::string::npos) {
            fail(label, "          stderr \"" + result.err +
                        "\" does not contain \"" + fragment + "\"\n");
        } else {
            pass(label);
        }
    } catch (const std::exception& error) {
        fail(label, std::string("          ") + error.what() + "\n");
    }
}

void expectCompileError(
    const std::string& label,
    const std::string& source,
    const std::string& fragment
) {
    ++checks;
    try {
        Lexer lexer(source);
        Parser parser(lexer.tokenize());
        Program program = parser.parse();
        Compiler compiler;
        compiler.generate(program);
        fail(label, "          expected a compile error, none was raised\n");
    } catch (const std::exception& error) {
        if (std::string(error.what()).find(fragment) != std::string::npos) {
            pass(label);
        } else {
            fail(label, std::string("          wanted error containing \"") +
                        fragment + "\", got \"" + error.what() + "\"\n");
        }
    }
}

void testExpressions() {
    std::cout << "expressions\n";

    expectOutput(
        "int arithmetic stays int",
        "var int: a = 5 + 3; conout(a); conout(a is(type: int));",
        "8true"
    );
    expectOutput(
        "division widens to float",
        "var any: a = 7 / 2; conout(a); conout(a is(type: float));",
        "3.5true"
    );
    expectOutput(
        "comparison and equality",
        "conout(1 < 2); conout(2 >= 3); conout(1 == 1); conout(1 != 1);",
        "truefalsetruefalse"
    );
    expectOutput(
        "string escapes survive code generation",
        "conout(\"a\\nb\\t\\\"c\\\\d\");",
        "a\nb\t\"c\\d"
    );
    expectOutput(
        "type checks on any values",
        "var any: v = 5; conout(v is(type: int)); conout(v is(type: float));"
        " conout(v is(type: any));",
        "truefalsetrue"
    );
    expectOutput(
        "a builtin's null result has no type",
        "var any: v = conout(1); conout(v is(type: any));",
        "1false"
    );
    expectOutput(
        "an any variable can change what it holds",
        "var any: v = 5; v = \"five\"; conout(v is(type: string)); conout(v);",
        "truefive"
    );
}

void testControlFlow() {
    std::cout << "control flow\n";

    expectOutput(
        "else if picks the matching branch",
        "var int: x = 7; if (x == 3) { conout(\"a\"); }"
        " else if (x == 7) { conout(\"b\"); } else { conout(\"c\"); }",
        "b"
    );
    expectOutput(
        "a false branch does not run its body",
        "if (false) { conout(1 / 0); } conout(\"survived\");",
        "survived"
    );
    expectOutput(
        "&& short circuits before the right operand",
        "if (false && (1 / 0 == 0)) { conout(\"bad\"); } conout(\"ok\");",
        "ok"
    );
    expectOutput(
        "|| short circuits before the right operand",
        "if (true || (1 / 0 == 0)) { conout(\"ok\"); }",
        "ok"
    );
    expectOutput(
        "blocks shadow and restore outer variables",
        "var int: x = 1; if (true) { var int: x = 99; conout(x); } conout(x);",
        "991"
    );
    expectOutput(
        "an inner block can update an outer variable",
        "var int: total = 0; if (true) { total = total + 5; } conout(total);",
        "5"
    );
}

void testFunctions() {
    std::cout << "functions\n";

    expectOutput(
        "a return variable is the call's result",
        "def func describe(int: n) -> string: verdict {"
        " if (n > 7) { verdict = \"big\"; } else { verdict = \"small\"; } }"
        " conout(describe(9)); conout(describe(4));",
        "bigsmall"
    );
    expectOutput(
        "a bare return yields the return variable's zero",
        "def func add(int: a, int: b) -> int: result { return; }"
        " conout(add(1, 2));",
        "0"
    );
    expectOutput(
        "a function without a return variable returns directly",
        "def func double(int: n) { return n * 2; } conout(double(21));",
        "42"
    );
    expectOutput(
        "recursion works",
        "def func fact(int: n) -> int: out {"
        " if (n <= 1) { out = 1; } else { out = n * fact(n - 1); } }"
        " conout(fact(5));",
        "120"
    );
    expectOutput(
        "functions are hoisted",
        "conout(f()); def func f() -> int: out { out = 42; }",
        "42"
    );
    expectOutput(
        "functions can see top-level variables declared later",
        "def func f() -> int: out { out = g; } var int: g = 9; conout(f());",
        "9"
    );
    expectOutput(
        "arguments with side effects evaluate left to right",
        "def func f(string: a, string: b) -> string: out {"
        " out = a; conout(b); } conout(f(conin(), conin()));",
        "BA",
        "A\nB\n"
    );
}

void testInput() {
    std::cout << "input\n";

    expectOutput(
        "conin() reads a string line",
        "conout(conin());",
        "hello",
        "hello\n"
    );
    expectOutput(
        "conin(type: int) converts strictly",
        "conout(conin(type: int) * 2);",
        "42",
        "21\n"
    );
    expectOutput(
        "conin(type: bool) reads true and false",
        "conout(conin(type: bool)); conout(conin(type: bool));",
        "truefalse",
        "true\nfalse\n"
    );
}

void testErrors() {
    std::cout << "errors\n";

    expectRuntimeError(
        "overflow is a runtime error",
        "var int: x = 2000000000 + 2000000000;",
        "Integer overflow in arithmetic"
    );
    expectRuntimeError(
        "type mismatch at declaration is a runtime error",
        "var int: x = \"not an int\";",
        "Type mismatch in declaration of 'x'"
    );
    expectRuntimeError(
        "a non-bool if condition is a runtime error",
        "if (1) { }",
        "if condition must be a bool, got int"
    );
    expectRuntimeError(
        "argument type mismatch is a runtime error",
        "def func f(int: a) {} f(\"s\");",
        "Type mismatch in argument 'a' of f"
    );

    expectCompileError(
        "undefined names are compile errors",
        "conout(missing);",
        "Undefined variable: missing"
    );
    expectCompileError(
        "unknown functions are compile errors",
        "conout(nope());",
        "Unknown function: nope"
    );
    expectCompileError(
        "wrong argument counts are compile errors",
        "def func f(int: a) {} f(1, 2);",
        "expects 1 argument(s), got 2"
    );
    expectCompileError(
        "return outside a function is a compile error",
        "return 1;",
        "return outside a function"
    );
}

} // namespace

int main() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() /
        ("vectx_compiler_tests_" + std::to_string(caseCounter));
    // caseCounter is used as a seed; the per-case counter starts fresh below.
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
    std::filesystem::create_directories(dir, ignored);
    workDir = dir.string();

    testExpressions();
    testControlFlow();
    testFunctions();
    testInput();
    testErrors();

    std::filesystem::remove_all(dir, ignored);

    std::cout << "\n" << (checks - failures) << "/" << checks
              << " compiler checks passed\n";
    return failures == 0 ? 0 : 1;
}
