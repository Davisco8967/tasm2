#include "executor/Executor.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include "executor/Operands.h"
#include "executor/Flags.h"
#include "parser/Tokens.h"
#include <cstdio>
#include <map>
#include <utility>

namespace
{
    void appendMessage(MachineState &state, const std::string &message)
    {
        if (state.outputBuffer.empty() == false && state.outputBuffer[state.outputBuffer.size() - 1] != '\n')
        {
            state.outputBuffer += "\n";
        }
        state.outputBuffer += message;
    }

    void raiseRuntimeError(MachineState &state, const std::string &message)
    {
        appendMessage(state, "Errore di esecuzione: " + message);
        state.halted = true;
    }

    void noteOverflow(MachineState &state, int size)
    {
        if (state.overflowFlag)
        {
            state.notice = std::string("Overflow (OF = 1): il risultato, letto come numero con segno, non sta in ") +
                           (size == 1 ? "8" : "16") + " bit.";
        }
    }

    std::string hexText(int value, int digits)
    {
        char buffer[16];
        if (digits == 2)
        {
            std::snprintf(buffer, sizeof(buffer), "%02Xh", value & 0xFF);
        }
        else
        {
            std::snprintf(buffer, sizeof(buffer), "%04Xh", value & 0xFFFF);
        }
        return buffer;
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

    void appendValueBytes(std::vector<uint8_t> &bytes, const std::string &value, DataType type,
                          const std::map<std::string, int> &offsets)
    {
        std::string trimmed = Tokens::trim(value);
        int width = 1;
        if (type == TYPE_DW)
        {
            width = 2;
        }
        if (type == TYPE_DD)
        {
            width = 4;
        }
        bool quoted = trimmed.size() >= 2 && (trimmed[0] == '"' || trimmed[0] == '\'') && trimmed[trimmed.size() - 1] == trimmed[0];
        if (quoted && width > 1 && (int)trimmed.size() - 2 <= width)
        {
            // DW 'AB' is the word 4142h, as in TASM.
            uint32_t word = 0;
            for (size_t index = 1; index + 1 < trimmed.size(); index = index + 1)
            {
                word = (word << 8) | (uint8_t)trimmed[index];
            }
            for (int index = 0; index < width; index = index + 1)
            {
                bytes.push_back((uint8_t)((word >> (8 * index)) & 0xFF));
            }
            return;
        }
        if (quoted)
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
            for (int index = 0; index < width; index = index + 1)
            {
                bytes.push_back(0);
            }
            return;
        }
        int numberValue = 0;
        if (Operands::parseNumber(trimmed, numberValue) == false)
        {
            // DW msg or DW OFFSET msg: the offset of the variable.
            std::string name = Tokens::toUpper(trimmed);
            if (name.size() > 7 && name.compare(0, 7, "OFFSET ") == 0)
            {
                name = Tokens::trim(name.substr(7));
            }
            std::map<std::string, int>::const_iterator found = offsets.find(name);
            if (found != offsets.end())
            {
                numberValue = found->second;
            }
        }
        for (int index = 0; index < width; index = index + 1)
        {
            bytes.push_back((uint8_t)((numberValue >> (8 * index)) & 0xFF));
        }
    }

    Variable buildVariable(const DataSegment &data, int offset, const std::map<std::string, int> &offsets)
    {
        Variable var;
        var.name = data.name;
        var.offset = offset;
        var.type = data.type;
        if (data.isDup)
        {
            std::vector<std::string> dupElements = Tokens::splitByComma(data.dupValue);
            for (int index = 0; index < data.dupCount; index = index + 1)
            {
                for (size_t element = 0; element < dupElements.size(); element = element + 1)
                {
                    appendValueBytes(var.bytes, dupElements[element], data.type, offsets);
                }
            }
        }
        else if (data.isArray)
        {
            for (size_t index = 0; index < data.elements.size(); index = index + 1)
            {
                appendValueBytes(var.bytes, data.elements[index], data.type, offsets);
            }
        }
        else
        {
            appendValueBytes(var.bytes, data.initValue, data.type, offsets);
        }
        return var;
    }

    void initMachineState(MachineState &state, const ParseResult &parseResult, int entryIndex)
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
        state.interruptFlag = true;
        state.directionFlag = false;
        state.variables.clear();
        // First the offsets, then the values: a variable can hold the offset
        // of another one declared further down (tabella DW msg1, msg2).
        std::map<std::string, int> offsets;
        int offset = 0;
        for (size_t index = 0; index < parseResult.dataLines.size(); index = index + 1)
        {
            Variable var = buildVariable(parseResult.dataLines[index], offset, offsets);
            if (var.name.empty() == false)
            {
                offsets[Tokens::toUpper(var.name)] = offset;
            }
            offset = offset + (int)var.bytes.size();
        }
        offset = 0;
        for (size_t index = 0; index < parseResult.dataLines.size(); index = index + 1)
        {
            Variable var = buildVariable(parseResult.dataLines[index], offset, offsets);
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
        if (stackSize > 0xFFFE)
        {
            stackSize = 0xFFFE;
        }
        state.stack.assign(stackSize, 0);
        state.sp = (uint16_t)stackSize;
        state.outputBuffer = "";
        state.inputBuffer = "";
        state.inputPosition = 0;
        state.waitingForInput = false;
        state.echoInput = true;
        state.halted = false;
        state.stepCount = 0;
        state.notice.clear();
        state.currentInstruction = firstExecutable(parseResult.codeLines, entryIndex);
        state.ip = (uint16_t)state.currentInstruction;
    }

