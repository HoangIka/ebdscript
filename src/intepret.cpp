#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <vector>
#include <memory>
#include <functional>
#include <type_traits>
#include <cstring>
#include <iomanip>
#include <thread>
#include <chrono>
#include <regex>

#include "../include/Ecmp_flag.hpp"
#include "../include/Eopcode.hpp"
#include "../include/Etype.hpp"
#include "../include/Esyscall_table.hpp"
#include "../include/intellisense_config.hpp"

typedef std::vector<std::string> INSTRUCTION;
typedef uint64_t LOCATION;
typedef LOCATION HEXADECIMAL;
typedef LOCATION LLINE;

std::ifstream file;
std::unordered_map<LOCATION, std::streampos> lineOffsets;

std::unordered_map<LOCATION, HEXADECIMAL> vStack;
std::unordered_map<LOCATION, HEXADECIMAL> vParam;
std::unordered_map<LOCATION, float> vFstack;
std::unordered_map<LOCATION, float> vFparam;
std::unordered_map<LOCATION, double> vDstack;
std::unordered_map<LOCATION, double> vDparam;

LOCATION calling = 0;
LOCATION line = 1;
std::vector<LLINE> current_line;
long long lineC = -1;
bool is_jump = false;

template <typename T>
std::string number_to_hex(T number, bool with_prefix = true) {
    std::stringstream ss;
    if (with_prefix) ss << "0x";

    if constexpr (std::is_same<T, char>::value || std::is_same<T, unsigned char>::value) {
        ss << std::setw(2)
           << std::setfill('0')
           << std::hex
           << std::uppercase
           << static_cast<unsigned int>(number);  // cast để tránh in ký tự
    } else if constexpr (std::is_integral<T>::value) {
        constexpr size_t hex_digits = sizeof(T) * 2;
        ss << std::setw(hex_digits)
           << std::setfill('0')
           << std::hex
           << std::uppercase
           << static_cast<typename std::make_unsigned<T>::type>(number);
    } else if constexpr (std::is_floating_point<T>::value) {
        using UInt = typename std::conditional<sizeof(T) == 4, uint32_t, uint64_t>::type;
        UInt bits;
        std::memcpy(&bits, &number, sizeof(T));

        constexpr size_t hex_digits = sizeof(UInt) * 2;
        ss << std::setw(hex_digits)
           << std::setfill('0')
           << std::hex
           << std::uppercase
           << bits;
    } else {
        static_assert(std::is_arithmetic<T>::value, "T phải là kiểu số nguyên hoặc số thực");
    }

    return ss.str();
}

// template <typename T>
// std::string number_to_hex(T number, bool with_prefix = true) {
//     std::stringstream ss;
//     if (with_prefix) ss << "0x";

//     if constexpr (std::is_integral<T>::value) {
//         constexpr size_t hex_digits = sizeof(T) * 2;
//         ss << std::setw(hex_digits)
//            << std::setfill('0')
//            << std::hex
//            << std::uppercase
//            << static_cast<typename std::make_unsigned<T>::type>(number);
//     } else if constexpr (std::is_floating_point<T>::value) {
//         using UInt = typename std::conditional<sizeof(T) == 4, uint32_t, uint64_t>::type;
//         UInt bits;
//         std::memcpy(&bits, &number, sizeof(T));

//         constexpr size_t hex_digits = sizeof(UInt) * 2;
//         ss << std::setw(hex_digits)
//            << std::setfill('0')
//            << std::hex
//            << std::uppercase
//            << bits;
//     } else {
//         static_assert(std::is_arithmetic<T>::value, "T phải là kiểu số nguyên hoặc số thực");
//     }

//     return ss.str();
// }

template <typename T>
T hex_to_number(const std::string& hex_str) {
    std::string clean_hex = hex_str;
    if (clean_hex.size() >= 2 && clean_hex[0] == '0' && (clean_hex[1] == 'x' || clean_hex[1] == 'X')) {
        clean_hex = clean_hex.substr(2);
    }

    std::stringstream ss;
    ss << std::hex << clean_hex;

    if constexpr (std::is_same<T, char>::value || std::is_same<T, unsigned char>::value) {
        unsigned int value = 0;
        ss >> value;
        if (ss.fail() || value > 0xFF) throw std::invalid_argument("Chuỗi hex không hợp lệ hoặc vượt quá phạm vi char: " + hex_str);
        return static_cast<T>(value);
    } else if constexpr (std::is_integral<T>::value) {
        typename std::make_unsigned<T>::type value = 0;
        ss >> value;
        if (ss.fail()) throw std::invalid_argument("Chuỗi hex không hợp lệ: " + hex_str);
        return static_cast<T>(value);
    } else if constexpr (std::is_floating_point<T>::value) {
        using UInt = typename std::conditional<sizeof(T) == 4, uint32_t, uint64_t>::type;
        UInt bits = 0;
        ss >> bits;
        if (ss.fail()) throw std::invalid_argument("Chuỗi hex không hợp lệ: " + hex_str);
        T result;
        std::memcpy(&result, &bits, sizeof(T));
        return result;
    } else {
        static_assert(std::is_arithmetic<T>::value, "T phải là kiểu số nguyên hoặc số thực");
    }
}

