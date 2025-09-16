#pragma once
enum class CMP_FLAG {
    NONE,   // Không điều kiện (JMP)
    EQ,     // Equal (JE)
    NE,     // Not Equal (JNE)
    Z,      // Zero (JZ)
    NZ,     // Not Zero (JNZ)
    LT,     // Less Than (JL)
    GT,     // Greater Than (JG)
    LE,     // Less or Equal (JEL)
    GE      // Greater or Equal (JEG)
};