    bool isMemoryType(OperandType type)
    {
        return type == OPERAND_MEMORY || type == OPERAND_INDEXED;
    }

    int sizeFromSize(int size)
    {
        if (size == 1)
        {
            return 1;
        }
        return 2;
    }

    int instructionSize(const MachineState &state, const CodeSegment &line)
    {
        int first = Operands::operandSize(state, line.operand1, line.op1Type);
        if (first != 0)
        {
            return sizeFromSize(first);
        }
        bool isShift = (line.opcode >= OP_SHL && line.opcode <= OP_RCR);
        if (isShift == false && (line.op2Type == OPERAND_REGISTER || isMemoryType(line.op2Type)))
        {
            int second = Operands::operandSize(state, line.operand2, line.op2Type);
            if (second != 0)
            {
                return sizeFromSize(second);
            }
        }
        return 2;
    }

    bool checkMemoryOperand(MachineState &state, const std::string &operand, OperandType type, int size)
    {
        if (isMemoryType(type) == false)
        {
            return true;
        }
        std::string trimmed = Tokens::trim(operand);
        if (trimmed.empty() == false && trimmed[0] == '@')
        {
            return true;
        }
        Operands::MemoryReference reference = Operands::resolveMemory(state, operand);
        if (Operands::isAccessValid(state, reference, size))
        {
            return true;
        }
        std::string area = "fuori dalle variabili del segmento dati";
        if (reference.inStack)
        {
            area = "fuori dallo stack";
        }
        raiseRuntimeError(state, "accesso alla memoria non valido in '" + trimmed + "': l'indirizzo " +
                                     hexText(reference.offset, 4) + " è " + area +
                                     ". Controlla il valore dei registri usati come indice.");
        return false;
    }

    bool checkOperands(MachineState &state, const CodeSegment &line, int size)
    {
        if (Tokens::isLabelOpcode(line.opcode) || line.opcode == OP_LEA || line.opcode == OP_INT)
        {
            return true;
        }
        if (checkMemoryOperand(state, line.operand1, line.op1Type, size) == false)
        {
            return false;
        }
        return checkMemoryOperand(state, line.operand2, line.op2Type, size);
    }

    int readFirst(const MachineState &state, const CodeSegment &line, int size)
    {
        return Operands::readSized(state, line.operand1, line.op1Type, size);
    }

    int readSecond(const MachineState &state, const CodeSegment &line, int size)
    {
        return Operands::readSized(state, line.operand2, line.op2Type, size);
    }

    void writeFirst(MachineState &state, const CodeSegment &line, int value, int size)
    {
        Operands::writeSized(state, line.operand1, line.op1Type, value, size);
    }

    bool pushValue(MachineState &state, int value, const std::string &instruction)
    {
        if ((int)state.sp < 2)
        {
            raiseRuntimeError(state, "stack pieno, " + instruction + " non eseguibile. Forse c'è una ricorsione infinita o troppe PUSH senza POP.");
            return false;
        }
        Memory::pushWord(state, (uint16_t)(value & 0xFFFF));
        return true;
    }

    bool popValue(MachineState &state, int &value, const std::string &instruction)
    {
        if ((int)state.sp + 2 > (int)state.stack.size())
        {
            raiseRuntimeError(state, "stack vuoto, " + instruction + " non eseguibile. Controlla che ogni POP abbia la sua PUSH.");
            return false;
        }
        value = (int)Memory::popWord(state);
        return true;
    }