// template <typename T>
// T hex_to_number(const std::string& hex_str) {
//     std::string clean_hex = hex_str;
//     if (clean_hex.size() >= 2 && clean_hex[0] == '0' && (clean_hex[1] == 'x' || clean_hex[1] == 'X')) {
//         clean_hex = clean_hex.substr(2);
//     }

//     std::stringstream ss;
//     ss << std::hex << clean_hex;

//     if constexpr (std::is_integral<T>::value) {
//         typename std::make_unsigned<T>::type value = 0;
//         ss >> value;
//         if (ss.fail()) throw std::invalid_argument("Chuỗi hex không hợp lệ: " + hex_str);
//         return static_cast<T>(value);
//     } else if constexpr (std::is_floating_point<T>::value) {
//         using UInt = typename std::conditional<sizeof(T) == 4, uint32_t, uint64_t>::type;
//         UInt bits = 0;
//         ss >> bits;
//         if (ss.fail()) throw std::invalid_argument("Chuỗi hex không hợp lệ: " + hex_str);
//         T result;
//         std::memcpy(&result, &bits, sizeof(T));
//         return result;
//     } else {
//         static_assert(std::is_arithmetic<T>::value, "T phải là kiểu số nguyên hoặc số thực");
//     }
// }

CMP_FLAG cmp_flag = CMP_FLAG::NONE;

enum class OPCODE {
    START,
    CALL,
    CALLEX,
    RET,
    
    SWP,
    FSWP,
    DSWP,
    
    MOV,
    STRG,

    PUSH,
    FPUSH,
    DPUSH,

    POP,
    FPOP,
    DPOP,
    
    CMP,
    FCMP,
    DCMP,

    JMP,
    JE,
    JNE,
    JZ,
    JNZ,
    JL,
    JG,
    JEL,
    JEG,

    SYSCALL,
    
    ADD,
    SUB,
    DIV,
    MUL,
    INC,
    DEC,
    NEG,
    
    FADD,
    FSUB,
    FDIV,
    FMUL,
    FINC,
    FDEC,
    FNEG,

    DADD,
    DSUB,
    DDIV,
    DMUL,
    DINC,
    DDEC,
    DNEG,
};

enum class TYPE {
    GET,
    SET,
    
    LOCATION,
    VALUE,
    STACK,
    INT,
    PARAMETER,
    FLOAT,
    DOUBLE,

    CMP,
    JMP,
    JE,
    JNE,
    JZ,
    JNZ,
    JL,
    JG,
    JEL,
    JEG,

    ADD,
    SUB,
    DIV,
    MUL,
    INC,
    DEC,
    NEG
};
std::unordered_map<std::string, OPCODE> opcode {
    {"START", OPCODE::START},
    {"CALL", OPCODE::CALL},
    {"CALLEX", OPCODE::CALLEX},
    {"RET", OPCODE::RET},
    
    {"SWP", OPCODE::SWP},
    {"FSWP", OPCODE::FSWP},
    {"DSWP", OPCODE::DSWP},
    
    {"MOV", OPCODE::MOV},

    {"STRG", OPCODE::STRG},

    {"PUSH", OPCODE::PUSH},
    {"FPUSH", OPCODE::FPUSH},
    {"DPUSH", OPCODE::DPUSH},

    {"POP", OPCODE::POP},
    {"FPOP", OPCODE::FPOP},
    {"DPOP", OPCODE::DPOP},

    {"SYSCALL", OPCODE::SYSCALL},
    
    {"CMP", OPCODE::CMP},
    
    {"FCMP", OPCODE::FCMP},
    {"DCMP", OPCODE::DCMP},

    {"JMP", OPCODE::JMP},
    {"JE", OPCODE::JE},
    {"JNE", OPCODE::JNE},
    {"JZ", OPCODE::JZ},
    {"JNZ", OPCODE::JNZ},
    {"JL", OPCODE::JL},
    {"JG", OPCODE::JG},
    {"JEL", OPCODE::JEL},
    {"JEG", OPCODE::JEG},

    {"ADD", OPCODE::ADD},
    {"SUB", OPCODE::SUB},
    {"DIV", OPCODE::DIV},
    {"MUL", OPCODE::MUL},
    {"INC", OPCODE::INC},
    {"DEC", OPCODE::DEC},
    {"NEG", OPCODE::NEG},

    {"FADD", OPCODE::FADD},
    {"FSUB", OPCODE::FSUB},
    {"FDIV", OPCODE::FDIV},
    {"FMUL", OPCODE::FMUL},
    {"FINC", OPCODE::FINC},
    {"FDEC", OPCODE::FDEC},
    {"FNEG", OPCODE::FNEG},
    
    {"DADD", OPCODE::DADD},
    {"DSUB", OPCODE::DSUB},
    {"DDIV", OPCODE::DDIV},
    {"DMUL", OPCODE::DMUL},
    {"DINC", OPCODE::DINC},
    {"DDEC", OPCODE::DDEC},
    {"DNEG", OPCODE::DNEG},
};
std::vector<INSTRUCTION> SOURCES {

};
#define FILE

