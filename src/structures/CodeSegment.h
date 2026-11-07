#ifndef CODE_SEGMENT_H
#define CODE_SEGMENT_H

#include <string>

enum OperandType
{
    OPERAND_NONE,
    OPERAND_MEMORY,
    OPERAND_REGISTER,
    OPERAND_IMMEDIATE,
    OPERAND_INDEXED
};

enum OpCode
{
    OP_MOV,
    OP_XCHG,
    OP_PUSH,
    OP_POP,
    OP_LEA,
    OP_ADD,
    OP_ADC,
    OP_SUB,
    OP_SBB,
    OP_INC,
    OP_DEC,
    OP_MUL,
    OP_IMUL,
    OP_DIV,
    OP_IDIV,
    OP_NEG,
    OP_CMP,
    OP_AND,
    OP_OR,
    OP_XOR,
    OP_NOT,
    OP_TEST,
    OP_SHL,
    OP_SHR,
    OP_SAR,
    OP_ROL,
    OP_ROR,
    OP_RCL,
    OP_RCR,
    OP_JMP,
    OP_JE,
    OP_JNE,
    OP_JZ,
    OP_JNZ,
    OP_JG,
    OP_JGE,
    OP_JL,
    OP_JLE,
    OP_JA,
    OP_JAE,
    OP_JB,
    OP_JBE,
    OP_JC,
    OP_JNC,
    OP_JO,
    OP_JNO,
    OP_JS,
    OP_JNS,
    OP_LOOP,
    OP_CALL,
    OP_RET,
    OP_INT,
    OP_NOP,
    OP_HLT,
    OP_CLC,
    OP_STC,
    OP_CMC,
    OP_CLD,
    OP_STD,
    OP_CLI,
    OP_STI,
    OP_PUSHF,
    OP_POPF,
    OP_LAHF,
    OP_SAHF,
    OP_CBW,
    OP_CWD,
    OP_JCXZ,
    OP_LOOPE,
    OP_LOOPNE,
    OP_JP,
    OP_JNP,
    OP_MOVSB,
    OP_MOVSW,
    OP_LODSB,
    OP_LODSW,
    OP_STOSB,
    OP_STOSW,
    OP_CMPSB,
    OP_CMPSW,
    OP_SCASB,
    OP_SCASW,
    OP_AAA,
    OP_AAS,
    OP_AAM,
    OP_AAD,
    OP_DAA,
    OP_DAS,
    OP_XLAT,
    OP_NONE
};

struct CodeSegment
{
    OpCode opcode;
    std::string operand1;
    std::string operand2;
    OperandType op1Type;
    OperandType op2Type;
    bool isLabel;
    std::string labelName;
    bool isComment;
    std::string commentText;
    int lineNumber;
    std::string sourceText;
    std::string prefix;
};

#endif
