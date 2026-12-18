#pragma once

// The C++ runtime that every compiled VECTx program carries with it.
//
// The compiler emits a single, self-contained translation unit: it pastes this
// text in, then the translated program. Keeping the runtime embedded (instead
// of #include-ing a header from the source tree) means the generated .cpp can
// be handed to any C++17 compiler, on any machine, with no VECTx headers
// nearby. The executable that comes out is an ordinary native binary: it does
// not need the vectx driver, the interpreter, or the AST at run time.
//
// The semantics here mirror src/Interpreter.cpp on purpose: a program should
// behave the same whether it is interpreted (--interpret) or compiled (the
// default), including the error messages.
namespace vectx_compiler_runtime {

inline const char* const kVECTxRuntime = R"VECTX_RUNTIME(
// ===== VECTx native runtime (generated file, do not edit) =====
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <variant>

namespace vectx {

enum VT { VT_Int, VT_Float, VT_Bool, VT_Str, VT_Null, VT_Any };

struct Value {
    VT type;
    std::variant<std::monostate, long long, double, bool, std::string> data;

    Value() : type(VT_Null), data(std::monostate{}) {}
    Value(long long v) : type(VT_Int), data(v) {}
    Value(int v) : type(VT_Int), data(static_cast<long long>(v)) {}
    Value(double v) : type(VT_Float), data(v) {}
    Value(bool v) : type(VT_Bool), data(v) {}
    Value(const std::string& v) : type(VT_Str), data(v) {}
    Value(const char* v) : type(VT_Str), data(std::string(v)) {}
};

inline const char* typeName(VT t) {
    switch (t) {
        case VT_Int:   return "int";
        case VT_Float: return "float";
        case VT_Bool:  return "bool";
        case VT_Str:   return "string";
        case VT_Null:  return "null";
        case VT_Any:   return "any";
    }
    return "unknown";
}

inline bool isNumber(const Value& v) {
    return v.type == VT_Int || v.type == VT_Float;
}

inline double asNumber(const Value& v) {
    if (v.type == VT_Int)  return static_cast<double>(std::get<long long>(v.data));
    if (v.type == VT_Float) return std::get<double>(v.data);
    throw std::runtime_error("Value is not numeric");
}

// 'any' accepts every value that actually carries data; concrete types need
// an exact match. This is the same rule the interpreter's isOfType uses.
inline bool isOfType(const Value& v, VT t) {
    if (t == VT_Any)   return v.type != VT_Null;
    if (t == VT_Null)  return v.type == VT_Null;
    if (t == VT_Float) return v.type == VT_Float;
    return v.type == t;
}

inline Value defaultFor(VT t) {
    switch (t) {
        case VT_Int:   return Value(0);
        case VT_Float: return Value(0.0);
        case VT_Bool:  return Value(false);
        case VT_Str:   return Value(std::string());
        default:       return Value();
    }
}

// Shared by declarations, assignments, arguments and returns. 'any' imposes
// no constraint, so only concrete types are checked.
inline Value vxCheckType(const Value& v, VT t, const char* message) {
    if (t == VT_Any || t == VT_Null) {
        return v; // dynamic 'any', and the internal 'no data' marker
    }
    if (!isOfType(v, t)) {
        throw std::runtime_error(message);
    }
    return v;
}

// int op int stays an int, computed wide and range checked so overflow is an
// error rather than undefined behaviour or a silent wrap.
inline Value intArithmetic(const char* op, long long a, long long b) {
    long long result;
    std::string which(op);
    if (which == "+")      result = a + b;
    else if (which == "-") result = a - b;
    else if (which == "*") result = a * b;
    else throw std::runtime_error("Operator does not preserve the integer type");

    if (result < std::numeric_limits<int>::min() ||
        result > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Integer overflow in arithmetic");
    }
    return Value(result);
}

inline Value vxAdd(const Value& a, const Value& b) {
    if (!isNumber(a) || !isNumber(b))
        throw std::runtime_error("Arithmetic operators require numeric operands");
    if (a.type == VT_Int && b.type == VT_Int)
        return intArithmetic("+", std::get<long long>(a.data), std::get<long long>(b.data));
    return Value(asNumber(a) + asNumber(b));
}

inline Value vxSub(const Value& a, const Value& b) {
    if (!isNumber(a) || !isNumber(b))
        throw std::runtime_error("Arithmetic operators require numeric operands");
    if (a.type == VT_Int && b.type == VT_Int)
        return intArithmetic("-", std::get<long long>(a.data), std::get<long long>(b.data));
    return Value(asNumber(a) - asNumber(b));
}

inline Value vxMul(const Value& a, const Value& b) {
    if (!isNumber(a) || !isNumber(b))
        throw std::runtime_error("Arithmetic operators require numeric operands");
    if (a.type == VT_Int && b.type == VT_Int)
        return intArithmetic("*", std::get<long long>(a.data), std::get<long long>(b.data));
    return Value(asNumber(a) * asNumber(b));
}

// Division always widens to float, because 5 / 2 has no integer answer.
inline Value vxDiv(const Value& a, const Value& b) {
    if (!isNumber(a) || !isNumber(b))
        throw std::runtime_error("Arithmetic operators require numeric operands");
    double rhs = asNumber(b);
    if (rhs == 0) throw std::runtime_error("Division by zero");
    return Value(asNumber(a) / rhs);
}

inline Value vxEqual(const Value& a, const Value& b) {
    if (a.type != b.type) return Value(false);
    switch (a.type) {
        case VT_Int:   return Value(std::get<long long>(a.data) == std::get<long long>(b.data));
        case VT_Float: return Value(std::get<double>(a.data) == std::get<double>(b.data));
        case VT_Bool:  return Value(std::get<bool>(a.data) == std::get<bool>(b.data));
        case VT_Str:   return Value(std::get<std::string>(a.data) == std::get<std::string>(b.data));
        default:       return Value(true); // null == null
    }
}

inline Value vxNotEqual(const Value& a, const Value& b) {
    if (a.type != b.type) return Value(true);
    switch (a.type) {
        case VT_Int:   return Value(std::get<long long>(a.data) != std::get<long long>(b.data));
        case VT_Float: return Value(std::get<double>(a.data) != std::get<double>(b.data));
        case VT_Bool:  return Value(std::get<bool>(a.data) != std::get<bool>(b.data));
        case VT_Str:   return Value(std::get<std::string>(a.data) != std::get<std::string>(b.data));
        default:       return Value(false);
    }
}

inline Value vxCompare(const char* op, const Value& a, const Value& b) {
    if (!isNumber(a) || !isNumber(b))
        throw std::runtime_error("Comparison operators require numeric operands");
    double x = asNumber(a), y = asNumber(b);
    std::string which(op);
    if (which == "<")  return Value(x < y);
    if (which == "<=") return Value(x <= y);
    if (which == ">")  return Value(x > y);
    if (which == ">=") return Value(x >= y);
    throw std::runtime_error("Unknown comparison operator");
}

// The operands are lambdas so the right one is only evaluated when the left
// one does not already decide the result.
template <class L, class R>
inline Value vxAnd(L&& left, R&& right) {
    Value a = left();
    if (a.type != VT_Bool)
        throw std::runtime_error(std::string("'&&' requires a bool, got ") + typeName(a.type));
    if (!std::get<bool>(a.data)) return Value(false);
    Value b = right();
    if (b.type != VT_Bool)
        throw std::runtime_error(std::string("'&&' requires a bool, got ") + typeName(b.type));
    return Value(std::get<bool>(b.data));
}

template <class L, class R>
inline Value vxOr(L&& left, R&& right) {
    Value a = left();
    if (a.type != VT_Bool)
        throw std::runtime_error(std::string("'||' requires a bool, got ") + typeName(a.type));
    if (std::get<bool>(a.data)) return Value(true);
    Value b = right();
    if (b.type != VT_Bool)
        throw std::runtime_error(std::string("'||' requires a bool, got ") + typeName(b.type));
    return Value(std::get<bool>(b.data));
}

inline Value vxIsType(const Value& v, VT t) {
    if (t == VT_Any)   return Value(v.type != VT_Null);
    if (t == VT_Null)  return Value(v.type == VT_Null);
    if (t == VT_Int)   return Value(v.type == VT_Int);
    if (t == VT_Float) return Value(v.type == VT_Float);
    if (t == VT_Bool)  return Value(v.type == VT_Bool);
    return Value(v.type == VT_Str);
}

inline Value vxCondition(const Value& v) {
    if (v.type != VT_Bool)
        throw std::runtime_error(std::string("if condition must be a bool, got ") + typeName(v.type));
    return v;
}

inline bool vxCond(const Value& v) {
    return std::get<bool>(vxCondition(v).data);
}

inline Value vxConout(const Value& v) {
    switch (v.type) {
        case VT_Int:   std::cout << std::get<long long>(v.data); break;
        case VT_Float: std::cout << std::get<double>(v.data); break;
        case VT_Bool:  std::cout << (std::get<bool>(v.data) ? "true" : "false"); break;
        case VT_Str:   std::cout << std::get<std::string>(v.data); break;
        case VT_Null:  std::cout << "null"; break;
        case VT_Any:   break; // never a runtime value's own type
    }
    // Builtins that print return a value with no data, as in the interpreter.
    return Value();
}

inline Value conin() {
    std::string line;
    if (!std::getline(std::cin, line))
        throw std::runtime_error("conin() reached the end of input without a line");
    return Value(line);
}

inline Value coninTyped(VT type) {
    std::string line;
    while (true) {
        if (!std::getline(std::cin, line))
            throw std::runtime_error("conin() reached the end of input without a line");
        if (type == VT_Str || type == VT_Any || type == VT_Null) break;
        if (line.find_first_not_of(" \t\r") != std::string::npos) break;
    }

    if (type == VT_Str || type == VT_Any || type == VT_Null) return Value(line);

    if (type == VT_Bool) {
        if (line == "true")  return Value(true);
        if (line == "false") return Value(false);
        throw std::runtime_error(
            "conin(type: bool) expected 'true' or 'false', got \"" + line + "\""
        );
    }

    std::size_t first = line.find_first_not_of(" \t\r");
    if (first != std::string::npos)
        line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);

    std::size_t used = 0;
    try {
        if (type == VT_Int) {
            long long value = std::stoll(line, &used);
            if (used != line.size()) throw std::invalid_argument("trailing");
            if (value < std::numeric_limits<int>::min() ||
                value > std::numeric_limits<int>::max())
                throw std::out_of_range("out of int range");
            return Value(value);
        }
        double value = std::stod(line, &used);
        if (used != line.size()) throw std::invalid_argument("trailing");
        return Value(value);
    } catch (const std::exception&) {
        throw std::runtime_error(
            std::string("conin(type: ") +
            (type == VT_Int ? "int" : "float") +
            ") expected a number, got \"" + line + "\""
        );
    }
}

} // namespace vectx
// ===== end of VECTx native runtime =====
)VECTX_RUNTIME";

} // namespace vectx_compiler_runtime