bool isInteger(const std::string& s) {
    std::regex re(R"(^[+-]?\d+$)");
    return std::regex_match(s, re);
}

bool isFloat(const std::string& s) {
    std::regex re(R"(^[+-]?(\d+\.\d*|\.\d+)([eE][+-]?\d+)?$)");
    return std::regex_match(s, re);
}

enum class NumberType { Integer, Float, Invalid };

NumberType detectNumberType(const std::string& s) {
    if (isInteger(s)) return NumberType::Integer;
    if (isFloat(s)) return NumberType::Float;
    return NumberType::Invalid;
}

bool isPureHex(const std::string& s) {
    if (s.size() < 3 || s[0] != '0' || s[1] != 'x') return false;
    for (size_t i = 2; i < s.size(); ++i) {
        char c = s[i];
        if (!std::isxdigit(c)) return false; // không phải ký tự hexa
    }
    return true;
}

enum class REGISTER {
    NONE,

    RST, // reg-stack
    RPR, // reg-parameter
    RRT, // reg-return
};

struct Type {
    REGISTER reg = REGISTER::NONE;
    union {
        LOCATION i;
        float f;
        double d;
    } value;
    LOCATION location = 0;
};

std::unordered_map<std::string, REGISTER> registr{
    {"$RST", REGISTER::RST}, // reg-stack
    {"$RPR", REGISTER::RPR}, // reg-parameter
    {"$RRT", REGISTER::RRT}, // reg-return
};

struct Entry {
    std::string hex = "0x0000000000000000";
    enum class DATA_TYPE {
        NONE,
        INT,
        FLOAT,
        DOUBLE
    } type = DATA_TYPE::NONE;
    LOCATION pos = 0;
};

std::unordered_map<LOCATION, Entry> vstack;
std::unordered_map<LOCATION, Entry> vparam;
std::unordered_map<LOCATION, Entry> vret;

#define __THROW_ERROR_CODE(text) throw std::runtime_error("at line: " + std::to_string(line) + ", " + text + "\n")
#define __ENTRY_DATA auto
#define __GET_VALUE(entry) \
    ((entry.type == Entry::DATA_TYPE::INT) ? hex_to_number<LOCATION>(entry.hex) : \
    ((entry.type == Entry::DATA_TYPE::FLOAT) ? hex_to_number<float>(entry.hex) : \
    ((entry.type == Entry::DATA_TYPE::DOUBLE) ? hex_to_number<double>(entry.hex) : hex_to_number<LOCATION>(entry.hex))))

#define __OPERATION_NUMBER(a, b, op) \
    switch(op) { \
        case '+': { \
            a += b; \
            break; \
        } \
        case '-': { \
            a -= b; \
            break; \
        } \
        case '*': { \
            a *= b; \
            break; \
        } \
        case '/': { \
            if(a == 0 || b == 0) \
                __THROW_ERROR_CODE("cannot divide 0."); \
            a /= b; \
            break; \
        } \
    }

Entry getLocationV(const std::string& token, LOCATION index = 0) {
    Entry empty;
    if(token.starts_with("$")) {
        if(registr.contains(token)) {
            switch(registr[token]) {
                case REGISTER::RST: {
                    if(vstack.contains(index))
                        return vstack[index];
                    return empty;
                }
                case REGISTER::RPR: {
                    if(vparam.contains(index))
                        return vparam[index];
                    return empty;
                }
                case REGISTER::RRT: {
                    if(vret.contains(index))
                        return vret[index];
                    return empty;
                }
            }
        }
    }
    return empty;
}

void setLocationV(const std::string& token, const std::string& value, LOCATION index = 0, Entry::DATA_TYPE type = Entry::DATA_TYPE::INT) {
    if(token.starts_with('$') && registr.contains(token)) {
        switch(registr[token]) {
            case REGISTER::RST: {
                vstack[index] = {value, type, index};
                break;
            }
            case REGISTER::RPR: {
                vparam[index] = {value, type, index};
                break;
            }
            case REGISTER::RRT: {
                vret[index] = {value, type, index};
                break;
            }
        }
    }
}

