#include "executor/Executor.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include "executor/Operands.h"
#include "executor/Flags.h"
#include "parser/Tokens.h"

namespace
{
    void raiseRuntimeError(MachineState &state, const std::string &message)
    {
        if (state.outputBuffer.empty() == false)
        {
            state.outputBuffer += "\n";
        }
        state.outputBuffer += "Errore di esecuzione: ";
        state.outputBuffer += message;
        state.halted = true;
    }

    void reportOverflow(MachineState &state)
    {
        if (state.overflowFlag == false)
        {
            return;
        }
        if (state.outputBuffer.empty() == false)
        {
            state.outputBuffer += "\n";
        }
        state.outputBuffer += "Avviso: overflow aritmetico";
    }

    int firstExecutable(const std::vector<CodeSegment> &code, int from)
    {
        int index = from;
        while (index < (int)code.size())
        {
            if (code[index].isComment == false && code[index].opcode != OP_NONE)
            {
                return index;
            }
            index = index + 1;
        }
        return (int)code.size();
    }

    void appendValueBytes(std::vector<uint8_t> &bytes, const std::string &value, DataType type)
    {
        std::string trimmed = Tokens::trim(value);
        if (trimmed.size() >= 2 && (trimmed[0] == '"' || trimmed[0] == '\''))
        {
            char quote = trimmed[0];
            for (size_t index = 1; index < trimmed.size(); index = index + 1)
            {
                if (trimmed[index] == quote)
                {
                    break;
                }
                bytes.push_back((uint8_t)trimmed[index]);
            }
            return;
        }
        if (trimmed == "?")
        {
            int count = 1;
            if (type == TYPE_DW)
            {
                count = 2;
            }
            if (type == TYPE_DD)
            {
                count = 4;
            }
            for (int index = 0; index < count; index = index + 1)
            {
                bytes.push_back(0);
            }
            return;
        }
        int numberValue = 0;
        Operands::parseNumber(trimmed, numberValue);
        bytes.push_back((uint8_t)(numberValue & 0xFF));
        if (type == TYPE_DW || type == TYPE_DD)
        {
            bytes.push_back((uint8_t)((numberValue >> 8) & 0xFF));
        }
        if (type == TYPE_DD)
        {
            bytes.push_back((uint8_t)((numberValue >> 16) & 0xFF));
            bytes.push_back((uint8_t)((numberValue >> 24) & 0xFF));
        }
    }

    Variable buildVariable(const DataSegment &data, int offset)
    {
        Variable var;
        var.name = data.name;
        var.offset = offset;
        var.type = data.type;
        if (data.isDup)
        {
            for (int index = 0; index < data.dupCount; index = index + 1)
            {
                appendValueBytes(var.bytes, data.dupValue, data.type);
            }
        }
        else if (data.isArray)
        {
            for (size_t index = 0; index < data.elements.size(); index = index + 1)
            {
                appendValueBytes(var.bytes, data.elements[index], data.type);
            }
        }
        else
        {
            appendValueBytes(var.bytes, data.initValue, data.type);
        }
        return var;
    }

    void initMachineState(MachineState &state, const ParseResult &parseResult)
    {
        state.ax = 0;
        state.bx = 0;
        state.cx = 0;
        state.dx = 0;
        state.si = 0;
        state.di = 0;
        state.bp = 0;
        state.ip = 0;
        state.cs = 0x1000;
        state.ds = 0x2000;
        state.es = 0x2000;
        state.ss = 0x3000;
        state.carryFlag = false;
        state.zeroFlag = false;
        state.signFlag = false;
        state.overflowFlag = false;
        state.parityFlag = false;
        state.auxiliaryFlag = false;
        state.trapFlag = false;
        state.interruptFlag = false;
        state.directionFlag = false;
        state.variables.clear();
        int offset = 0;
        for (size_t index = 0; index < parseResult.dataLines.size(); index = index + 1)
        {
            Variable var = buildVariable(parseResult.dataLines[index], offset);
            offset = offset + (int)var.bytes.size();
            state.variables.push_back(var);
        }
        int stackSize = 256;
        if (parseResult.stackLines.empty() == false)
        {
            if (parseResult.stackLines[0].size > 0)
            {
                stackSize = parseResult.stackLines[0].size;
            }
        }
        state.stack.assign(stackSize, 0);
        state.sp = (uint16_t)stackSize;
        state.outputBuffer = "";
        state.inputBuffer = "";
        state.inputPosition = 0;
        state.waitingForInput = false;
        state.halted = false;
        state.currentInstruction = firstExecutable(parseResult.codeLines, 0);
        state.ip = (uint16_t)state.currentInstruction;
    }