    bool executeDataMove(MachineState &state, const CodeSegment &line, int size)
    {
        if (line.opcode == OP_MOV)
        {
            writeFirst(state, line, readSecond(state, line, size), size);
            return true;
        }
        if (line.opcode == OP_XCHG)
        {
            int first = readFirst(state, line, size);
            int second = readSecond(state, line, size);
            writeFirst(state, line, second, size);
            Operands::writeSized(state, line.operand2, line.op2Type, first, size);
            return true;
        }
        if (line.opcode == OP_PUSH)
        {
            pushValue(state, readFirst(state, line, 2), "PUSH");
            return true;
        }
        if (line.opcode == OP_POP)
        {
            int value = 0;
            if (popValue(state, value, "POP"))
            {
                writeFirst(state, line, value, 2);
            }
            return true;
        }
        if (line.opcode == OP_LEA)
        {
            Operands::MemoryReference reference = Operands::resolveMemory(state, line.operand2);
            writeFirst(state, line, reference.offset, 2);
            return true;
        }
        if (line.opcode == OP_PUSHF)
        {
            pushValue(state, Flags::packFlags(state), "PUSHF");
            return true;
        }
        if (line.opcode == OP_POPF)
        {
            int value = 0;
            if (popValue(state, value, "POPF"))
            {
                Flags::unpackFlags(state, value);
            }
            return true;
        }
        if (line.opcode == OP_LAHF)
        {
            Registers::write8(state, "AH", (uint8_t)(Flags::packFlags(state) & 0xD7));
            return true;
        }
        if (line.opcode == OP_SAHF)
        {
            int flags = Flags::packFlags(state) & 0xFF00;
            Flags::unpackFlags(state, flags | (Registers::read8(state, "AH") & 0xD5));
            return true;
        }
        if (line.opcode == OP_CBW)
        {
            int low = Registers::read8(state, "AL");
            if ((low & 0x80) != 0)
            {
                Registers::write8(state, "AH", 0xFF);
            }
            else
            {
                Registers::write8(state, "AH", 0x00);
            }
            return true;
        }
        if (line.opcode == OP_CWD)
        {
            if ((state.ax & 0x8000) != 0)
            {
                state.dx = 0xFFFF;
            }
            else
            {
                state.dx = 0x0000;
            }
            return true;
        }
        if (line.opcode == OP_XLAT)
        {
            int offset = (state.bx + Registers::read8(state, "AL")) & 0xFFFF;
            if (Memory::isValidDataOffset(state, offset) == false)
            {
                raiseRuntimeError(state, "XLAT legge fuori dalla tabella: BX + AL = " + hexText(offset, 4) + ".");
                return true;
            }
            Registers::write8(state, "AL", Memory::readByteAtOffset(state, offset));
            return true;
        }
        return false;
    }