void resolve_set(INSTRUCTION& tokens, const std::string& value, LOCATION index = 1, Entry::DATA_TYPE type = Entry::DATA_TYPE::INT, LOCATION index2 = 0) {
    if(tokens.size() < index)
        return;
    std::string t = tokens[index];

    if(t.starts_with("[") && t.ends_with("]")) {
        // [0x0000] -> 0x0000
        std::string token = t.substr(1, t.length() - 2);

        size_t pos = token.find_first_of("+-*/");

        std::string left, right;
        char op = '\0';

        if (pos != std::string_view::npos) {
            op = token[pos];
            left = token.substr(0, pos); // có thể rỗng
            right = token.substr(pos + 1); // có thể rỗng
        } else {
            // không có toán tử → toàn bộ là một vế
            left = token;
        }
        if(!left.empty() && !right.empty()) {
            if(left.starts_with('$') && right.starts_with("0x")) {
                
                auto loc1 = getLocationV(left);
                __OPERATION_NUMBER(loc1.pos, hex_to_number<LOCATION>(right), op)
                setLocationV(left, value, loc1.pos, type);

                return;
            } else if(left.starts_with("0x") && right.starts_with('$')) {

                auto loc1 = getLocationV(right);
                __OPERATION_NUMBER(loc1.pos, hex_to_number<LOCATION>(left), op);
                setLocationV(right, value, loc1.pos, type);
                return;

            } else if(left.starts_with('$') && right.starts_with('$')) {
                
                auto loc1 = getLocationV(left);
                auto loc2 = getLocationV(right);
                __ENTRY_DATA index = __GET_VALUE(loc2);
                __OPERATION_NUMBER(loc1.pos, index, op);
                setLocationV(left, value, loc1.pos, type);
                return;

            } else 
                __THROW_ERROR_CODE("expression \"" + t + "\" is invalid.\n");
            
        } else if(!left.empty()) {
            setLocationV(left, value, index2, type);
            return;
        } else if(!right.empty()) {
            setLocationV(right, value, index2, type);
            return;
        }
    } else if(t.starts_with('$')) {
        setLocationV(t, value, index2, type);
        return;
    }
}

Entry resolve(INSTRUCTION& tokens, LOCATION index = 1, LOCATION index2 = 0) { 
    Entry result;
    if(tokens.size() < index)
        return result;
    
    std::string t = tokens[index];

    if(t.starts_with("[") && t.ends_with("]")) {
        // [0x0000] -> 0x0000
        std::string token = t.substr(1, t.length() - 2);

        size_t pos = token.find_first_of("+-*/");

        std::string left, right;
        char op = '\0';

        if (pos != std::string_view::npos) {
            op = token[pos];
            left = token.substr(0, pos); // có thể rỗng
            right = token.substr(pos + 1); // có thể rỗng
        } else {
            // không có toán tử → toàn bộ là một vế
            left = token;
        }
        if(!left.empty() && !right.empty()) {
            if(left.starts_with('$') && right.starts_with("0x")) {

                auto loc1 = getLocationV(left);
                __OPERATION_NUMBER(loc1.pos, hex_to_number<LOCATION>(right), op)
                return getLocationV(left, loc1.pos + index2);

            } else if(left.starts_with("0x") && right.starts_with('$')) {
                
                auto loc1 = getLocationV(right);
                __OPERATION_NUMBER(loc1.pos, hex_to_number<LOCATION>(left), op)
                return getLocationV(right, loc1.pos + index2);

            } else if(left.starts_with('$') && right.starts_with('$')) {

                auto loc1 = getLocationV(left);
                auto loc2 = getLocationV(right);
                __ENTRY_DATA pos = __GET_VALUE(loc2);
                __OPERATION_NUMBER(loc1.pos, pos, op)
                return getLocationV(left, loc1.pos + index2);

            } else 
                __THROW_ERROR_CODE("expression \"" + t + "\" is invalid.");
            
        } else if(!left.empty()) {
            return getLocationV(left, index2);
        } else if(!right.empty()) {
            return getLocationV(right, index2);
        }
        
        __THROW_ERROR_CODE("expression \"" + t + "\" is invalid.");
    
    } else if(t.starts_with('$')) {
        return getLocationV(t, index2);
    } else if(t.starts_with("0x")) {
        result.hex = t;
        result.type = Entry::DATA_TYPE::INT;
    }
    return result;
}


void removeLocationV(const std::string& token, LOCATION index = 0) {
    if(token.starts_with('$') && registr.contains(token)) {
        switch(registr[token]) {
            case REGISTER::RST: {
                if(vstack.contains(index))
                    vstack.erase(index);
                break;
            }
            case REGISTER::RPR: {
                if(vparam.contains(index))
                    vparam.erase(index);
                break;
            }
            case REGISTER::RRT: {
                if(vret.contains(index))
                    vret.erase(index);
                break;
            }
        }
    }
}

void resolve_n_remove(INSTRUCTION&tokens, LOCATION index1 = 1, LOCATION index2 = 0) {
    if(tokens.size() < index1)
        __THROW_ERROR_CODE("fewer argument.");
    
    std::string t = tokens[index1];

    if(t.starts_with("[") && t.ends_with("]")) {
        // [0x0000] -> 0x0000
        std::string token = t.substr(1, t.length() - 2);

        size_t pos = token.find_first_of("+-*/");

        std::string left, right;
        char op = '\0';

        if (pos != std::string_view::npos) {
            op = token[pos];
            left = token.substr(0, pos); // có thể rỗng
            right = token.substr(pos + 1); // có thể rỗng
        } else {
            // không có toán tử → toàn bộ là một vế
            left = token;
        }
        if(!left.empty() && !right.empty()) {
            if(left.starts_with('$') && right.starts_with("0x")) {
                
                auto loc1 = getLocationV(left);
                __OPERATION_NUMBER(loc1.pos, hex_to_number<LOCATION>(right), op)
                removeLocationV(left, loc1.pos);
                return;

            } else if(left.starts_with("0x") && right.starts_with('$')) {
                
                auto loc1 = getLocationV(right);
                __OPERATION_NUMBER(loc1.pos, hex_to_number<LOCATION>(left), op)
                removeLocationV(right, loc1.pos + index2);
                return;
                
            } else if(left.starts_with('$') && right.starts_with('$')) {

                auto loc1 = getLocationV(right);
                auto loc2 = getLocationV(left);
                __ENTRY_DATA pos = __GET_VALUE(loc2);
                __OPERATION_NUMBER(loc1.pos, pos, op)
                removeLocationV(left, loc1.pos + index2);
                return;

            } else 
                __THROW_ERROR_CODE("expression \"" + t + "\" is invalid.\n");
        } else if(!left.empty()){
            removeLocationV(left, index2);
            return;
        } else if(!right.empty()) {
            removeLocationV(right, index2);
            return;
        }
        __THROW_ERROR_CODE("expression: \"" + left + "\" is invalid.");
    
    } else if(t.starts_with('$')) {
        removeLocationV(t, index2);
    } else
        __THROW_ERROR_CODE("is not an address.");
}

