#pragma once

#include "AST.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

// Ahead-of-time compiler for VECTx.
//
// It walks the same AST the interpreter walks and emits a single, standalone
// C++17 translation unit (the runtime is pasted in from CompilerRuntime.hpp).
// The vectx driver then hands that file to the system C++ compiler to produce
// a native executable. No part of VECTx is needed to *run* the result.
//
// Compiling also moves some checks earlier: references to undefined names,
// unknown functions and the wrong number of arguments become compile-time
// errors instead of runtime errors. All remaining checks (type mismatches,
// division by zero, bad conditions, ...) are emitted as calls into the runtime
// so that error messages match the interpreter's.
class Compiler {
public:
    std::string generate(const Program& program);

    // Escapes `value` so it can be pasted into generated C++ as a narrow
    // string literal, preserving the exact bytes at run time.
    static std::string cppStringLiteral(const std::string& value);

private:
    struct FunctionContext {
        std::string name;
        bool hasReturnVariable = false;
        VariableType returnType = VariableType::Any;
        std::string returnCppName;
    };

    std::string out_;
    unsigned tempCounter_ = 0;
    int indent_ = 0;

    // Every declaration gets its own C++ identifier, so shadowing (and even a
    // redeclaration in the same scope) never collides. These stacks map the
    // source name to that identifier and to its declared type.
    std::vector<std::map<std::string, std::string>> names_;
    std::vector<std::map<std::string, VariableType>> types_;

    std::map<std::string, const FunctionStmt*> functions_;
    std::set<const VariableDeclStmt*> globalDeclarations_;
    std::vector<FunctionContext> functionStack_;

    void line(const std::string& text = "");

    void pushScope();
    void popScope();

    static std::string mangleVariable(const std::string& name);
    static std::string mangleFunction(const std::string& name);
    static std::string vt(VariableType type);

    std::string temp(const std::string& prefix);
    std::string freshName(const std::string& name, const std::string& suffix);

    // Registers a new variable in the current scope and emits its C++
    // declaration, bound to `initializer`. The returned string is the C++
    // identifier to read from.
    std::string declareVariable(
        const std::string& name,
        VariableType type,
        const std::string& initializer
    );

    // Top-level variables live at file scope so functions can see them. They
    // are created once (as null Values) before functions are emitted, then
    // assigned in main in source order.
    void registerGlobal(const VariableDeclStmt& declaration);
    void emitGlobalDeclaration(const VariableDeclStmt& declaration);
    std::string parameterList(const FunctionStmt& function) const;

    // Resolves a variable name to its mangled C++ identifier. Throws for an
    // unknown name, which the driver reports as a compile error.
    std::string variableRef(const std::string& name) const;
    VariableType declaredType(const std::string& name) const;

    void emitProgram(const Program& program);
    void emitFunction(const FunctionStmt& function);
    void emitStatement(const Stmt& statement);
    void emitBlock(const BlockStmt& block, bool ownScope);
    std::string emitTypeCheck(
        const std::string& value,
        VariableType type,
        const std::string& message
    );

    std::string emitExpression(const Expr& expression);
};