    bool executeFlagControl(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode == OP_CLC)
        {
            state.carryFlag = false;
        }
        else if (line.opcode == OP_STC)
        {
            state.carryFlag = true;
        }
        else if (line.opcode == OP_CMC)
        {
            state.carryFlag = (state.carryFlag == false);
        }
        else if (line.opcode == OP_CLD)
        {
            state.directionFlag = false;
        }
        else if (line.opcode == OP_STD)
        {
            state.directionFlag = true;
        }
        else if (line.opcode == OP_CLI)
        {
            state.interruptFlag = false;
        }
        else if (line.opcode == OP_STI)
        {
            state.interruptFlag = true;
        }
        else
        {
            return false;
        }
        return true;
    }

    void executeMultiply(MachineState &state, const CodeSegment &line, int size)
    {
        int source = readFirst(state, line, size);
        bool isSigned = (line.opcode == OP_IMUL);
        bool upperHalfUsed = false;
        if (size == 1)
        {
            int product = 0;
            if (isSigned)
            {
                product = (int)(int8_t)Registers::read8(state, "AL") * (int)(int8_t)(source & 0xFF);
                upperHalfUsed = (product != (int)(int8_t)(product & 0xFF));
            }
            else
            {
                product = (int)Registers::read8(state, "AL") * (source & 0xFF);
                upperHalfUsed = ((product & 0xFF00) != 0);
            }
            state.ax = (uint16_t)(product & 0xFFFF);
        }
        else
        {
            long long product = 0;
            if (isSigned)
            {
                product = (long long)(int16_t)state.ax * (long long)(int16_t)(source & 0xFFFF);
                upperHalfUsed = (product != (long long)(int16_t)(product & 0xFFFF));
            }
            else
            {
                product = (long long)state.ax * (long long)(source & 0xFFFF);
                upperHalfUsed = (((product >> 16) & 0xFFFF) != 0);
            }
            state.ax = (uint16_t)(product & 0xFFFF);
            state.dx = (uint16_t)((product >> 16) & 0xFFFF);
        }
        state.carryFlag = upperHalfUsed;
        state.overflowFlag = upperHalfUsed;
    }

    void executeDivide(MachineState &state, const CodeSegment &line, int size)
    {
        int divisor = readFirst(state, line, size);
        bool isSigned = (line.opcode == OP_IDIV);
        std::string name = "DIV";
        if (isSigned)
        {
            name = "IDIV";
        }
        if (size == 1)
        {
            int d = divisor & 0xFF;
            int dividend = (int)state.ax;
            if (isSigned)
            {
                d = (int)(int8_t)d;
                dividend = (int)(int16_t)state.ax;
            }
            if (d == 0)
            {
                raiseRuntimeError(state, "divisione per zero: il divisore di " + name + " vale 0.");
                return;
            }
            int quotient = dividend / d;
            bool fits = (quotient >= 0 && quotient <= 0xFF);
            if (isSigned)
            {
                fits = (quotient >= -128 && quotient <= 127);
            }
            if (fits == false)
            {
                raiseRuntimeError(state, "overflow nella divisione, il quoziente non sta in AL. Con " + name +
                                             " a 8 bit il dividendo è tutto AX: ricordati di azzerare AH prima (es. MOV AH, 0).");
                return;
            }
            Registers::write8(state, "AL", (uint8_t)quotient);
            Registers::write8(state, "AH", (uint8_t)(dividend % d));
            return;
        }
        long long d = divisor & 0xFFFF;
        long long dividend = ((long long)state.dx << 16) | (long long)state.ax;
        if (isSigned)
        {
            d = (long long)(int16_t)d;
            dividend = (long long)(int32_t)(((uint32_t)state.dx << 16) | (uint32_t)state.ax);
        }
        if (d == 0)
        {
            raiseRuntimeError(state, "divisione per zero: il divisore di " + name + " vale 0.");
            return;
        }
        long long quotient = dividend / d;
        bool fits = (quotient >= 0 && quotient <= 0xFFFF);
        if (isSigned)
        {
            fits = (quotient >= -32768 && quotient <= 32767);
        }
        if (fits == false)
        {
            raiseRuntimeError(state, "overflow nella divisione, il quoziente non sta in AX. Con " + name +
                                         " a 16 bit il dividendo è DX:AX: ricordati di azzerare DX prima (es. XOR DX, DX) o di usare CWD.");
            return;
        }
        state.ax = (uint16_t)(quotient & 0xFFFF);
        state.dx = (uint16_t)((dividend % d) & 0xFFFF);
    }

    bool executeArithmetic(MachineState &state, const CodeSegment &line, int size)
    {
        bool isByte = (size == 1);
        if (line.opcode == OP_ADD || line.opcode == OP_ADC)
        {
            int carryIn = 0;
            if (line.opcode == OP_ADC && state.carryFlag)
            {
                carryIn = 1;
            }
            int result = Flags::add(state, readFirst(state, line, size), readSecond(state, line, size), carryIn, isByte);
            writeFirst(state, line, result, size);
            noteOverflow(state, size);
            return true;
        }
        if (line.opcode == OP_SUB || line.opcode == OP_SBB || line.opcode == OP_CMP)
        {
            int borrow = 0;
            if (line.opcode == OP_SBB && state.carryFlag)
            {
                borrow = 1;
            }
            int result = Flags::subtract(state, readFirst(state, line, size), readSecond(state, line, size), borrow, isByte);
            if (line.opcode != OP_CMP)
            {
                writeFirst(state, line, result, size);
                noteOverflow(state, size);
            }
            return true;
        }
        if (line.opcode == OP_INC || line.opcode == OP_DEC)
        {
            bool savedCarry = state.carryFlag;
            int result = 0;
            if (line.opcode == OP_INC)
            {
                result = Flags::add(state, readFirst(state, line, size), 1, 0, isByte);
            }
            else
            {
                result = Flags::subtract(state, readFirst(state, line, size), 1, 0, isByte);
            }
            state.carryFlag = savedCarry;
            writeFirst(state, line, result, size);
            noteOverflow(state, size);
            return true;
        }
        if (line.opcode == OP_NEG)
        {
            int result = Flags::subtract(state, 0, readFirst(state, line, size), 0, isByte);
            writeFirst(state, line, result, size);
            noteOverflow(state, size);
            return true;
        }
        if (line.opcode == OP_MUL || line.opcode == OP_IMUL)
        {
            executeMultiply(state, line, size);
            return true;
        }
        if (line.opcode == OP_DIV || line.opcode == OP_IDIV)
        {
            executeDivide(state, line, size);
            return true;
        }
        return false;
    }

    bool executeDecimalAdjust(MachineState &state, const CodeSegment &line)
    {
        int al = Registers::read8(state, "AL");
        if (line.opcode == OP_AAA || line.opcode == OP_AAS)
        {
            if ((al & 0x0F) > 9 || state.auxiliaryFlag)
            {
                int ah = Registers::read8(state, "AH");
                if (line.opcode == OP_AAA)
                {
                    al = al + 6;
                    ah = ah + 1;
                }
                else
                {
                    al = al - 6;
                    ah = ah - 1;
                }
                Registers::write8(state, "AH", (uint8_t)(ah & 0xFF));
                state.auxiliaryFlag = true;
                state.carryFlag = true;
            }
            else
            {
                state.auxiliaryFlag = false;
                state.carryFlag = false;
            }
            Registers::write8(state, "AL", (uint8_t)(al & 0x0F));
            return true;
        }
        if (line.opcode == OP_AAM)
        {
            Registers::write8(state, "AH", (uint8_t)(al / 10));
            Registers::write8(state, "AL", (uint8_t)(al % 10));
            Flags::updateZeroSignParity(state, al % 10, true);
            return true;
        }
        if (line.opcode == OP_AAD)
        {
            int result = (Registers::read8(state, "AH") * 10 + al) & 0xFF;
            Registers::write8(state, "AL", (uint8_t)result);
            Registers::write8(state, "AH", 0);
            Flags::updateZeroSignParity(state, result, true);
            return true;
        }
        if (line.opcode == OP_DAA || line.opcode == OP_DAS)
        {
            int original = al;
            bool originalCarry = state.carryFlag;
            state.carryFlag = false;
            if ((al & 0x0F) > 9 || state.auxiliaryFlag)
            {
                if (line.opcode == OP_DAA)
                {
                    al = al + 6;
                    state.carryFlag = originalCarry || al > 0xFF;
                }
                else
                {
                    al = al - 6;
                    state.carryFlag = originalCarry || al < 0;
                }
                al = al & 0xFF;
                state.auxiliaryFlag = true;
            }
            else
            {
                state.auxiliaryFlag = false;
            }
            if (original > 0x99 || originalCarry)
            {
                if (line.opcode == OP_DAA)
                {
                    al = (al + 0x60) & 0xFF;
                }
                else
                {
                    al = (al - 0x60) & 0xFF;
                }
                state.carryFlag = true;
            }
            Registers::write8(state, "AL", (uint8_t)al);
            Flags::updateZeroSignParity(state, al, true);
            return true;
        }
        return false;
    }

    bool executeLogic(MachineState &state, const CodeSegment &line, int size)
    {
        bool isByte = (size == 1);
        if (line.opcode == OP_AND || line.opcode == OP_OR || line.opcode == OP_XOR || line.opcode == OP_TEST)
        {
            int a = readFirst(state, line, size);
            int b = readSecond(state, line, size);
            int result = 0;
            if (line.opcode == OP_AND || line.opcode == OP_TEST)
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
            if (line.opcode != OP_TEST)
            {
                writeFirst(state, line, result, size);
            }
            return true;
        }
        if (line.opcode == OP_NOT)
        {
            writeFirst(state, line, ~readFirst(state, line, size), size);
            return true;
        }
        return false;
    }

    bool executeShift(MachineState &state, const CodeSegment &line, int size)
    {
        if (line.opcode < OP_SHL || line.opcode > OP_RCR)
        {
            return false;
        }
        int width = 16;
        int mask = 0xFFFF;
        int topMask = 0x8000;
        if (size == 1)
        {
            width = 8;
            mask = 0xFF;
            topMask = 0x80;
        }
        int original = readFirst(state, line, size) & mask;
        int value = original;
        int count = 1;
        if (line.op2Type != OPERAND_NONE)
        {
            count = readSecond(state, line, 1) & 0xFF;
        }
        if (count == 0)
        {
            return true;
        }
        for (int iteration = 0; iteration < count; iteration = iteration + 1)
        {
            int top = 0;
            if ((value & topMask) != 0)
            {
                top = 1;
            }
            int bottom = value & 1;
            int oldCarry = 0;
            if (state.carryFlag)
            {
                oldCarry = 1;
            }
            if (line.opcode == OP_SHL)
            {
                state.carryFlag = (top != 0);
                value = (value << 1) & mask;
            }
            else if (line.opcode == OP_SHR)
            {
                state.carryFlag = (bottom != 0);
                value = value >> 1;
            }
            else if (line.opcode == OP_SAR)
            {
                state.carryFlag = (bottom != 0);
                value = (value >> 1) | (value & topMask);
            }
            else if (line.opcode == OP_ROL)
            {
                value = ((value << 1) | top) & mask;
                state.carryFlag = (top != 0);
            }
            else if (line.opcode == OP_ROR)
            {
                value = ((value >> 1) | (bottom << (width - 1))) & mask;
                state.carryFlag = (bottom != 0);
            }
            else if (line.opcode == OP_RCL)
            {
                value = ((value << 1) | oldCarry) & mask;
                state.carryFlag = (top != 0);
            }
            else
            {
                value = ((value >> 1) | (oldCarry << (width - 1))) & mask;
                state.carryFlag = (bottom != 0);
            }
        }
        bool resultTop = ((value & topMask) != 0);
        bool resultNextTop = ((value & (topMask >> 1)) != 0);
        if (line.opcode == OP_SHL || line.opcode == OP_ROL || line.opcode == OP_RCL)
        {
            state.overflowFlag = (resultTop != state.carryFlag);
        }
        else if (line.opcode == OP_SHR)
        {
            state.overflowFlag = ((original & topMask) != 0);
        }
        else if (line.opcode == OP_SAR)
        {
            state.overflowFlag = false;
        }
        else
        {
            state.overflowFlag = (resultTop != resultNextTop);
        }
        if (line.opcode == OP_SHL || line.opcode == OP_SHR || line.opcode == OP_SAR)
        {
            Flags::updateZeroSignParity(state, value, size == 1);
        }
        writeFirst(state, line, value, size);
        return true;
    }

    bool stringStep(MachineState &state, OpCode opcode)
    {
        int size = 2;
        if (opcode == OP_MOVSB || opcode == OP_LODSB || opcode == OP_STOSB || opcode == OP_CMPSB || opcode == OP_SCASB)
        {
            size = 1;
        }
        int delta = size;
        if (state.directionFlag)
        {
            delta = -size;
        }
        bool usesSource = (opcode == OP_MOVSB || opcode == OP_MOVSW || opcode == OP_LODSB || opcode == OP_LODSW ||
                           opcode == OP_CMPSB || opcode == OP_CMPSW);
        bool usesDestination = (opcode != OP_LODSB && opcode != OP_LODSW);
        Operands::MemoryReference source;
        source.offset = state.si;
        source.size = size;
        source.inStack = false;
        source.hasVariable = false;
        Operands::MemoryReference destination = source;
        destination.offset = state.di;
        if (usesSource && Operands::isAccessValid(state, source, size) == false)
        {
            raiseRuntimeError(state, "l'istruzione su stringa legge fuori dai dati: SI = " + hexText(state.si, 4) + ".");
            return false;
        }
        if (usesDestination && Operands::isAccessValid(state, destination, size) == false)
        {
            raiseRuntimeError(state, "l'istruzione su stringa scrive fuori dai dati: DI = " + hexText(state.di, 4) + ".");
            return false;
        }
        int sourceValue = 0;
        int destinationValue = 0;
        if (usesSource)
        {
            sourceValue = Memory::readByteAtOffset(state, source.offset);
            if (size == 2)
            {
                sourceValue = Memory::readWordAtOffset(state, source.offset);
            }
        }
        if (usesDestination)
        {
            destinationValue = Memory::readByteAtOffset(state, destination.offset);
            if (size == 2)
            {
                destinationValue = Memory::readWordAtOffset(state, destination.offset);
            }
        }
        int accumulator = state.ax;
        if (size == 1)
        {
            accumulator = Registers::read8(state, "AL");
        }
        if (opcode == OP_MOVSB || opcode == OP_MOVSW || opcode == OP_STOSB || opcode == OP_STOSW)
        {
            int value = sourceValue;
            if (opcode == OP_STOSB || opcode == OP_STOSW)
            {
                value = accumulator;
            }
            if (size == 1)
            {
                Memory::writeByteAtOffset(state, destination.offset, (uint8_t)(value & 0xFF));
            }
            else
            {
                Memory::writeWordAtOffset(state, destination.offset, (uint16_t)(value & 0xFFFF));
            }
        }
        else if (opcode == OP_LODSB)
        {
            Registers::write8(state, "AL", (uint8_t)sourceValue);
        }
        else if (opcode == OP_LODSW)
        {
            state.ax = (uint16_t)sourceValue;
        }
        else if (opcode == OP_CMPSB || opcode == OP_CMPSW)
        {
            Flags::subtract(state, sourceValue, destinationValue, 0, size == 1);
        }
        else
        {
            Flags::subtract(state, accumulator, destinationValue, 0, size == 1);
        }
        if (usesSource)
        {
            state.si = (uint16_t)((state.si + delta) & 0xFFFF);
        }
        if (usesDestination)
        {
            state.di = (uint16_t)((state.di + delta) & 0xFFFF);
        }
        return true;
    }

    bool executeString(MachineState &state, const CodeSegment &line)
    {
        if (Tokens::isStringOpcode(line.opcode) == false)
        {
            return false;
        }
        if (line.prefix.empty())
        {
            stringStep(state, line.opcode);
            return true;
        }
        bool comparing = (line.opcode == OP_CMPSB || line.opcode == OP_CMPSW || line.opcode == OP_SCASB || line.opcode == OP_SCASW);
        while (state.cx != 0)
        {
            if (stringStep(state, line.opcode) == false)
            {
                return true;
            }
            state.cx = (uint16_t)(state.cx - 1);
            if (comparing && line.prefix == "REPE" && state.zeroFlag == false)
            {
                break;
            }
            if (comparing && line.prefix == "REPNE" && state.zeroFlag)
            {
                break;
            }
        }
        return true;
    }

    bool jumpTo(ExecutionContext &ctx, MachineState &state, const std::string &label)
    {
        std::map<std::string, int>::const_iterator found = ctx.labels.find(Tokens::toUpper(Tokens::trim(label)));
        if (found == ctx.labels.end())
        {
            raiseRuntimeError(state, "etichetta non trovata: " + label + ".");
            return false;
        }
        state.currentInstruction = firstExecutable(ctx.code, found->second);
        return true;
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
        if (opcode == OP_JP)
        {
            return state.parityFlag;
        }
        if (opcode == OP_JNP)
        {
            return state.parityFlag == false;
        }
        if (opcode == OP_JCXZ)
        {
            return state.cx == 0;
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
        if ((line.opcode >= OP_JE && line.opcode <= OP_JNS) || line.opcode == OP_JP || line.opcode == OP_JNP || line.opcode == OP_JCXZ)
        {
            if (conditionMet(state, line.opcode))
            {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_LOOP || line.opcode == OP_LOOPE || line.opcode == OP_LOOPNE)
        {
            state.cx = (uint16_t)(state.cx - 1);
            bool repeat = (state.cx != 0);
            if (line.opcode == OP_LOOPE)
            {
                repeat = repeat && state.zeroFlag;
            }
            if (line.opcode == OP_LOOPNE)
            {
                repeat = repeat && state.zeroFlag == false;
            }
            if (repeat)
            {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_CALL)
        {
            if (pushValue(state, fallthrough, "CALL"))
            {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_RET)
        {
            int target = 0;
            if (popValue(state, target, "RET") == false)
            {
                return true;
            }
            if (target < 0 || target > (int)ctx.code.size())
            {
                raiseRuntimeError(state, "RET ha letto dallo stack un indirizzo di ritorno non valido (" + hexText(target, 4) +
                                             "). Controlla che PUSH e POP nella procedura siano bilanciati.");
                return true;
            }
            if (line.op1Type != OPERAND_NONE)
            {
                int extra = readFirst(state, line, 2);
                state.sp = (uint16_t)((state.sp + extra) & 0xFFFF);
            }
            state.currentInstruction = target;
            return true;
        }
        return false;
    }

    bool takeInputChar(MachineState &state, char &character)
    {
        if (state.inputPosition >= (int)state.inputBuffer.size())
        {
            state.waitingForInput = true;
            return false;
        }
        character = state.inputBuffer[state.inputPosition];
        state.inputPosition = state.inputPosition + 1;
        return true;
    }

    void printString(MachineState &state)
    {
        int offset = (int)state.dx;
        std::string text;
        while (true)
        {
            if (Memory::isValidDataOffset(state, offset) == false)
            {
                state.outputBuffer += text;
                raiseRuntimeError(state, "INT 21h/09h: la stringa non termina con '$'. Aggiungi '$' alla fine (es. msg DB \"Ciao$\") e usa MOV DX, OFFSET msg.");
                return;
            }
            char character = (char)Memory::readByteAtOffset(state, offset);
            if (character == '$')
            {
                break;
            }
            text.push_back(character);
            offset = offset + 1;
        }
        state.outputBuffer += text;
    }

    void readLine(MachineState &state)
    {
        int base = (int)state.dx;
        if (Memory::isValidDataOffset(state, base) == false || Memory::isValidDataOffset(state, base + 1) == false)
        {
            raiseRuntimeError(state, "INT 21h/0Ah: DX deve puntare a un buffer (es. buf DB 20, ?, 20 DUP(?)).");
            return;
        }
        if (state.inputPosition >= (int)state.inputBuffer.size())
        {
            state.waitingForInput = true;
            return;
        }
        int maxLength = Memory::readByteAtOffset(state, base);
        std::string lineRead;
        while (state.inputPosition < (int)state.inputBuffer.size())
        {
            char character = state.inputBuffer[state.inputPosition];
            state.inputPosition = state.inputPosition + 1;
            if (character == '\r' || character == '\n')
            {
                break;
            }
            lineRead.push_back(character);
        }
        int capacity = maxLength - 1;
        if (capacity < 0)
        {
            capacity = 0;
        }
        if ((int)lineRead.size() > capacity)
        {
            lineRead = lineRead.substr(0, capacity);
        }
        Memory::writeByteAtOffset(state, base + 1, (uint8_t)lineRead.size());
        for (int index = 0; index < (int)lineRead.size(); index = index + 1)
        {
            Memory::writeByteAtOffset(state, base + 2 + index, (uint8_t)lineRead[index]);
        }
        Memory::writeByteAtOffset(state, base + 2 + (int)lineRead.size(), 0x0D);
        if (state.echoInput)
        {
            state.outputBuffer += lineRead;
        }
    }

    bool executeInterrupt(MachineState &state, const CodeSegment &line)
    {
        if (line.opcode != OP_INT)
        {
            return false;
        }
        int number = readFirst(state, line, 1) & 0xFF;
        if (number == 0x20)
        {
            state.halted = true;
            return true;
        }
        if (number != 0x21)
        {
            appendMessage(state, "Avviso: INT " + hexText(number, 2) + " non è supportato dal simulatore (sono disponibili INT 21h e INT 20h).");
            return true;
        }
        int service = Registers::read8(state, "AH");
        char character = 0;
        if (service == 0x4C || service == 0x00)
        {
            state.halted = true;
        }
        else if (service == 0x02)
        {
            state.outputBuffer.push_back((char)Registers::read8(state, "DL"));
            Registers::write8(state, "AL", Registers::read8(state, "DL"));
        }
        else if (service == 0x06)
        {
            int dl = Registers::read8(state, "DL");
            if (dl != 0xFF)
            {
                state.outputBuffer.push_back((char)dl);
                Registers::write8(state, "AL", (uint8_t)dl);
            }
            else if (state.inputPosition < (int)state.inputBuffer.size())
            {
                takeInputChar(state, character);
                Registers::write8(state, "AL", (uint8_t)character);
                state.zeroFlag = false;
            }
            else
            {
                Registers::write8(state, "AL", 0);
                state.zeroFlag = true;
            }
        }
        else if (service == 0x09)
        {
            printString(state);
        }
        else if (service == 0x01)
        {
            if (takeInputChar(state, character))
            {
                Registers::write8(state, "AL", (uint8_t)character);
                if (character != '\r' && state.echoInput)
                {
                    state.outputBuffer.push_back(character);
                }
            }
        }
        else if (service == 0x07 || service == 0x08)
        {
            if (takeInputChar(state, character))
            {
                Registers::write8(state, "AL", (uint8_t)character);
            }
        }
        else if (service == 0x0A)
        {
            readLine(state);
        }
        else
        {
            appendMessage(state, "Avviso: servizio INT 21h con AH = " + hexText(service, 2) +
                                     " non supportato (disponibili: 01h, 02h, 06h, 07h, 08h, 09h, 0Ah, 4Ch).");
        }
        return true;
    }

    void executeInstruction(ExecutionContext &ctx, MachineState &state, const CodeSegment &line, int fallthrough)
    {
        state.currentInstruction = fallthrough;
        int size = instructionSize(state, line);
        if (checkOperands(state, line, size) == false)
        {
            return;
        }
        if (executeDataMove(state, line, size))
        {
            return;
        }
        if (executeFlagControl(state, line))
        {
            return;
        }
        if (executeArithmetic(state, line, size))
        {
            return;
        }
        if (executeDecimalAdjust(state, line))
        {
            return;
        }
        if (executeLogic(state, line, size))
        {
            return;
        }
        if (executeShift(state, line, size))
        {
            return;
        }
        if (executeString(state, line))
        {
            return;
        }
        if (executeControlFlow(ctx, state, line, fallthrough))
        {
            return;
        }
        executeInterrupt(state, line);
    }

    // Approximate memory used by one saved state.
    size_t stateBytes(const MachineState &state)
    {
        size_t bytes = sizeof(MachineState) + state.stack.size() + state.outputBuffer.size() +
                       state.inputBuffer.size() + state.notice.size();
        for (size_t index = 0; index < state.variables.size(); index = index + 1)
        {
            bytes = bytes + sizeof(Variable) + state.variables[index].name.size() + state.variables[index].bytes.size();
        }
        return bytes;
    }

    // How many states the history keeps: HISTORY_LIMIT, or fewer when every state
    // is big (a lot of data or output), so going back never fills the memory.
    size_t historyLimit(const MachineState &state)
    {
        size_t limit = (size_t)Executor::HISTORY_BYTES / stateBytes(state);
        if (limit > (size_t)Executor::HISTORY_LIMIT)
        {
            limit = (size_t)Executor::HISTORY_LIMIT;
        }
        if (limit < 100)
        {
            limit = 100;
        }
        return limit;
    }

    // The next state starts as a copy of the current one. With a full history the
    // oldest state is reused: copying into its buffers needs no new memory, and of
    // its variables (same program, same names) only the bytes that changed are
    // copied. This makes long runs several times faster.
    void copyCurrent(ExecutionContext &ctx, MachineState &next)
    {
        size_t limit = historyLimit(ctx.history.back());
        while (ctx.history.size() > limit)
        {
            ctx.history.pop_front();
        }
        if (ctx.history.size() < limit)
        {
            next = ctx.history.back();
            return;
        }
        next = std::move(ctx.history.front());
        ctx.history.pop_front();
        MachineState &current = ctx.history.back();
        std::vector<Variable> recycled;
        std::vector<Variable> variables;
        recycled.swap(next.variables);
        variables.swap(current.variables);
        next = current;
        current.variables.swap(variables);
        next.variables.swap(recycled);
        if (next.variables.size() != current.variables.size())
        {
            next.variables = current.variables;
            return;
        }
        for (size_t index = 0; index < current.variables.size(); index = index + 1)
        {
            Variable &target = next.variables[index];
            const Variable &source = current.variables[index];
            if (target.offset != source.offset || target.type != source.type || target.name != source.name)
            {
                target = source;
            }
            else if (target.bytes != source.bytes)
            {
                target.bytes = source.bytes;
            }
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
    int entryIndex = 0;
    if (parseResult.entryLabel.empty() == false)
    {
        std::map<std::string, int>::const_iterator found = ctx.labels.find(Tokens::toUpper(parseResult.entryLabel));
        if (found != ctx.labels.end())
        {
            entryIndex = found->second;
        }
    }
    initMachineState(ctx.initialState, parseResult, entryIndex);
    ctx.history.clear();
    ctx.history.push_back(ctx.initialState);
}

bool Executor::step(ExecutionContext &ctx)
{
    if (ctx.history.back().halted)
    {
        return false;
    }
    MachineState state;
    copyCurrent(ctx, state);
    state.waitingForInput = false;
    state.stepCount = state.stepCount + 1;
    state.notice.clear();
    if (state.currentInstruction >= (int)ctx.code.size())
    {
        state.halted = true;
        appendMessage(state, "Avviso: il programma è arrivato alla fine del codice senza terminare. Chiudi il programma con MOV AH, 4Ch e INT 21h.");
        ctx.history.push_back(std::move(state));
        return false;
    }
    const CodeSegment &line = ctx.code[state.currentInstruction];
    int fallthrough = firstExecutable(ctx.code, state.currentInstruction + 1);
    executeInstruction(ctx, state, line, fallthrough);
    if (state.waitingForInput)
    {
        ctx.history.back().waitingForInput = true;
        return false;
    }
    state.ip = (uint16_t)state.currentInstruction;
    bool running = (state.halted == false);
    ctx.history.push_back(std::move(state));
    return running;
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
    ctx.history.clear();
    ctx.history.push_back(ctx.initialState);
}

int Executor::run(ExecutionContext &ctx, int maxSteps)
{
    int executed = 0;
    while (executed < maxSteps)
    {
        const MachineState &top = ctx.history.back();
        if (top.halted || top.waitingForInput)
        {
            return executed;
        }
        step(ctx);
        executed = executed + 1;
    }
    MachineState &top = ctx.history.back();
    if (top.halted == false && top.waitingForInput == false)
    {
        appendMessage(top, "Avviso: esecuzione fermata dopo " + std::to_string(maxSteps) +
                               " istruzioni. Forse il programma contiene un ciclo infinito.");
    }
    return executed;
}

void Executor::provideInput(ExecutionContext &ctx, const std::string &text)
{
    MachineState &top = ctx.history.back();
    if (text.empty())
    {
        top.inputBuffer += "\r";
    }
    else
    {
        top.inputBuffer += text;
    }
    top.waitingForInput = false;
}

const MachineState &Executor::current(const ExecutionContext &ctx)
{
    return ctx.history.back();
}