void start(INSTRUCTION& instr) {
    // START <LOCATION>
    auto loc1 = hex_to_number<LOCATION>(instr[1]);

#ifndef FILE
    line = static_cast<LOCATION>(loc1 - 2);
#else
    LOCATION targetLine = static_cast<LOCATION>(loc1 - 1);
    if (lineOffsets.contains(targetLine)) {
        line = targetLine;
    } else 
        throw std::runtime_error("[start] line not found, line: " + std::to_string(targetLine) + "\n");
#endif
}

void call_func(INSTRUCTION& instr) {
    // CALL <LOCATION>
    auto loc1 = hex_to_number<LOCATION>(instr[1]);
    current_line.push_back(line + 1); // lưu dòng sau CALL để RET quay về

#ifndef FILE
    line = static_cast<LOCATION>(loc1 - 2);
#else
    LOCATION targetLine = static_cast<LOCATION>(loc1 - 1);
    if (lineOffsets.contains(targetLine)) {
        line = targetLine;
    } else {
        std::cerr << "[call_func] line not found " << targetLine << "\n";
    }
#endif
    ++calling;
}

void ret(INSTRUCTION& instr) {
    if (instr.size() == 1 && !current_line.empty()) {
        line = current_line.back();
        current_line.pop_back();
        --calling;
    }
}

void swp(INSTRUCTION& instr, TYPE to = TYPE::INT) {
    if (instr.size() < 3) return;
    
    auto loc2 = resolve(instr, 2);
    auto loc3 = resolve(instr, 3);
    if(to == TYPE::INT) {
        __ENTRY_DATA length = __GET_VALUE(loc3);
        if(length != 0)
            for(LOCATION i = 0; i != length; ++i) {
                auto loc1 = resolve(instr, 1, i);
                resolve_set(instr, loc2.hex, 1);
                resolve_set(instr, loc1.hex, 2);
            }
    }
}

void mov(INSTRUCTION&instr, TYPE from = TYPE::INT) {
    // MOV <DESTINATION - EXPRESSION> <SOURCE - EXPRESSION> <LENGTH - EXPRESSION | OPTIONAL>
    if(instr.size() < 3)
        throw std::runtime_error("fewer argument(s)\n");
    
    auto loc3 = resolve(instr, 3);
    __ENTRY_DATA length = __GET_VALUE(loc3);
    if(length != 0) {
        for(LOCATION i = 0; i != length; ++i) {
            auto loc2 = resolve(instr, 2, i);
            resolve_set(instr, loc2.hex, 1, loc2.type, i);
        }
    } else {
        auto loc2 = resolve(instr, 2);
        __ENTRY_DATA value2 = __GET_VALUE(loc2);
        resolve_set(instr, loc2.hex, 1, loc2.type);
    }
}

void len(INSTRUCTION&instr) {

}

void strg(INSTRUCTION&instr) {
    // STRG <START - LOCATION> <VALUE-1> <VALUE-2> <VALUE-3> ... <VALUE-N>
    if(instr.size() < 3)
        __THROW_ERROR_CODE("fewer argument(s).");
    LOCATION len = instr.size() - 1;
    // std::cout<<"len:("<<len<<")\n";
    resolve_set(instr, number_to_hex<LOCATION>(len), 1);
    LOCATION index = 2;
    for(LOCATION i = 1; i < instr.size() && index < instr.size();++i) {
        // std::cout<<index<<":["<<instr[index]<<"]";
        if(!instr[index].starts_with("0x"))
            __THROW_ERROR_CODE("\"" + instr[index] + "\" is not an hexadecimal.");
        resolve_set(instr, instr[index], 1, Entry::DATA_TYPE::INT, i);
        // std::cout<<"-i:[" << i << "]\n";
        ++index;
    }
}

void push(INSTRUCTION&inst, TYPE to = TYPE::INT) {
    if (inst.size() == 3) {
        auto loc2 = resolve(inst, 2);
        __ENTRY_DATA value2 = __GET_VALUE(loc2);
        if(to == TYPE::INT) {
            resolve_set(inst, number_to_hex<LOCATION>(value2), 1, Entry::DATA_TYPE::INT);
        }
        if(to == TYPE::DOUBLE) {
            resolve_set(inst, number_to_hex<double>(value2), 1, Entry::DATA_TYPE::DOUBLE);
        }
        if(to == TYPE::FLOAT) {
            resolve_set(inst, number_to_hex<float>(value2), 1, Entry::DATA_TYPE::FLOAT);
        }
    }
}