    bool operandIsByte(const MachineState &state, const std::string &operand, OperandType type)
    {
        if (type == OPERAND_REGISTER)
        {
            return Registers::is8BitRegister(operand);
        }
        if (type == OPERAND_MEMORY || type == OPERAND_INDEXED)
        {
            return Operands::memoryOperandIsByte(state, operand);
        }
        return false;
    }

    int variableOffset(const MachineState &state, const std::string &name)
    {
        int index = 0;
        if (Memory::findVariable(state, name, index))
        {
            return state.variables[index].offset;
        }
        return 0;
    }

    bool executeDataMove(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode == OP_MOV)
        {
            int value = Operands::readOperand(state, line.operand2, line.op2Type);
            Operands::writeOperand(state, line.operand1, line.op1Type, value);
            return true;
        }
        if (line.opcode == OP_XCHG)
        {
            int first = Operands::readOperand(state, line.operand1, line.op1Type);
            int second = Operands::readOperand(state, line.operand2, line.op2Type);
            Operands::writeOperand(state, line.operand1, line.op1Type, second);
            Operands::writeOperand(state, line.operand2, line.op2Type, first);
            return true;
        }
        if (line.opcode == OP_PUSH)
        {
            if ((int)state.sp < 2)
            {
                raiseRuntimeError(state, "stack pieno, PUSH non eseguibile");
                return true;
            }
            int value = Operands::readOperand(state, line.operand1, line.op1Type);
            Memory::pushWord(state, (uint16_t)(value & 0xFFFF));
            return true;
        }
        if (line.opcode == OP_POP)
        {
            if ((int)state.sp + 2 > (int)state.stack.size())
            {
                raiseRuntimeError(state, "stack vuoto, POP non eseguibile");
                return true;
            }
            uint16_t value = Memory::popWord(state);
            Operands::writeOperand(state, line.operand1, line.op1Type, (int)value);
            return true;
        }
        if (line.opcode == OP_LEA)
        {
            int offset = variableOffset(state, line.operand2);
            Operands::writeOperand(state, line.operand1, line.op1Type, offset);
            return true;
        }
        return false;
    }

    bool executeArithmetic(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode == OP_ADD || line.opcode == OP_ADC)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int carryIn = 0;
            if (line.opcode == OP_ADC && state.carryFlag)
            {
                carryIn = 1;
            }
            int result = a + b + carryIn;
            Flags::updateAddFlags(state, a, b + carryIn, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            reportOverflow(state);
            return true;
        }
        if (line.opcode == OP_SUB || line.opcode == OP_SBB)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int borrow = 0;
            if (line.opcode == OP_SBB && state.carryFlag)
            {
                borrow = 1;
            }
            int result = a - b - borrow;
            Flags::updateSubFlags(state, a, b + borrow, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            reportOverflow(state);
            return true;
        }
        if (line.opcode == OP_CMP)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int result = a - b;
            Flags::updateSubFlags(state, a, b, result, isByte);
            return true;
        }
        if (line.opcode == OP_INC)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = a + 1;
            bool savedCarry = state.carryFlag;
            Flags::updateAddFlags(state, a, 1, result, isByte);
            state.carryFlag = savedCarry;
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            reportOverflow(state);
            return true;
        }
        if (line.opcode == OP_DEC)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = a - 1;
            bool savedCarry = state.carryFlag;
            Flags::updateSubFlags(state, a, 1, result, isByte);
            state.carryFlag = savedCarry;
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            reportOverflow(state);
            return true;
        }
        if (line.opcode == OP_NEG)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = 0 - a;
            Flags::updateSubFlags(state, 0, a, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            reportOverflow(state);
            return true;
        }
        if (line.opcode == OP_MUL)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int source = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte)
            {
                int product = (int)Registers::read8(state, "AL") * (source & 0xFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
                if ((product & 0xFF00) != 0)
                {
                    state.carryFlag = true;
                    state.overflowFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                    state.overflowFlag = false;
                }
            }
            else
            {
                unsigned int product = (unsigned int)Registers::read16(state, "AX") * (unsigned int)(source & 0xFFFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
                Registers::write16(state, "DX", (uint16_t)((product >> 16) & 0xFFFF));
                if (((product >> 16) & 0xFFFF) != 0)
                {
                    state.carryFlag = true;
                    state.overflowFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                    state.overflowFlag = false;
                }
            }
            reportOverflow(state);
            return true;
        }
        if (line.opcode == OP_IMUL)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int source = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte)
            {
                int product = (int)(int8_t)Registers::read8(state, "AL") * (int)(int8_t)(source & 0xFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
            }
            else
            {
                int product = (int)(int16_t)Registers::read16(state, "AX") * (int)(int16_t)(source & 0xFFFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
                Registers::write16(state, "DX", (uint16_t)((product >> 16) & 0xFFFF));
            }
            return true;
        }
        if (line.opcode == OP_DIV)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int divisor = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte)
            {
                int d = divisor & 0xFF;
                if (d == 0)
                {
                    raiseRuntimeError(state, "divisione per zero");
                    return true;
                }
                int dividend = (int)Registers::read16(state, "AX");
                int quotient = dividend / d;
                if (quotient > 0xFF)
                {
                    raiseRuntimeError(state, "overflow nella divisione (quoziente troppo grande)");
                    return true;
                }
                Registers::write8(state, "AL", (uint8_t)quotient);
                Registers::write8(state, "AH", (uint8_t)(dividend % d));
            }
            else
            {
                unsigned int d = (unsigned int)(divisor & 0xFFFF);
                if (d == 0)
                {
                    raiseRuntimeError(state, "divisione per zero");
                    return true;
                }
                unsigned int dividend = ((unsigned int)Registers::read16(state, "DX") << 16) | (unsigned int)Registers::read16(state, "AX");
                unsigned int quotient = dividend / d;
                if (quotient > 0xFFFF)
                {
                    raiseRuntimeError(state, "overflow nella divisione (quoziente troppo grande)");
                    return true;
                }
                Registers::write16(state, "AX", (uint16_t)quotient);
                Registers::write16(state, "DX", (uint16_t)(dividend % d));
            }
            return true;
        }
        if (line.opcode == OP_IDIV)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int divisor = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte)
            {
                int d = (int)(int8_t)(divisor & 0xFF);
                if (d == 0)
                {
                    raiseRuntimeError(state, "divisione per zero");
                    return true;
                }
                int dividend = (int)(int16_t)Registers::read16(state, "AX");
                int quotient = dividend / d;
                if (quotient < -128 || quotient > 127)
                {
                    raiseRuntimeError(state, "overflow nella divisione (quoziente fuori range)");
                    return true;
                }
                Registers::write8(state, "AL", (uint8_t)quotient);
                Registers::write8(state, "AH", (uint8_t)(dividend % d));
            }
            else
            {
                int d = (int)(int16_t)(divisor & 0xFFFF);
                if (d == 0)
                {
                    raiseRuntimeError(state, "divisione per zero");
                    return true;
                }
                int dividend = (int)((((unsigned int)Registers::read16(state, "DX")) << 16) | (unsigned int)Registers::read16(state, "AX"));
                int quotient = dividend / d;
                if (quotient < -32768 || quotient > 32767)
                {
                    raiseRuntimeError(state, "overflow nella divisione (quoziente fuori range)");
                    return true;
                }
                Registers::write16(state, "AX", (uint16_t)quotient);
                Registers::write16(state, "DX", (uint16_t)(dividend % d));
            }
            return true;
        }
        return false;
    }

    bool executeLogic(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode == OP_AND || line.opcode == OP_OR || line.opcode == OP_XOR)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int result = 0;
            if (line.opcode == OP_AND)
            {
                result = a & b;
            }
            else if (line.opcode == OP_OR)
            {
                result = a | b;
            }
            else
            {
                result = a ^ b;
            }
            Flags::clearCarryOverflow(state);
            Flags::updateZeroSignParity(state, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_NOT)
        {
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = ~a;
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_TEST)
        {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int result = a & b;
            Flags::clearCarryOverflow(state);
            Flags::updateZeroSignParity(state, result, isByte);
            return true;
        }
        return false;
    }

    int shiftCount(const MachineState &state, const CodeSegment &line)
    {
        if (line.op2Type == OPERAND_NONE)
        {
            return 1;
        }
        return Operands::readOperand(state, line.operand2, line.op2Type);
    }

    bool executeShift(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode != OP_SHL && line.opcode != OP_SHR && line.opcode != OP_SAR &&
            line.opcode != OP_ROL && line.opcode != OP_ROR && line.opcode != OP_RCL &&
            line.opcode != OP_RCR)
        {
            return false;
        }
        bool isByte = operandIsByte(state, line.operand1, line.op1Type);
        int width = 16;
        int mask = 0xFFFF;
        int topMask = 0x8000;
        if (isByte)
        {
            width = 8;
            mask = 0xFF;
            topMask = 0x80;
        }
        int value = Operands::readOperand(state, line.operand1, line.op1Type) & mask;
        int count = shiftCount(state, line);
        for (int iteration = 0; iteration < count; iteration = iteration + 1)
        {
            if (line.opcode == OP_SHL)
            {
                if ((value & topMask) != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
                value = (value << 1) & mask;
            }
            else if (line.opcode == OP_SHR)
            {
                if ((value & 1) != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
                value = (value & mask) >> 1;
            }
            else if (line.opcode == OP_SAR)
            {
                if ((value & 1) != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
                bool negative = (value & topMask) != 0;
                value = (value & mask) >> 1;
                if (negative)
                {
                    value = value | topMask;
                }
            }
            else if (line.opcode == OP_ROL)
            {
                int top = 0;
                if ((value & topMask) != 0)
                {
                    top = 1;
                }
                value = ((value << 1) | top) & mask;
                if (top != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
            }
            else if (line.opcode == OP_ROR)
            {
                int bottom = value & 1;
                value = ((value >> 1) | (bottom << (width - 1))) & mask;
                if (bottom != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
            }
            else if (line.opcode == OP_RCL)
            {
                int oldCarry = 0;
                if (state.carryFlag)
                {
                    oldCarry = 1;
                }
                int top = 0;
                if ((value & topMask) != 0)
                {
                    top = 1;
                }
                value = ((value << 1) | oldCarry) & mask;
                if (top != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
            }
            else if (line.opcode == OP_RCR)
            {
                int oldCarry = 0;
                if (state.carryFlag)
                {
                    oldCarry = 1;
                }
                int bottom = value & 1;
                value = ((value >> 1) | (oldCarry << (width - 1))) & mask;
                if (bottom != 0)
                {
                    state.carryFlag = true;
                }
                else
                {
                    state.carryFlag = false;
                }
            }
        }
        Flags::updateZeroSignParity(state, value, isByte);
        Operands::writeOperand(state, line.operand1, line.op1Type, value);
        return true;
    }

    void jumpTo(ExecutionContext &ctx, MachineState &state, const std::string &label)
    {
        std::string upper = Tokens::toUpper(label);
        std::map<std::string, int>::const_iterator found = ctx.labels.find(upper);
        if (found != ctx.labels.end())
        {
            state.currentInstruction = firstExecutable(ctx.code, found->second);
        }
    }

    bool isConditionalJump(OpCode opcode)
    {
        if (opcode == OP_JE || opcode == OP_JNE || opcode == OP_JZ || opcode == OP_JNZ ||
            opcode == OP_JG || opcode == OP_JGE || opcode == OP_JL || opcode == OP_JLE ||
            opcode == OP_JA || opcode == OP_JAE || opcode == OP_JB || opcode == OP_JBE ||
            opcode == OP_JC || opcode == OP_JNC || opcode == OP_JO || opcode == OP_JNO ||
            opcode == OP_JS || opcode == OP_JNS)
        {
            return true;
        }
        return false;
    }

    bool conditionMet(const MachineState &state, OpCode opcode)
    {
        if (opcode == OP_JE || opcode == OP_JZ)
        {
            return state.zeroFlag;
        }
        if (opcode == OP_JNE || opcode == OP_JNZ)
        {
            return state.zeroFlag == false;
        }
        if (opcode == OP_JS)
        {
            return state.signFlag;
        }
        if (opcode == OP_JNS)
        {
            return state.signFlag == false;
        }
        if (opcode == OP_JC || opcode == OP_JB)
        {
            return state.carryFlag;
        }
        if (opcode == OP_JNC || opcode == OP_JAE)
        {
            return state.carryFlag == false;
        }
        if (opcode == OP_JO)
        {
            return state.overflowFlag;
        }
        if (opcode == OP_JNO)
        {
            return state.overflowFlag == false;
        }
        if (opcode == OP_JG)
        {
            return state.zeroFlag == false && state.signFlag == state.overflowFlag;
        }
        if (opcode == OP_JGE)
        {
            return state.signFlag == state.overflowFlag;
        }
        if (opcode == OP_JL)
        {
            return state.signFlag != state.overflowFlag;
        }
        if (opcode == OP_JLE)
        {
            return state.zeroFlag || state.signFlag != state.overflowFlag;
        }
        if (opcode == OP_JA)
        {
            return state.carryFlag == false && state.zeroFlag == false;
        }
        if (opcode == OP_JBE)
        {
            return state.carryFlag || state.zeroFlag;
        }
        return false;
    }

    bool executeControlFlow(ExecutionContext &ctx, MachineState &state, const CodeSegment &line, int fallthrough)
    {
        if (line.opcode == OP_NOP)
        {
            return true;
        }
        if (line.opcode == OP_HLT)
        {
            state.halted = true;
            return true;
        }
        if (line.opcode == OP_JMP)
        {
            jumpTo(ctx, state, line.operand1);
            return true;
        }
        if (isConditionalJump(line.opcode))
        {
            if (conditionMet(state, line.opcode))
            {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_LOOP)
        {
            uint16_t counter = Registers::read16(state, "CX");
            counter = (uint16_t)(counter - 1);
            Registers::write16(state, "CX", counter);
            if (counter != 0)
            {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_CALL)
        {
            if ((int)state.sp < 2)
            {
                raiseRuntimeError(state, "stack pieno, CALL non eseguibile");
                return true;
            }
            Memory::pushWord(state, (uint16_t)fallthrough);
            jumpTo(ctx, state, line.operand1);
            return true;
        }
        if (line.opcode == OP_RET)
        {
            if ((int)state.sp + 2 > (int)state.stack.size())
            {
                raiseRuntimeError(state, "stack vuoto, RET senza CALL");
                return true;
            }
            int target = (int)Memory::popWord(state);
            state.currentInstruction = target;
            return true;
        }
        return false;
    }

    bool executeInterrupt(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode != OP_INT)
        {
            return false;
        }
        int number = Operands::readOperand(state, line.operand1, line.op1Type);
        if (number == 0x20)
        {
            state.halted = true;
            return true;
        }
        if (number != 0x21)
        {
            return true;
        }
        int service = Registers::read8(state, "AH");
        if (service == 0x4C)
        {
            state.halted = true;
            return true;
        }
        if (service == 0x02)
        {
            char character = (char)Registers::read8(state, "DL");
            state.outputBuffer.push_back(character);
            return true;
        }
        if (service == 0x09)
        {
            int offset = (int)Registers::read16(state, "DX");
            int varIndex = 0;
            if (Memory::findVariableByOffset(state, offset, varIndex))
            {
                const Variable &var = state.variables[varIndex];
                int start = offset - var.offset;
                for (int index = start; index < (int)var.bytes.size(); index = index + 1)
                {
                    char character = (char)var.bytes[index];
                    if (character == '$')
                    {
                        break;
                    }
                    state.outputBuffer.push_back(character);
                }
            }
            return true;
        }
        if (service == 0x01)
        {
            if (state.inputPosition < (int)state.inputBuffer.size())
            {
                char character = state.inputBuffer[state.inputPosition];
                state.inputPosition = state.inputPosition + 1;
                Registers::write8(state, "AL", (uint8_t)character);
                state.outputBuffer.push_back(character);
            }
            else
            {
                state.waitingForInput = true;
            }
            return true;
        }
        if (service == 0x08 || service == 0x07)
        {
            if (state.inputPosition < (int)state.inputBuffer.size())
            {
                char character = state.inputBuffer[state.inputPosition];
                state.inputPosition = state.inputPosition + 1;
                Registers::write8(state, "AL", (uint8_t)character);
            }
            else
            {
                state.waitingForInput = true;
            }
            return true;
        }
        if (service == 0x0A)
        {
            int offset = (int)Registers::read16(state, "DX");
            int varIndex = 0;
            if (Memory::findVariableByOffset(state, offset, varIndex) == false)
            {
                return true;
            }
            Variable &var = state.variables[varIndex];
            int base = offset - var.offset;
            if (base + 1 >= (int)var.bytes.size())
            {
                return true;
            }
            int maxLength = var.bytes[base];
            std::string lineRead;
            while (state.inputPosition < (int)state.inputBuffer.size())
            {
                char character = state.inputBuffer[state.inputPosition];
                state.inputPosition = state.inputPosition + 1;
                if (character == '\n')
                {
                    break;
                }
                lineRead.push_back(character);
            }
            if ((int)lineRead.size() > maxLength)
            {
                lineRead = lineRead.substr(0, maxLength);
            }
            var.bytes[base + 1] = (uint8_t)lineRead.size();
            for (int index = 0; index < (int)lineRead.size(); index = index + 1)
            {
                int position = base + 2 + index;
                if (position < (int)var.bytes.size())
                {
                    var.bytes[position] = (uint8_t)lineRead[index];
                }
            }
            state.outputBuffer += lineRead;
            return true;
        }
        return true;
    }

    void executeInstruction(ExecutionContext &ctx, MachineState &state, const CodeSegment &line, int fallthrough)
    {
        state.currentInstruction = fallthrough;
        if (executeDataMove(state, line))
        {
            return;
        }
        if (executeArithmetic(state, line))
        {
            return;
        }
        if (executeLogic(state, line))
        {
            return;
        }
        if (executeShift(state, line))
        {
            return;
        }
        if (executeControlFlow(ctx, state, line, fallthrough))
        {
            return;
        }
        if (executeInterrupt(state, line))
        {
            return;
        }
    }
}

void Executor::init(ExecutionContext &ctx, const ParseResult &parseResult)
{
    ctx.code = parseResult.codeLines;
    ctx.labels.clear();
    for (size_t index = 0; index < ctx.code.size(); index = index + 1)
    {
        if (ctx.code[index].isLabel)
        {
            ctx.labels[Tokens::toUpper(ctx.code[index].labelName)] = (int)index;
        }
    }
    MachineState state;
    initMachineState(state, parseResult);
    ctx.history.clear();
    ctx.history.push_back(state);
}

bool Executor::step(ExecutionContext &ctx)
{
    if (ctx.history.back().halted)
    {
        return false;
    }
    MachineState state = ctx.history.back();
    state.waitingForInput = false;
    if (state.currentInstruction >= (int)ctx.code.size())
    {
        state.halted = true;
        ctx.history.push_back(state);
        return false;
    }
    CodeSegment line = ctx.code[state.currentInstruction];
    int fallthrough = firstExecutable(ctx.code, state.currentInstruction + 1);
    executeInstruction(ctx, state, line, fallthrough);
    if (state.waitingForInput)
    {
        ctx.history.back().waitingForInput = true;
        return false;
    }
    state.ip = (uint16_t)state.currentInstruction;
    ctx.history.push_back(state);
    if (state.halted)
    {
        return false;
    }
    return true;
}

bool Executor::stepBack(ExecutionContext &ctx)
{
    if (ctx.history.size() <= 1)
    {
        return false;
    }
    ctx.history.pop_back();
    return true;
}

void Executor::reset(ExecutionContext &ctx)
{
    if (ctx.history.empty())
    {
        return;
    }
    MachineState first = ctx.history[0];
    ctx.history.clear();
    ctx.history.push_back(first);
}

const MachineState &Executor::current(const ExecutionContext &ctx)
{
    return ctx.history.back();
}
