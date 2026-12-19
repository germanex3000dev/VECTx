#include "Compiler.hpp"
#include "Interpreter.hpp"
#include "Lexer.hpp"
#include "Parser.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Could not open file: " + path);
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void writeFile(const std::string& path, const std::string& contents) {
    std::ofstream file(path);
    if (!file) {
        throw std::runtime_error("Could not write file: " + path);
    }
    file << contents;
}

std::string shellQuote(const std::string& text) {
    std::string quoted = "'";
    for (char c : text) {
        if (c == '\'') {
            quoted += "'\\''";
        } else {
            quoted += c;
        }
    }
    quoted += "'";
    return quoted;
}

std::string cppCompiler() {
    const char* fromEnvironment = std::getenv("CXX");
    if (fromEnvironment != nullptr && fromEnvironment[0] != '\0') {
        return fromEnvironment;
    }
    return "g++";
}

// The compiler command may be a bare executable name or a full command; only
// a single token is quoted as a path.
std::string compilerCommand() {
    std::string compiler = cppCompiler();
    if (compiler.find(' ') == std::string::npos) {
        return shellQuote(compiler);
    }
    return compiler;
}

std::string defaultOutputName(const std::string& input) {
    std::filesystem::path path(input);
    if (path.has_extension()) {
        if (path.extension() == ".vex") return path.stem().string();
        return path.filename().string();
    }
    return path.filename().string() + ".out";
}

std::string uniqueTempPath(const std::string& extension) {
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("vectx_generated_" + std::to_string(stamp) + extension);
    return path.string();
}

void printHelp(const char* programName) {
    std::cout
        << "VECTx - a small compiled, statically typed language\n\n"
        << "Usage: " << programName << " [options] <script.vex>\n\n"
        << "VECTx compiles a .vex script into a native executable. The\n"
        << "result does not need VECTx at run time.\n\n"
        << "Options:\n"
        << "  -o <file>       name of the produced executable\n"
        << "  --emit-cpp      write generated C++ instead of compiling it\n"
        << "  --interpret     run the script with the legacy interpreter\n"
        << "  -h, --help      show this message\n\n"
        << "With no -o, the executable is named after the script (e.g.\n"
        << "calc.vex produces ./calc).\n\n"
        << "AI DISCLAIMER: VECTx and this compiler were created with AI\n"
        << "assistance. Review generated source before using it. See\n"
        << "DISCLAIMER.md in the repository for the full disclaimer.\n";
}

void interpret(const std::string& source) {
    Lexer lexer(source);
    auto tokens = lexer.tokenize();
    Parser parser(tokens);
    Program program = parser.parse();
    Interpreter interpreter;
    interpreter.execute(program);
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        std::string input;
        std::string output;
        bool haveOutput = false;
        bool emitCpp = false;
        bool interpretMode = false;

        for (int i = 1; i < argc; ++i) {
            std::string argument = argv[i];

            if (argument == "-h" || argument == "--help") {
                printHelp(argv[0]);
                return 0;
            }

            if (argument == "-o") {
                if (i + 1 >= argc) {
                    std::cerr << "Error: -o needs a file name\n";
                    return 1;
                }
                output = argv[++i];
                haveOutput = true;
                continue;
            }

            if (argument == "--emit-cpp") {
                emitCpp = true;
                continue;
            }

            if (argument == "--interpret") {
                interpretMode = true;
                continue;
            }

            if (!argument.empty() && argument[0] == '-') {
                std::cerr << "Error: unknown option: " << argument << "\n";
                return 1;
            }

            if (!input.empty()) {
                std::cerr << "Error: more than one input file given\n";
                return 1;
            }
            input = argument;
        }

        if (input.empty()) {
            printHelp(argv[0]);
            return 0;
        }

        std::string source = readFile(input);

        if (interpretMode) {
            interpret(source);
            return 0;
        }

        if (!haveOutput) {
            output = defaultOutputName(input);
        }

        Lexer lexer(source);
        auto tokens = lexer.tokenize();
        Parser parser(tokens);
        Program program = parser.parse();

        Compiler compiler;
        std::string generated = compiler.generate(program);

        if (emitCpp) {
            std::string cppPath = output + ".cpp";
            writeFile(cppPath, generated);
            std::cout << "Wrote generated C++: " << cppPath << '\n';
            return 0;
        }

        std::string cppPath = uniqueTempPath(".cpp");
        writeFile(cppPath, generated);

        std::string command = compilerCommand() +
            " -std=c++17 -O2 -o " + shellQuote(output) + " " +
            shellQuote(cppPath);

        if (std::system(command.c_str()) != 0) {
            std::cerr << "Error: native compilation failed.\n"
                      << "Generated source kept at: " << cppPath << '\n';
            return 1;
        }

        std::error_code ignored;
        std::filesystem::remove(cppPath, ignored);

        std::cout << "Compiled " << input << " -> " << output << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