void pop(INSTRUCTION&instrc, TYPE to = TYPE::INT) {
    if(instrc.size() < 2) 
        __THROW_ERROR_CODE("fewer arguments.");
    // POP <LOCATION> <LENGTH - OPTIONAL>

    auto loc2 = resolve(instrc, 2);
    __ENTRY_DATA length = __GET_VALUE(loc2);
    if(length != 0) {
        for(LOCATION i = 0; i != length; ++i) {
            resolve_n_remove(instrc, i);
        }
    }
}

void syscall(INSTRUCTION&instrc) {
    if (instrc.size() < 2) {
        std::cerr << "SYSCALL missing operand\n";
        return;
    }
    auto syscall = hex_to_number<LOCATION>(instrc[1]);
    switch (syscall) {
    case STDCOUT: { // syscall 0: in chuỗi từ địa chỉ
        if(instrc.size() < 3)
            break;
        // SYSCALL 0x0000000000000000 <LENGTH : EXPRESSION>
        Entry loc1 = resolve(instrc, 2);
        __ENTRY_DATA length = __GET_VALUE(loc1);

        std::string text;
        for(size_t i = 1; i != length; ++i) {
            if(vparam.contains(i)) {
                switch (vparam[i].type) {
                    case Entry::DATA_TYPE::INT: {
                        // std::cout<<"hello from int\n";
                        text += hex_to_number<LOCATION>(vparam[i].hex);
                        break;
                    }
                    case Entry::DATA_TYPE::DOUBLE:
                    case Entry::DATA_TYPE::FLOAT: {
                        // std::cout<<"hello from double/float\n";
                    }
                    default: {
                        __ENTRY_DATA val = __GET_VALUE(vparam[i]);
                        text += std::to_string(val);
                        break;
                    }
                }
            }
        }

        std::cout << text;
        
        break;
    }
    case STDCIN: {
        std::string text;
        std::getline(std::cin, text);
        vret[0] = {number_to_hex<LOCATION>(text.length()), Entry::DATA_TYPE::INT };
        LOCATION start = 1;
        for(size_t i = 0; i < text.length(); ++i)
            vret[start++] = { number_to_hex<uint64_t>(text[i]), Entry::DATA_TYPE::INT };
        break;
    }
    case ALLOC: {
        break;
    }
    default:
        std::cerr << "[SYSCALL] syscall code not supported: " << syscall << "\n";
        break;
    }
}
void cmp(INSTRUCTION& instr, TYPE type1 = TYPE::STACK, TYPE type2 = TYPE::VALUE) {
    if (instr.size() < 3) return;

    HEXADECIMAL v1, v2;

    if(type1 == TYPE::STACK) {
        LOCATION loc1 = hex_to_number<LOCATION>(instr[1]);
        LOCATION loc2 = hex_to_number<LOCATION>(instr[2]);
        if(type2 == TYPE::LOCATION) {
            if(!vStack.contains(loc1)) 
                return;
            v1 = vStack[loc1];
            if(!vStack.contains(loc2))
                return;
            v2 = vStack[loc2];
        } else if(type2 == TYPE::VALUE) {
            if(!vStack.contains(loc1))
                return;
            v1 = vStack[loc1];
            v2 = loc2;
        }

    } else if(type1 == TYPE::PARAMETER) {
        auto loc1 = hex_to_number<LOCATION>(instr[1]);
        auto loc2 = hex_to_number<LOCATION>(instr[2]);
        if(type2 == TYPE::LOCATION) {
            if(!vParam.contains(loc1))
                return;
            v1 = vParam[loc1];
            if(!vParam.contains(loc2)) 
                return;
            v2 = vParam[loc2];
        } else if(type2 == TYPE::VALUE) {
            if(!vParam.contains(loc1))
                return;
            v1 = vParam[loc1];
        }
    }

    // Thiết lập cmp_flag
    if (v1 == v2) cmp_flag = CMP_FLAG::EQ;
    else if (v1 < v2) cmp_flag = CMP_FLAG::LT;
    else if (v1 > v2) cmp_flag = CMP_FLAG::GT;

    else if (v1 == 0) cmp_flag = CMP_FLAG::Z;
    else if (v1 != 0) cmp_flag = CMP_FLAG::NZ;
    // std::cout << "v1:[" << v1 << "], v2:[" << v2 << "], cmp_flag:[" << static_cast<int>(cmp_flag) << "]\n";
}
void jmp(INSTRUCTION& instr, TYPE type1 = TYPE::STACK, TYPE type2 = TYPE::JMP) {
    if (instr.size() < 2 || type1 != TYPE::STACK) return;

    LOCATION target = hex_to_number<LOCATION>(instr[1]);

    switch (type2) {
        case TYPE::JMP:
            if (cmp_flag == CMP_FLAG::NONE)
                line = target - 1;
            break;
        case TYPE::JE:
            if (cmp_flag == CMP_FLAG::EQ)
                line = target - 1;
            break;
        case TYPE::JNE:
            if (cmp_flag == CMP_FLAG::NE)
                line = target - 1;
            break;
        case TYPE::JZ:
            if (cmp_flag == CMP_FLAG::Z)
                line = target - 1;
            break;
        case TYPE::JNZ:
            if (cmp_flag == CMP_FLAG::NZ)
                line = target - 1;
            break;
        case TYPE::JL:
            if (cmp_flag == CMP_FLAG::LT)
                line = target - 1;
            break;
        case TYPE::JG:
            if (cmp_flag == CMP_FLAG::GT)
                line = target - 1;
            break;
        case TYPE::JEL:
            if (cmp_flag == CMP_FLAG::EQ || cmp_flag == CMP_FLAG::LT)
                line = target - 1;
            break;
        case TYPE::JEG:
            if (cmp_flag == CMP_FLAG::EQ || cmp_flag == CMP_FLAG::GT)
                line = target - 1;
            break;
        default:
            break;
    }
}
template<typename V>
void operation(TYPE op, V& value1, V value2 = 0){
    switch(op) {
        case TYPE::ADD: {
            value1 += value2;
            break;
        }
        case TYPE::SUB: {
            value1 -= value2;
            break;
        }
        case TYPE::MUL: {
            value1 *= value2;
            break;
        }
        case TYPE::DIV: {
            value1 /= value2;
            break;
        }
        case TYPE::INC: {
            ++value1;
            break;
        }
        case TYPE::DEC: {
            --value1;
            break;
        }
        case TYPE::NEG: {
            -value1;
            break;
        }
    }
}

template<typename Map, typename T>
bool get_value(TYPE op, Map& map, T instrc) {
    if(instrc.size() < 2)
        return false;
    LOCATION loc1 = hex_to_number<LOCATION>(instrc[1]);
    if(!map.contains(loc1))
        return false;
        
    if(instrc.size() >= 3) {
        LOCATION loc2 = hex_to_number<LOCATION>(instrc[2]);
        auto value1 = map[loc1];
        auto value2 = map[loc2];
        operation(op, value1, value2);
        map[loc1] = value1;
    } else if(instrc.size() < 3) {
        auto value1 = map[loc1];
        operation(op, value1);
        map[loc1] = value1;
    }
    return true;
}

void op(INSTRUCTION&instrc, TYPE op = TYPE::ADD, TYPE from = TYPE::STACK, TYPE to = TYPE::INT) {

    if(from == TYPE::STACK) {
        if(to == TYPE::INT) {
            get_value(op, vStack, instrc);
        }
        if(to == TYPE::FLOAT) {
            get_value(op, vFstack, instrc);
        }
        if(to == TYPE::DOUBLE) {
            get_value(op, vDstack, instrc);
        }
    } else if(from == TYPE::PARAMETER) {
        if(to == TYPE::INT) {
            get_value(op, vParam, instrc);
        }
        if(to == TYPE::FLOAT) {
            get_value(op, vFparam, instrc);
        }
        if(to == TYPE::DOUBLE) {
            get_value(op, vDparam, instrc);
        }
    }
}
void parse_instruction(INSTRUCTION& instrc) {
    if(opcode.contains(instrc[0])) {
        switch (opcode[instrc[0]]) {
            case OPCODE::START: {
                start(instrc);
                break;
            }
            case OPCODE::CALL: {
                call_func(instrc);
                break;
            }
            case OPCODE::RET: {
                ret(instrc);
                break;
            }
            case OPCODE::SWP: {
                swp(instrc);
                break;
            }
            case OPCODE::FSWP: {
                swp(instrc, TYPE::FLOAT);
                break;
            }
            case OPCODE::DSWP: {
                swp(instrc, TYPE::DOUBLE);
                break;
            }

            case OPCODE::MOV: {
                mov(instrc);
                break;
            }

            case OPCODE::STRG: {
                strg(instrc);
            }

            case OPCODE::PUSH: {
                push(instrc);
                break;
            }
            case OPCODE::FPUSH: {
                push(instrc, TYPE::FLOAT);
                break;
            }
            case OPCODE::DPUSH: {
                push(instrc, TYPE::DOUBLE);
                break;
            }

            case OPCODE::POP: {
                pop(instrc);
            break;
            }

            case OPCODE::FPOP: {
                pop(instrc, TYPE::FLOAT);
            break;
            }
            
            case OPCODE::DPOP: {
                pop(instrc, TYPE::DOUBLE);
            break;
            }

            case OPCODE::SYSCALL: {
                syscall(instrc);
                break;
            }

            case OPCODE::CMP: {
                cmp(instrc);
                break;
            }

            case OPCODE::JMP: {
                jmp(instrc);
                break;
            }
            case OPCODE::JE: {
                jmp(instrc, TYPE::STACK, TYPE::JE);
                break;
            }
            case OPCODE::JNE: {
                jmp(instrc, TYPE::STACK, TYPE::JNE);
                break;
            }
            case OPCODE::JZ: {
                jmp(instrc, TYPE::STACK, TYPE::JZ);
                break;
            }
            case OPCODE::JNZ: {
                jmp(instrc, TYPE::STACK, TYPE::JNZ);
                break;
            }
            case OPCODE::JL: {
                jmp(instrc, TYPE::STACK, TYPE::JL);
                break;
            }
            case OPCODE::JG: {
                jmp(instrc, TYPE::STACK, TYPE::JG);
                break;
            }
            case OPCODE::JEL: {
                jmp(instrc, TYPE::STACK, TYPE::JEL);
                break;
            }
            case OPCODE::JEG: {
                jmp(instrc, TYPE::STACK, TYPE::JEG);
                break;
            }

            case OPCODE::ADD: {
                op(instrc, TYPE::ADD);
                break;
            }
            case OPCODE::SUB: {
                op(instrc, TYPE::SUB);
                break;
            }
            case OPCODE::DIV: {
                op(instrc, TYPE::DIV);
                break;
            }
            case OPCODE::MUL: {
                op(instrc, TYPE::MUL);
                break;
            }
            case OPCODE::INC: {
                op(instrc, TYPE::INC);
                break;
            }
            case OPCODE::DEC: {
                op(instrc, TYPE::DEC);
                break;
            }
            case OPCODE::NEG: {
                op(instrc, TYPE::NEG);
                break;
            }

            case OPCODE::FADD: {
                op(instrc, TYPE::ADD, TYPE::STACK, TYPE::FLOAT);
                break;
            }
            case OPCODE::FSUB: {
                op(instrc, TYPE::SUB, TYPE::STACK, TYPE::FLOAT);
                break;
            }
            case OPCODE::FDIV: {
                op(instrc, TYPE::DIV, TYPE::STACK, TYPE::FLOAT);
                break;
            }
            case OPCODE::FMUL: {
                op(instrc, TYPE::MUL, TYPE::STACK, TYPE::FLOAT);
                break;
            }
            case OPCODE::FINC: {
                op(instrc, TYPE::INC, TYPE::STACK, TYPE::FLOAT);
                break;
            }
            case OPCODE::FDEC: {
                op(instrc, TYPE::DEC, TYPE::STACK, TYPE::FLOAT);
                break;
            }
            case OPCODE::FNEG: {
                op(instrc, TYPE::NEG, TYPE::STACK, TYPE::FLOAT);
                break;
            }

            case OPCODE::DADD: {
                op(instrc, TYPE::ADD, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
            case OPCODE::DSUB: {
                op(instrc, TYPE::SUB, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
            case OPCODE::DDIV: {
                op(instrc, TYPE::DIV, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
            case OPCODE::DMUL: {
                op(instrc, TYPE::MUL, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
            case OPCODE::DINC: {
                op(instrc, TYPE::INC, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
            case OPCODE::DDEC: {
                op(instrc, TYPE::DEC, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
            case OPCODE::DNEG: {
                op(instrc, TYPE::NEG, TYPE::STACK, TYPE::DOUBLE);
                break;
            }
        }
    } else 
        __THROW_ERROR_CODE("opcode unknown: \"" + instrc[0] + "\"\n");
}
std::unordered_map<LOCATION, std::streampos> index_line_offsets_by_length(std::ifstream& file) {
    std::unordered_map<LOCATION, std::streampos> lineOffsets;
    LOCATION line = 1;
    std::streampos offset = 0;
    std::string text;

    while (std::getline(file, text)) {
        lineOffsets[line++] = offset;
        offset += static_cast<std::streampos>(text.size() + 1); // +1 cho '\n'
    }

    return lineOffsets;
}
std::string clean_token(const std::string& s) {
    size_t start = s.find_first_not_of(" \r\n\t");
    size_t end = s.find_last_not_of(" \r\n\t");
    return (start == std::string::npos) ? "" : s.substr(start, end - start + 1);
}
int main(int argc, char** argv) {
#ifndef FILE
    --line;
    for (; line < SOURCES.size(); ++line) {
        std::cout << line + 1 << ":";
        for (const auto& a : SOURCES[line])
            std::cout << " " << a;
        std::cout << "\n";
        parse_instruction(SOURCES[line]);
    }
#else
    std::ifstream file(argv[1], std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "[main] Không mở được file\n";
        return 1;
    }

    lineOffsets = index_line_offsets_by_length(file);
    file.clear();
    std::string text;

    while (lineOffsets.contains(line) && line > 0) {
        file.clear();
        file.seekg(lineOffsets[line]);
        
        if (!std::getline(file, text)) break;
        
        INSTRUCTION instr;
        auto it = text.find(';');
        if( it != std::string::npos) {
            text = text.substr(0, it);
        }
        
        std::istringstream iss{text};
        std::string token;

        while (std::getline(iss, token, '-')) {
            std::string cleaned = clean_token(token);
            instr.push_back(std::move(cleaned));
        }
        // std::this_thread::sleep_for(std::chrono::milliseconds(500));
        // std::cout << line << ":";
        // for (const auto& a : instr)
        //     std::cout << " " << a;
        // std::cout << "\n";
        parse_instruction(instr);
        ++line;
    }

    file.close();
#endif
    return 0;
}