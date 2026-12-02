#include "flow/Flowchart.h"
#include "parser/Tokens.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

using namespace Flowchart;

namespace
{
    struct Symbols
    {
        const char *assign;
        const char *notEqual;
        const char *lessEqual;
        const char *greaterEqual;
        const char *times;
        const char *divide;
        const char *minus;
        const char *swap;
        const char *openQuote;
        const char *closeQuote;
        const char *ellipsis;
    };

    const Symbols UNICODE_SYMBOLS = {"\xE2\x86\x90", "\xE2\x89\xA0", "\xE2\x89\xA4", "\xE2\x89\xA5", "\xC3\x97", "\xC3\xB7",
                                     "\xE2\x88\x92", "\xE2\x86\x94", "\xC2\xAB", "\xC2\xBB", "\xE2\x80\xA6"};
    const Symbols ASCII_SYMBOLS = {"<-", "!=", "<=", ">=", "*", "/", "-", "<->", "\"", "\"", "..."};

    const double PAD_X = 14.0;
    const double PAD_Y = 9.0;
    const double GAP_Y = 32.0;
    const double LANE_GAP = 16.0;
    const double LANE_MARGIN = 24.0;
    const double CHART_GAP = 56.0;
    const double MARGIN = 24.0;
    const double TITLE_HEIGHT = 36.0;
    const double IO_SLANT = 12.0;
    const double MIN_WIDTH = 112.0;
    const int MAX_PROCESS_LINES = 6;

    enum Kind
    {
        KIND_PROCESS,
        KIND_DECISION,
        KIND_IO,
        KIND_CALL,
        KIND_END,
        KIND_RETURN,
        KIND_JUMP
    };

    int glyphCount(const std::string &text)
    {
        int count = 0;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            if (((unsigned char)text[index] & 0xC0) != 0x80)
            {
                count = count + 1;
            }
        }
        return count;
    }

    std::string collapseSpaces(const std::string &text)
    {
        std::string result;
        bool inSingle = false;
        bool inDouble = false;
        bool lastSpace = false;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            char character = text[index];
            if (character == '\t')
            {
                character = ' ';
            }
            if (character == '\'' && inDouble == false)
            {
                inSingle = !inSingle;
            }
            else if (character == '"' && inSingle == false)
            {
                inDouble = !inDouble;
            }
            if (character == ' ' && inSingle == false && inDouble == false)
            {
                if (lastSpace == false)
                {
                    result += ' ';
                }
                lastSpace = true;
                continue;
            }
            lastSpace = false;
            result += character;
        }
        return Tokens::trim(result);
    }

    bool startsWithWord(const std::string &upperText, const std::string &word)
    {
        if (upperText.compare(0, word.size(), word) != 0)
        {
            return false;
        }
        return upperText.size() == word.size() || upperText[word.size()] == ' ' || upperText[word.size()] == '\t';
    }

    bool isIdentifierChar(char value)
    {
        return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') ||
               value == '_' || value == '@' || value == '?' || value == '$';
    }

    struct Builder
    {
        const ParseResult &program;
        const std::vector<CodeSegment> &code;
        Options options;
        Symbols symbols;
        std::map<std::string, int> labels;
        std::map<std::string, const DataSegment *> variables;
        std::set<int> targets;

        Builder(const ParseResult &source, const Options &chosen)
            : program(source), code(source.codeLines), options(chosen)
        {
            symbols = options.ascii ? ASCII_SYMBOLS : UNICODE_SYMBOLS;
            for (size_t index = 0; index < code.size(); index = index + 1)
            {
                if (code[index].isLabel && labels.count(Tokens::toUpper(code[index].labelName)) == 0)
                {
                    labels[Tokens::toUpper(code[index].labelName)] = (int)index;
                }
            }
            for (size_t index = 0; index < program.dataLines.size(); index = index + 1)
            {
                if (program.dataLines[index].name.empty() == false)
                {
                    variables[Tokens::toUpper(program.dataLines[index].name)] = &program.dataLines[index];
                }
            }
            // every jump or call target starts a new block
            for (size_t index = 0; index < code.size(); index = index + 1)
            {
                OpCode opcode = code[index].opcode;
                if (executable((int)index) && (opcode == OP_JMP || opcode == OP_CALL || isConditional(opcode)))
                {
                    int target = labelTarget(code[index].operand1);
                    if (target >= 0)
                    {
                        targets.insert(target);
                    }
                }
            }
        }

        /* ---------- instructions ---------- */

        bool executable(int index) const
        {
            return index >= 0 && index < (int)code.size() && code[index].isComment == false && code[index].opcode != OP_NONE;
        }

        int firstExecutable(int from) const
        {
            int index = from < 0 ? 0 : from;
            while (index < (int)code.size() && executable(index) == false)
            {
                index = index + 1;
            }
            return index;
        }

        int next(int index) const
        {
            return firstExecutable(index + 1);
        }

        int labelTarget(const std::string &operand) const
        {
            std::map<std::string, int>::const_iterator found = labels.find(Tokens::toUpper(Tokens::trim(operand)));
            if (found == labels.end())
            {
                return -1;
            }
            return firstExecutable(found->second);
        }

        // Follows JMP chains; -2 marks a jump loop (e.g. "fine: jmp fine").
        int resolve(int index) const
        {
            std::set<int> seen;
            while (index >= 0 && index < (int)code.size() && code[index].opcode == OP_JMP)
            {
                if (seen.count(index) != 0)
                {
                    return -2;
                }
                seen.insert(index);
                index = labelTarget(code[index].operand1);
            }
            return index;
        }

        std::string text(int index) const
        {
            std::string line = Tokens::stripComment(code[index].sourceText);
            if (code[index].isLabel)
            {
                size_t colon = line.find(':');
                if (colon != std::string::npos &&
                    Tokens::toUpper(Tokens::trim(line.substr(0, colon))) == Tokens::toUpper(code[index].labelName))
                {
                    line = line.substr(colon + 1);
                }
            }
            return collapseSpaces(line);
        }

        // Mnemonic and operands as written in the source (constants not replaced).
        void split(int index, std::string &mnemonic, std::vector<std::string> &operands) const
        {
            std::string line = text(index);
            size_t space = line.find(' ');
            mnemonic = Tokens::toUpper(line.substr(0, space));
            std::string rest = space == std::string::npos ? "" : Tokens::trim(line.substr(space + 1));
            std::string prefix;
            if (Tokens::lookupPrefix(mnemonic, prefix) && rest.empty() == false)
            {
                size_t second = rest.find(' ');
                mnemonic = Tokens::toUpper(rest.substr(0, second));
                rest = second == std::string::npos ? "" : Tokens::trim(rest.substr(second + 1));
            }
            operands.clear();
            if (rest.empty() == false)
            {
                operands = Tokens::splitByComma(rest);
            }
        }

        std::string operand(int index, size_t position) const
        {
            std::string mnemonic;
            std::vector<std::string> operands;
            split(index, mnemonic, operands);
            return position < operands.size() ? operands[position] : "";
        }

        /* ---------- operand formatting ---------- */

        std::string format(const std::string &raw) const
        {
            std::string value = Tokens::trim(raw);
            std::string upper = Tokens::toUpper(value);
            const char *sizes[] = {"BYTE PTR", "WORD PTR", "DWORD PTR"};
            for (int index = 0; index < 3; index = index + 1)
            {
                if (startsWithWord(upper, sizes[index]))
                {
                    value = Tokens::trim(value.substr(std::string(sizes[index]).size()));
                    upper = Tokens::toUpper(value);
                }
            }
            if (startsWithWord(upper, "OFFSET"))
            {
                return std::string("indirizzo di ") + Tokens::trim(value.substr(6));
            }
            std::string result;
            size_t index = 0;
            while (index < value.size())
            {
                char character = value[index];
                if (character == '\'' || character == '"')
                {
                    size_t end = value.find(character, index + 1);
                    end = end == std::string::npos ? value.size() : end + 1;
                    result += value.substr(index, end - index);
                    index = end;
                    continue;
                }
                if (isIdentifierChar(character))
                {
                    size_t start = index;
                    while (index < value.size() && isIdentifierChar(value[index]))
                    {
                        index = index + 1;
                    }
                    std::string word = value.substr(start, index - start);
                    result += Tokens::isRegister(word) ? Tokens::toUpper(word) : word;
                    continue;
                }
                result += character;
                index = index + 1;
            }
            return result;
        }

        bool sameOperand(const std::string &first, const std::string &second) const
        {
            return Tokens::toUpper(Tokens::trim(first)) == Tokens::toUpper(Tokens::trim(second));
        }

        // 1 or 2 bytes, for MUL and DIV.
        int width(const std::string &raw) const
        {
            std::string upper = Tokens::toUpper(Tokens::trim(raw));
            int registerSize = Tokens::registerWidth(upper);
            if (registerSize != 0)
            {
                return registerSize;
            }
            if (startsWithWord(upper, "BYTE"))
            {
                return 1;
            }
            if (startsWithWord(upper, "WORD"))
            {
                return 2;
            }
            std::string name;
            for (size_t index = 0; index < upper.size() && isIdentifierChar(upper[index]); index = index + 1)
            {
                name += upper[index];
            }
            std::map<std::string, const DataSegment *>::const_iterator found = variables.find(name);
            if (found != variables.end() && found->second->type == TYPE_DB)
            {
                return 1;
            }
            return 2;
        }

        std::string quoted(const std::string &inner) const
        {
            return std::string(symbols.openQuote) + inner + symbols.closeQuote;
        }

        // Text of a '$'-terminated string variable, for "Scrivi «...»".
        std::string stringOf(const std::string &name) const
        {
            std::map<std::string, const DataSegment *>::const_iterator found = variables.find(Tokens::toUpper(Tokens::trim(name)));
            if (found == variables.end() || found->second->isDup)
            {
                return "";
            }
            const DataSegment &data = *found->second;
            std::vector<std::string> parts = data.isArray ? data.elements : std::vector<std::string>(1, data.initValue);
            std::string result;
            for (size_t index = 0; index < parts.size(); index = index + 1)
            {
                std::string part = Tokens::trim(parts[index]);
                if (part.size() >= 2 && (part[0] == '\'' || part[0] == '"'))
                {
                    std::string inner = part.substr(1, part.size() - 2);
                    size_t dollar = inner.find('$');
                    result += inner.substr(0, dollar);
                    if (dollar != std::string::npos)
                    {
                        break;
                    }
                }
            }
            if (glyphCount(result) > 32)
            {
                std::string cut;
                int glyphs = 0;
                for (size_t index = 0; index < result.size(); index = index + 1)
                {
                    if (((unsigned char)result[index] & 0xC0) != 0x80)
                    {
                        if (glyphs == 30)
                        {
                            break;
                        }
                        glyphs = glyphs + 1;
                    }
                    cut += result[index];
                }
                result = cut + symbols.ellipsis;
            }
            return result;
        }

        /* ---------- classification ---------- */

        bool isConditional(OpCode opcode) const
        {
            return (opcode >= OP_JE && opcode <= OP_JNS) || opcode == OP_JP || opcode == OP_JNP || opcode == OP_JCXZ ||
                   opcode == OP_LOOP || opcode == OP_LOOPE || opcode == OP_LOOPNE;
        }

        bool usesFlagsOnly(OpCode opcode) const
        {
            return isConditional(opcode) && opcode != OP_JCXZ && opcode != OP_LOOP;
        }

        int interruptNumber(int index) const
        {
            std::string value = Tokens::toUpper(Tokens::trim(code[index].operand1));
            if (value.empty())
            {
                return -1;
            }
            int base = 10;
            if (value[value.size() - 1] == 'H')
            {
                base = 16;
                value = value.substr(0, value.size() - 1);
            }
            char *end = nullptr;
            long number = std::strtol(value.c_str(), &end, base);
            return (end != nullptr && *end == '\0') ? (int)number : -1;
        }

        bool immediateValue(const std::string &raw, int &value) const
        {
            std::string text = Tokens::toUpper(Tokens::trim(raw));
            if (text.size() == 3 && (text[0] == '\'' || text[0] == '"') && text[2] == text[0])
            {
                value = (unsigned char)raw[Tokens::trim(raw).find_first_of("'\"") + 1];
                return true;
            }
            if (text.empty() || (text[0] < '0' || text[0] > '9'))
            {
                return false;
            }
            int base = 10;
            if (text[text.size() - 1] == 'H')
            {
                base = 16;
                text = text.substr(0, text.size() - 1);
            }
            else if (text[text.size() - 1] == 'B' && text.find_first_not_of("01B") == std::string::npos)
            {
                base = 2;
                text = text.substr(0, text.size() - 1);
            }
            char *end = nullptr;
            long number = std::strtol(text.c_str(), &end, base);
            if (end == nullptr || *end != '\0')
            {
                return false;
            }
            value = (int)number;
            return true;
        }

        // Previous instruction in a straight line: same block, no label in between.
        int previous(int index) const
        {
            if (targets.count(index) != 0)
            {
                return -1;
            }
            int before = index - 1;
            while (before >= 0 && executable(before) == false)
            {
                before = before - 1;
            }
            if (before < 0 || next(before) != index)
            {
                return -1;
            }
            OpCode opcode = code[before].opcode;
            if (opcode == OP_JMP || isConditional(opcode) || opcode == OP_RET || opcode == OP_HLT || opcode == OP_CALL)
            {
                return -1;
            }
            return before;
        }

        // Value of AH right before an INT 21h, looking back in the same block.
        int knownAh(int index) const
        {
            int current = previous(index);
            int steps = 0;
            while (current >= 0 && steps < 16)
            {
                const CodeSegment &line = code[current];
                std::string destination = Tokens::toUpper(Tokens::trim(line.operand1));
                int value = 0;
                if (line.opcode == OP_MOV && destination == "AH")
                {
                    return immediateValue(operand(current, 1), value) ? (value & 0xFF) : -1;
                }
                if (line.opcode == OP_MOV && destination == "AX")
                {
                    return immediateValue(operand(current, 1), value) ? ((value >> 8) & 0xFF) : -1;
                }
                if (line.opcode == OP_INT && interruptNumber(current) == 0x21)
                {
                    // the DOS character and string services leave AH unchanged
                    int before = knownAh(current);
                    if (before == 0x01 || before == 0x02 || before == 0x06 || before == 0x07 || before == 0x08 || before == 0x09 || before == 0x0A)
                    {
                        return before;
                    }
                    return -1;
                }
                if (destination == "AH" || destination == "AX" || line.opcode == OP_MUL || line.opcode == OP_IMUL ||
                    line.opcode == OP_DIV || line.opcode == OP_IDIV || line.opcode == OP_CBW || line.opcode == OP_LAHF ||
                    line.opcode == OP_LODSW || line.opcode == OP_AAA || line.opcode == OP_AAS || line.opcode == OP_AAM ||
                    line.opcode == OP_AAD || (line.opcode == OP_XCHG && Tokens::toUpper(Tokens::trim(line.operand2)).find('A') == 0) ||
                    line.opcode == OP_INT)
                {
                    return -1;
                }
                current = previous(current);
                steps = steps + 1;
            }
            return -1;
        }

        bool setsRegister(int index, const char *registerName) const
        {
            return Tokens::toUpper(Tokens::trim(code[index].operand1)) == registerName;
        }

        // Instructions that only prepare an INT 21h call (AH, DX, DL).
        bool isSetup(int index) const
        {
            const CodeSegment &line = code[index];
            if (line.opcode == OP_MOV && (setsRegister(index, "AH") || setsRegister(index, "DL")))
            {
                int value = 0;
                return immediateValue(operand(index, 1), value);
            }
            if (line.opcode == OP_MOV && setsRegister(index, "AX"))
            {
                int value = 0;
                return immediateValue(operand(index, 1), value) && ((value >> 8) & 0xFF) == 0x4C;
            }
            if (line.opcode == OP_MOV && setsRegister(index, "DX"))
            {
                return startsWithWord(Tokens::toUpper(Tokens::trim(operand(index, 1))), "OFFSET");
            }
            if (line.opcode == OP_LEA && setsRegister(index, "DX"))
            {
                return true;
            }
            return false;
        }

        Kind kindOf(int index) const
        {
            const CodeSegment &line = code[index];
            if (line.opcode == OP_JMP)
            {
                return KIND_JUMP;
            }
            if (isConditional(line.opcode))
            {
                return KIND_DECISION;
            }
            if (line.opcode == OP_CALL)
            {
                return KIND_CALL;
            }
            if (line.opcode == OP_RET)
            {
                return KIND_RETURN;
            }
            if (line.opcode == OP_HLT)
            {
                return KIND_END;
            }
            if (line.opcode == OP_INT)
            {
                int number = interruptNumber(index);
                if (number == 0x20)
                {
                    return KIND_END;
                }
                if (number == 0x21)
                {
                    int ah = knownAh(index);
                    return (ah == 0x4C || ah == 0x00) ? KIND_END : KIND_IO;
                }
            }
            return KIND_PROCESS;
        }

        /* ---------- pseudocode ---------- */

        std::string assign(const std::string &target, const std::string &value) const
        {
            return target + " " + symbols.assign + " " + value;
        }

        std::vector<std::string> pseudo(int index) const
        {
            std::vector<std::string> lines;
            std::string mnemonic;
            std::vector<std::string> ops;
            split(index, mnemonic, ops);
            std::string a = ops.size() > 0 ? format(ops[0]) : "";
            std::string b = ops.size() > 1 ? format(ops[1]) : "";
            const CodeSegment &line = code[index];
            std::string prefix = line.prefix;
            const std::string minus = symbols.minus;
            switch (line.opcode)
            {
            case OP_MOV:
                lines.push_back(assign(a, b));
                break;
            case OP_LEA:
                lines.push_back(assign(a, "indirizzo di " + b));
                break;
            case OP_XCHG:
                lines.push_back(a + " " + symbols.swap + " " + b);
                break;
            case OP_ADD:
                lines.push_back(assign(a, a + " + " + b));
                break;
            case OP_ADC:
                lines.push_back(assign(a, a + " + " + b + " + CF"));
                break;
            case OP_SUB:
                lines.push_back(assign(a, a + " " + minus + " " + b));
                break;
            case OP_SBB:
                lines.push_back(assign(a, a + " " + minus + " " + b + " " + minus + " CF"));
                break;
            case OP_INC:
                lines.push_back(assign(a, a + " + 1"));
                break;
            case OP_DEC:
                lines.push_back(assign(a, a + " " + minus + " 1"));
                break;
            case OP_NEG:
                lines.push_back(assign(a, minus + a));
                break;
            case OP_MUL:
            case OP_IMUL:
                lines.push_back(width(ops.empty() ? "" : ops[0]) == 1 ? assign("AX", std::string("AL ") + symbols.times + " " + a)
                                                                     : assign("DX:AX", std::string("AX ") + symbols.times + " " + a));
                if (line.opcode == OP_IMUL)
                {
                    lines.back() += " (con segno)";
                }
                break;
            case OP_DIV:
            case OP_IDIV:
                if (width(ops.empty() ? "" : ops[0]) == 1)
                {
                    lines.push_back(assign("AL", std::string("AX ") + symbols.divide + " " + a));
                    lines.push_back(assign("AH", "resto"));
                }
                else
                {
                    lines.push_back(assign("AX", std::string("DX:AX ") + symbols.divide + " " + a));
                    lines.push_back(assign("DX", "resto"));
                }
                if (line.opcode == OP_IDIV)
                {
                    lines[0] += " (con segno)";
                }
                break;
            case OP_AND:
                lines.push_back(assign(a, a + " AND " + b));
                break;
            case OP_OR:
                lines.push_back(assign(a, a + " OR " + b));
                break;
            case OP_XOR:
                lines.push_back(sameOperand(ops.size() > 0 ? ops[0] : "", ops.size() > 1 ? ops[1] : "?") ? assign(a, "0")
                                                                                                       : assign(a, a + " XOR " + b));
                break;
            case OP_NOT:
                lines.push_back(assign(a, "NOT " + a));
                break;
            case OP_CMP:
                lines.push_back("Confronta " + a + " con " + b);
                break;
            case OP_TEST:
                lines.push_back("Controlla i bit di " + a + " con " + b);
                break;
            case OP_SHL:
                lines.push_back(assign(a, a + " << " + b));
                break;
            case OP_SHR:
                lines.push_back(assign(a, a + " >> " + b));
                break;
            case OP_SAR:
                lines.push_back(assign(a, a + " >> " + b + " (con segno)"));
                break;
            case OP_ROL:
                lines.push_back("Ruota " + a + " a sinistra di " + b);
                break;
            case OP_ROR:
                lines.push_back("Ruota " + a + " a destra di " + b);
                break;
            case OP_RCL:
                lines.push_back("Ruota " + a + " a sinistra con CF di " + b);
                break;
            case OP_RCR:
                lines.push_back("Ruota " + a + " a destra con CF di " + b);
                break;
            case OP_PUSH:
                lines.push_back("Salva " + a + " nello stack");
                break;
            case OP_POP:
                lines.push_back(assign(a, "valore in cima allo stack"));
                break;
            case OP_PUSHF:
                lines.push_back("Salva i flag nello stack");
                break;
            case OP_POPF:
                lines.push_back(assign("flag", "valore in cima allo stack"));
                break;
            case OP_LAHF:
                lines.push_back(assign("AH", "flag"));
                break;
            case OP_SAHF:
                lines.push_back(assign("flag", "AH"));
                break;
            case OP_CBW:
                lines.push_back(assign("AX", "AL con il segno esteso"));
                break;
            case OP_CWD:
                lines.push_back(assign("DX:AX", "AX con il segno esteso"));
                break;
            case OP_CLC:
                lines.push_back(assign("CF", "0"));
                break;
            case OP_STC:
                lines.push_back(assign("CF", "1"));
                break;
            case OP_CMC:
                lines.push_back(assign("CF", "NOT CF"));
                break;
            case OP_CLD:
                lines.push_back(assign("DF", "0"));
                break;
            case OP_STD:
                lines.push_back(assign("DF", "1"));
                break;
            case OP_CLI:
                lines.push_back(assign("IF", "0"));
                break;
            case OP_STI:
                lines.push_back(assign("IF", "1"));
                break;
            case OP_NOP:
                lines.push_back("Nessuna operazione");
                break;
            case OP_XLAT:
                lines.push_back(assign("AL", "[BX + AL]"));
                break;
            case OP_MOVSB:
            case OP_MOVSW:
                lines.push_back(prefix.empty() ? std::string("Copia [SI] in [DI]") : std::string("Copia CX elementi da [SI] a [DI]"));
                break;
            case OP_LODSB:
                lines.push_back(assign("AL", "[SI], SI avanza"));
                break;
            case OP_LODSW:
                lines.push_back(assign("AX", "[SI], SI avanza"));
                break;
            case OP_STOSB:
                lines.push_back(prefix.empty() ? assign("[DI]", "AL, DI avanza") : std::string("Riempi CX byte da [DI] con AL"));
                break;
            case OP_STOSW:
                lines.push_back(prefix.empty() ? assign("[DI]", "AX, DI avanza") : std::string("Riempi CX word da [DI] con AX"));
                break;
            case OP_CMPSB:
            case OP_CMPSW:
                lines.push_back(prefix.empty() ? std::string("Confronta [SI] con [DI]")
                                               : (prefix == "REPE" ? std::string("Confronta [SI] e [DI] finché sono uguali")
                                                                   : std::string("Confronta [SI] e [DI] finché sono diversi")));
                break;
            case OP_SCASB:
            case OP_SCASW:
                lines.push_back(prefix.empty() ? std::string("Confronta ") + (line.opcode == OP_SCASB ? "AL" : "AX") + " con [DI]"
                                               : (prefix == "REPNE" ? std::string("Cerca ") + (line.opcode == OP_SCASB ? "AL" : "AX") + " da [DI]"
                                                                    : std::string("Salta gli elementi uguali a ") + (line.opcode == OP_SCASB ? "AL" : "AX")));
                break;
            case OP_AAA:
                lines.push_back("Correggi AL dopo una somma BCD");
                break;
            case OP_AAS:
                lines.push_back("Correggi AL dopo una sottrazione BCD");
                break;
            case OP_AAM:
                lines.push_back(assign("AH", std::string("AL ") + symbols.divide + " 10") + ", " + assign("AL", "resto"));
                break;
            case OP_AAD:
                lines.push_back(assign("AL", std::string("AH ") + symbols.times + " 10 + AL") + ", " + assign("AH", "0"));
                break;
            case OP_DAA:
                lines.push_back("Correggi AL dopo una somma BCD compattata");
                break;
            case OP_DAS:
                lines.push_back("Correggi AL dopo una sottrazione BCD compattata");
                break;
            case OP_INT:
                lines.push_back("Interrupt " + a);
                break;
            default:
                lines.push_back(text(index));
                break;
            }
            return lines;
        }

        std::string sign(OpCode opcode) const
        {
            if (opcode == OP_JG || opcode == OP_JGE || opcode == OP_JL || opcode == OP_JLE)
            {
                return "(con segno)";
            }
            if (opcode == OP_JA || opcode == OP_JAE || opcode == OP_JB || opcode == OP_JBE || opcode == OP_JC || opcode == OP_JNC)
            {
                return "(senza segno)";
            }
            return "";
        }

        // Question shown in a decision diamond.
        std::vector<std::string> condition(int jump, int compare) const
        {
            OpCode opcode = code[jump].opcode;
            std::vector<std::string> lines;
            const std::string ne = symbols.notEqual;
            if (opcode == OP_LOOP)
            {
                lines.push_back("CX " + ne + " 0 ?");
                return lines;
            }
            if (opcode == OP_LOOPE)
            {
                lines.push_back("CX " + ne + " 0 e ZF = 1 ?");
                return lines;
            }
            if (opcode == OP_LOOPNE)
            {
                lines.push_back("CX " + ne + " 0 e ZF = 0 ?");
                return lines;
            }
            if (opcode == OP_JCXZ)
            {
                lines.push_back("CX = 0 ?");
                return lines;
            }
            if (compare >= 0 && code[compare].opcode == OP_CMP)
            {
                std::string a = format(operand(compare, 0));
                std::string b = format(operand(compare, 1));
                std::string relation;
                switch (opcode)
                {
                case OP_JE: case OP_JZ: relation = "="; break;
                case OP_JNE: case OP_JNZ: relation = ne; break;
                case OP_JG: case OP_JA: relation = ">"; break;
                case OP_JGE: case OP_JAE: case OP_JNC: relation = symbols.greaterEqual; break;
                case OP_JL: case OP_JB: case OP_JC: relation = "<"; break;
                case OP_JLE: case OP_JBE: relation = symbols.lessEqual; break;
                default: break;
                }
                if (relation.empty() == false)
                {
                    lines.push_back(a + " " + relation + " " + b + " ?");
                    if (sign(opcode).empty() == false)
                    {
                        lines.push_back(sign(opcode));
                    }
                    return lines;
                }
                if (opcode == OP_JS || opcode == OP_JNS)
                {
                    lines.push_back(a + " " + symbols.minus + " " + b + (opcode == OP_JS ? " < 0 ?" : std::string(" ") + symbols.greaterEqual + " 0 ?"));
                    return lines;
                }
            }
            if (compare >= 0 && code[compare].opcode == OP_TEST)
            {
                std::string a = format(operand(compare, 0));
                std::string b = format(operand(compare, 1));
                std::string value = sameOperand(operand(compare, 0), operand(compare, 1)) ? a : a + " AND " + b;
                if (opcode == OP_JE || opcode == OP_JZ)
                {
                    lines.push_back(value + " = 0 ?");
                    return lines;
                }
                if (opcode == OP_JNE || opcode == OP_JNZ)
                {
                    lines.push_back(value + " " + ne + " 0 ?");
                    return lines;
                }
                if (opcode == OP_JS)
                {
                    lines.push_back(value + " < 0 ?");
                    return lines;
                }
                if (opcode == OP_JNS)
                {
                    lines.push_back(value + " " + symbols.greaterEqual + " 0 ?");
                    return lines;
                }
            }
            if (compare >= 0)
            {
                // flags come from an arithmetic or logic result
                std::string result = format(operand(compare, 0));
                switch (opcode)
                {
                case OP_JE: case OP_JZ: lines.push_back(result + " = 0 ?"); return lines;
                case OP_JNE: case OP_JNZ: lines.push_back(result + " " + ne + " 0 ?"); return lines;
                case OP_JS: lines.push_back(result + " < 0 ?"); return lines;
                case OP_JNS: lines.push_back(result + " " + symbols.greaterEqual + " 0 ?"); return lines;
                case OP_JC: case OP_JB: lines.push_back("riporto (CF = 1) ?"); return lines;
                case OP_JNC: case OP_JAE: lines.push_back("nessun riporto (CF = 0) ?"); return lines;
                case OP_JO: lines.push_back("overflow (OF = 1) ?"); return lines;
                case OP_JNO: lines.push_back("nessun overflow (OF = 0) ?"); return lines;
                default: break;
                }
            }
            switch (opcode)
            {
            case OP_JE: case OP_JZ: lines.push_back("ZF = 1 ?"); break;
            case OP_JNE: case OP_JNZ: lines.push_back("ZF = 0 ?"); break;
            case OP_JC: case OP_JB: lines.push_back("CF = 1 ?"); break;
            case OP_JNC: case OP_JAE: lines.push_back("CF = 0 ?"); break;
            case OP_JS: lines.push_back("SF = 1 ?"); break;
            case OP_JNS: lines.push_back("SF = 0 ?"); break;
            case OP_JO: lines.push_back("OF = 1 ?"); break;
            case OP_JNO: lines.push_back("OF = 0 ?"); break;
            case OP_JP: lines.push_back("PF = 1 ?"); break;
            case OP_JNP: lines.push_back("PF = 0 ?"); break;
            case OP_JG: lines.push_back("maggiore ?"); break;
            case OP_JGE: lines.push_back("maggiore o uguale ?"); break;
            case OP_JL: lines.push_back("minore ?"); break;
            case OP_JLE: lines.push_back("minore o uguale ?"); break;
            case OP_JA: lines.push_back("sopra ?"); break;
            case OP_JBE: lines.push_back("sotto o uguale ?"); break;
            default: lines.push_back(text(jump)); break;
            }
            if (sign(opcode).empty() == false)
            {
                lines.push_back(sign(opcode));
            }
            return lines;
        }

        bool setsFlagsOn(int index) const
        {
            OpCode opcode = code[index].opcode;
            return opcode == OP_ADD || opcode == OP_ADC || opcode == OP_SUB || opcode == OP_SBB || opcode == OP_INC ||
                   opcode == OP_DEC || opcode == OP_NEG || opcode == OP_AND || opcode == OP_OR || opcode == OP_XOR ||
                   opcode == OP_SHL || opcode == OP_SHR || opcode == OP_SAR;
        }

        std::vector<std::string> ioText(int interrupt, const std::vector<int> &setup) const
        {
            int ah = knownAh(interrupt);
            std::string dx;
            std::string dl;
            for (size_t index = 0; index < setup.size(); index = index + 1)
            {
                int line = setup[index];
                std::string source = operand(line, 1);
                if (setsRegister(line, "DX"))
                {
                    dx = code[line].opcode == OP_LEA ? Tokens::trim(source) : Tokens::trim(source.substr(source.find_first_of(" \t") + 1));
                }
                if (setsRegister(line, "DL"))
                {
                    dl = Tokens::trim(source);
                }
            }
            std::vector<std::string> lines;
            if (ah == 0x09)
            {
                std::string message = dx.empty() ? "" : stringOf(dx);
                lines.push_back(message.empty() == false ? "Scrivi " + quoted(message)
                                                         : (dx.empty() ? std::string("Scrivi la stringa in DS:DX") : "Scrivi la stringa " + dx));
            }
            else if (ah == 0x02 || (ah == 0x06 && dl.empty() == false && Tokens::toUpper(dl) != "0FFH" && Tokens::toUpper(dl) != "255"))
            {
                if (dl.size() == 3 && (dl[0] == '\'' || dl[0] == '"'))
                {
                    lines.push_back("Scrivi " + quoted(dl.substr(1, 1)));
                }
                else if (dl.empty() == false)
                {
                    int value = -1;
                    immediateValue(dl, value);
                    if (value == 13)
                    {
                        lines.push_back("Torna a inizio riga (13)");
                    }
                    else if (value == 10)
                    {
                        lines.push_back("Vai a capo (10)");
                    }
                    else
                    {
                        lines.push_back("Scrivi il carattere " + format(dl));
                    }
                }
                else
                {
                    lines.push_back("Scrivi il carattere in DL");
                }
            }
            else if (ah == 0x06)
            {
                lines.push_back("Leggi un tasto in AL, se premuto");
            }
            else if (ah == 0x01)
            {
                lines.push_back("Leggi un tasto in AL");
            }
            else if (ah == 0x07 || ah == 0x08)
            {
                lines.push_back("Leggi un tasto in AL");
                lines.push_back("(senza mostrarlo)");
            }
            else if (ah == 0x0A)
            {
                lines.push_back(dx.empty() ? std::string("Leggi una riga in DS:DX") : "Leggi una riga in " + dx);
            }
            else
            {
                lines.push_back("Servizio DOS (INT 21h)");
            }
            return lines;
        }

        /* ---------- graph ---------- */

        struct Pending
        {
            Node node;
            Kind kind;
            int exit;           // instruction that decides where the flow goes next
        };

        void addInstruction(Node &node, int index) const
        {
            node.instructions.push_back(index);
            int line = code[index].lineNumber;
            if (node.firstLine == 0 || line < node.firstLine)
            {
                node.firstLine = line;
            }
            if (line > node.lastLine)
            {
                node.lastLine = line;
            }
            if (index < node.order)
            {
                node.order = index;
            }
        }

        Node emptyNode(Shape shape, int order) const
        {
            Node node;
            node.shape = shape;
            node.firstLine = 0;
            node.lastLine = 0;
            node.order = order;
            node.x = 0;
            node.y = 0;
            node.width = 0;
            node.height = 0;
            return node;
        }

        void successors(int index, std::vector<int> &out, std::set<int> &calls) const
        {
            const CodeSegment &line = code[index];
            Kind kind = kindOf(index);
            if (kind == KIND_END || kind == KIND_RETURN)
            {
                return;
            }
            if (kind == KIND_JUMP)
            {
                int target = labelTarget(line.operand1);
                if (target >= 0)
                {
                    out.push_back(target);
                }
                return;
            }
            if (kind == KIND_DECISION)
            {
                int target = labelTarget(line.operand1);
                if (target >= 0)
                {
                    out.push_back(target);
                }
            }
            if (kind == KIND_CALL)
            {
                int target = labelTarget(line.operand1);
                if (target >= 0 && target < (int)code.size())
                {
                    calls.insert(target);
                }
            }
            out.push_back(next(index));
        }

        Chart chart(int start, const std::string &title, bool procedure, std::set<int> &calls)
        {
            Chart result;
            result.title = title;
            result.x = 0;
            result.y = 0;
            result.width = 0;
            result.height = 0;

            // reachable instructions
            std::set<int> reachable;
            std::vector<int> queue(1, start);
            bool fallsOff = false;
            while (queue.empty() == false)
            {
                int index = queue.back();
                queue.pop_back();
                if (index >= (int)code.size())
                {
                    fallsOff = true;
                    continue;
                }
                if (index < 0 || reachable.count(index) != 0)
                {
                    continue;
                }
                reachable.insert(index);
                std::vector<int> out;
                successors(index, out, calls);
                for (size_t position = 0; position < out.size(); position = position + 1)
                {
                    queue.push_back(out[position]);
                }
            }

            targets.insert(start);

            // instructions folded into the next node (CMP before a jump, INT 21h setup)
            std::map<int, int> foldedInto;
            for (std::set<int>::const_iterator it = reachable.begin(); it != reachable.end(); ++it)
            {
                int index = *it;
                Kind kind = kindOf(index);
                if (kind == KIND_DECISION && usesFlagsOnly(code[index].opcode))
                {
                    int before = previous(index);
                    if (before >= 0 && (code[before].opcode == OP_CMP || code[before].opcode == OP_TEST) && reachable.count(before) != 0)
                    {
                        foldedInto[before] = index;
                    }
                }
                if ((kind == KIND_IO || kind == KIND_END) && code[index].opcode == OP_INT)
                {
                    int current = index;
                    std::set<std::string> registers;
                    while (true)
                    {
                        int before = previous(current);
                        if (before < 0 || reachable.count(before) == 0 || isSetup(before) == false || foldedInto.count(before) != 0)
                        {
                            break;
                        }
                        std::string target = Tokens::toUpper(Tokens::trim(code[before].operand1));
                        if (target == "AX")
                        {
                            target = "AH";
                        }
                        if (target == "DL")
                        {
                            target = "DX";
                        }
                        if (registers.count(target) != 0)
                        {
                            break;
                        }
                        registers.insert(target);
                        foldedInto[before] = index;
                        current = before;
                    }
                }
            }

            // build the nodes in program order
            std::vector<Pending> pending;
            Pending start_;
            start_.node = emptyNode(SHAPE_TERMINAL, -1);
            start_.node.pseudo.push_back(title);
            start_.node.code.push_back(title);
            start_.kind = KIND_PROCESS;
            start_.exit = -1;
            pending.push_back(start_);
            std::map<int, int> nodeOf;
            int openProcess = -1;
            int lastIndex = -1;

            for (std::set<int>::const_iterator it = reachable.begin(); it != reachable.end(); ++it)
            {
                int index = *it;
                Kind kind = kindOf(index);
                bool continues = (lastIndex >= 0 && next(lastIndex) == index && targets.count(index) == 0);
                lastIndex = index;
                if (foldedInto.count(index) != 0)
                {
                    openProcess = -1;
                    continue;
                }
                if (kind == KIND_JUMP)
                {
                    if (openProcess >= 0 && continues)
                    {
                        nodeOf[index] = openProcess;
                        pending[openProcess].exit = index;
                        addInstruction(pending[openProcess].node, index);
                        pending[openProcess].node.code.push_back(text(index));
                        openProcess = -1;
                        continue;
                    }
                    openProcess = -1;
                    continue;
                }
                if (kind == KIND_PROCESS)
                {
                    bool merge = openProcess >= 0 && continues && (int)pending[openProcess].node.pseudo.size() < MAX_PROCESS_LINES;
                    std::vector<std::string> lines = pseudo(index);
                    // MOV AX, @data / MOV DS, AX reads better as one step
                    if (code[index].opcode == OP_MOV && setsRegister(index, "DS") && merge &&
                        Tokens::toUpper(pending[openProcess].node.code.back()).find("@DATA") != std::string::npos)
                    {
                        pending[openProcess].node.pseudo.back() = "Prepara DS per i dati";
                        pending[openProcess].node.code.push_back(text(index));
                        addInstruction(pending[openProcess].node, index);
                        pending[openProcess].exit = index;
                        nodeOf[index] = openProcess;
                        continue;
                    }
                    if (merge == false)
                    {
                        Pending item;
                        item.node = emptyNode(SHAPE_PROCESS, index);
                        item.kind = KIND_PROCESS;
                        item.exit = index;
                        pending.push_back(item);
                        openProcess = (int)pending.size() - 1;
                    }
                    Node &node = pending[openProcess].node;
                    node.pseudo.insert(node.pseudo.end(), lines.begin(), lines.end());
                    node.code.push_back(text(index));
                    addInstruction(node, index);
                    pending[openProcess].exit = index;
                    nodeOf[index] = openProcess;
                    continue;
                }
                int decrementNode = -1;
                if (kind == KIND_DECISION && (code[index].opcode == OP_LOOP || code[index].opcode == OP_LOOPE || code[index].opcode == OP_LOOPNE) &&
                    options.pseudocode)
                {
                    std::string decrement = assign("CX", std::string("CX ") + symbols.minus + " 1");
                    if (openProcess >= 0 && continues && (int)pending[openProcess].node.pseudo.size() < MAX_PROCESS_LINES)
                    {
                        pending[openProcess].node.pseudo.push_back(decrement);
                    }
                    else
                    {
                        Pending item;
                        item.node = emptyNode(SHAPE_PROCESS, index);
                        item.node.pseudo.push_back(decrement);
                        item.node.firstLine = code[index].lineNumber;
                        item.node.lastLine = code[index].lineNumber;
                        item.kind = KIND_PROCESS;
                        item.exit = -3;    // flows into the decision that follows
                        pending.push_back(item);
                        decrementNode = (int)pending.size() - 1;
                    }
                }
                openProcess = -1;
                Pending item;
                item.kind = kind;
                item.exit = index;
                Shape shape = SHAPE_PROCESS;
                if (kind == KIND_DECISION)
                {
                    shape = SHAPE_DECISION;
                }
                else if (kind == KIND_IO)
                {
                    shape = SHAPE_IO;
                }
                else if (kind == KIND_CALL)
                {
                    shape = SHAPE_CALL;
                }
                else
                {
                    shape = SHAPE_TERMINAL;
                }
                item.node = emptyNode(shape, index);
                std::vector<int> folded;
                for (std::map<int, int>::const_iterator f = foldedInto.begin(); f != foldedInto.end(); ++f)
                {
                    if (f->second == index)
                    {
                        folded.push_back(f->first);
                    }
                }
                for (size_t position = 0; position < folded.size(); position = position + 1)
                {
                    addInstruction(item.node, folded[position]);
                    if (kind != KIND_END)
                    {
                        item.node.code.push_back(text(folded[position]));
                    }
                }
                addInstruction(item.node, index);
                if (kind == KIND_DECISION)
                {
                    int compare = folded.empty() ? -1 : folded.back();
                    if (compare < 0 && usesFlagsOnly(code[index].opcode))
                    {
                        int before = previous(index);
                        if (before >= 0 && setsFlagsOn(before))
                        {
                            compare = before;
                        }
                    }
                    item.node.pseudo = condition(index, compare);
                    item.node.code.push_back(text(index));
                }
                else if (kind == KIND_IO)
                {
                    item.node.pseudo = ioText(index, folded);
                    item.node.code.push_back(text(index));
                }
                else if (kind == KIND_CALL)
                {
                    std::string name = Tokens::trim(code[index].operand1);
                    int target = labelTarget(name);
                    std::map<std::string, int>::const_iterator found = labels.find(Tokens::toUpper(name));
                    if (target >= 0 && found != labels.end())
                    {
                        name = code[found->second].labelName;
                    }
                    item.node.pseudo.push_back(name);
                    item.node.code.push_back(text(index));
                }
                else if (kind == KIND_RETURN)
                {
                    item.node.pseudo.push_back("Ritorno");
                    item.node.code.push_back("Ritorno");
                }
                else
                {
                    item.node.pseudo.push_back("Fine");
                    item.node.code.push_back("Fine");
                }
                pending.push_back(item);
                nodeOf[index] = decrementNode >= 0 ? decrementNode : (int)pending.size() - 1;
                for (size_t position = 0; position < folded.size(); position = position + 1)
                {
                    nodeOf[folded[position]] = (int)pending.size() - 1;
                }
            }

            int endOfCode = -1;
            if (fallsOff)
            {
                Pending item;
                item.node = emptyNode(SHAPE_TERMINAL, (int)code.size());
                item.node.pseudo.push_back(procedure ? "Fine del codice (manca RET)" : "Fine del codice (manca 4Ch)");
                item.node.code = item.node.pseudo;
                item.kind = KIND_END;
                item.exit = -1;
                pending.push_back(item);
                endOfCode = (int)pending.size() - 1;
            }

            // the "jump loop" node, for "fine: jmp fine"
            int loopNode = -1;

            // order by position in the program
            std::vector<int> order(pending.size());
            for (size_t index = 0; index < pending.size(); index = index + 1)
            {
                order[index] = (int)index;
            }
            std::stable_sort(order.begin(), order.end(), [&pending](int first, int second) {
                return pending[first].node.order < pending[second].node.order;
            });
            std::vector<int> position(pending.size());
            for (size_t index = 0; index < order.size(); index = index + 1)
            {
                position[order[index]] = (int)index;
                result.nodes.push_back(pending[order[index]].node);
            }

            std::map<int, int> nodeAt;    // instruction -> final node index
            for (std::map<int, int>::const_iterator it = nodeOf.begin(); it != nodeOf.end(); ++it)
            {
                nodeAt[it->first] = position[it->second];
            }
            Builder &self = *this;
            auto destination = [&](int instruction) -> int {
                if (instruction >= (int)self.code.size())
                {
                    return endOfCode >= 0 ? position[endOfCode] : -1;
                }
                int resolved = self.resolve(instruction);
                if (resolved == -2)
                {
                    // endless jump loop: a node that points to itself
                    if (loopNode < 0)
                    {
                        Node node = self.emptyNode(SHAPE_PROCESS, instruction);
                        node.pseudo.push_back("Ripete all'infinito");
                        node.code.push_back(self.text(instruction));
                        self.addInstruction(node, instruction);
                        result.nodes.push_back(node);
                        loopNode = (int)result.nodes.size() - 1;
                        Edge edge;
                        edge.from = loopNode;
                        edge.to = loopNode;
                        edge.hasJunction = false;
                        result.edges.push_back(edge);
                    }
                    return loopNode;
                }
                if (resolved >= (int)self.code.size())
                {
                    return endOfCode >= 0 ? position[endOfCode] : -1;
                }
                std::map<int, int>::const_iterator found = nodeAt.find(resolved);
                return found == nodeAt.end() ? -1 : found->second;
            };

            for (size_t index = 0; index < order.size(); index = index + 1)
            {
                const Pending &item = pending[order[index]];
                int from = (int)index;
                std::vector<std::pair<int, std::string> > outs;
                if (order[index] == 0)
                {
                    outs.push_back(std::make_pair(destination(start), std::string()));
                }
                else if (item.exit == -3)
                {
                    outs.push_back(std::make_pair(from + 1, std::string()));
                }
                else if (item.kind == KIND_DECISION)
                {
                    outs.push_back(std::make_pair(destination(next(item.exit)), std::string("no")));
                    outs.push_back(std::make_pair(destination(labelTarget(code[item.exit].operand1)), std::string(options.ascii ? "si" : "s\xC3\xAC")));
                }
                else if (item.kind == KIND_END || item.kind == KIND_RETURN)
                {
                }
                else if (item.exit >= 0 && code[item.exit].opcode == OP_JMP)
                {
                    outs.push_back(std::make_pair(destination(labelTarget(code[item.exit].operand1)), std::string()));
                }
                else if (item.exit >= 0)
                {
                    outs.push_back(std::make_pair(destination(next(item.exit)), std::string()));
                }
                for (size_t out = 0; out < outs.size(); out = out + 1)
                {
                    if (outs[out].first < 0)
                    {
                        continue;
                    }
                    Edge edge;
                    edge.from = from;
                    edge.to = outs[out].first;
                    edge.label = outs[out].second;
                    edge.hasJunction = false;
                    result.edges.push_back(edge);
                }
            }
            return result;
        }
    };

    /* ---------- layout ---------- */

    struct Span
    {
        double low;
        double high;
    };

    void measure(Node &node, const Options &options)
    {
        const std::vector<std::string> &lines = (options.pseudocode || node.code.empty()) ? node.pseudo : node.code;
        int widest = 0;
        for (size_t index = 0; index < lines.size(); index = index + 1)
        {
            widest = std::max(widest, glyphCount(lines[index]));
        }
        double textWidth = widest * options.charWidth;
        double textHeight = lines.size() * options.lineHeight;
        if (node.shape == SHAPE_DECISION)
        {
            double halfHeight = textHeight / 2.0 + 15.0;
            double halfWidth = (textWidth / 2.0 + 8.0) / (1.0 - (textHeight / 2.0) / halfHeight);
            node.width = std::max(2.0 * halfWidth, MIN_WIDTH);
            node.height = 2.0 * halfHeight;
        }
        else if (node.shape == SHAPE_TERMINAL)
        {
            node.height = textHeight + 2.0 * PAD_Y;
            node.width = std::max(textWidth + 2.0 * PAD_X + node.height * 0.6, 96.0);
        }
        else if (node.shape == SHAPE_IO)
        {
            node.height = textHeight + 2.0 * PAD_Y;
            node.width = std::max(textWidth + 2.0 * PAD_X + 2.0 * IO_SLANT, MIN_WIDTH);
        }
        else if (node.shape == SHAPE_CALL)
        {
            node.height = textHeight + 2.0 * PAD_Y;
            node.width = std::max(textWidth + 2.0 * PAD_X + 16.0, MIN_WIDTH);
        }
        else
        {
            node.height = textHeight + 2.0 * PAD_Y;
            node.width = std::max(textWidth + 2.0 * PAD_X, MIN_WIDTH);
        }
    }

    bool overlaps(const std::vector<Span> &spans, const Span &span)
    {
        for (size_t index = 0; index < spans.size(); index = index + 1)
        {
            if (span.low < spans[index].high + 8.0 && spans[index].low < span.high + 8.0)
            {
                return true;
            }
        }
        return false;
    }

    void layoutChart(Chart &chart, const Options &options, bool showTitle)
    {
        double top = showTitle ? TITLE_HEIGHT : 0.0;
        double widest = 0;
        for (size_t index = 0; index < chart.nodes.size(); index = index + 1)
        {
            measure(chart.nodes[index], options);
            widest = std::max(widest, chart.nodes[index].width);
        }
        double y = top;
        for (size_t index = 0; index < chart.nodes.size(); index = index + 1)
        {
            chart.nodes[index].y = y;
            y += chart.nodes[index].height + GAP_Y;
        }
        chart.height = y - GAP_Y;

        // which edges need a side lane, and their vertical extent
        struct Routed
        {
            int edge;
            bool left;
            double exitY;
            double entryY;
            int lane;
        };
        std::vector<Routed> routed;
        std::vector<int> incoming(chart.nodes.size(), 0);
        std::vector<bool> straightUsed(chart.nodes.size(), false);
        std::vector<bool> sideUsed(chart.nodes.size(), false);
        std::vector<bool> sideExits(chart.edges.size(), false);
        for (size_t index = 0; index < chart.edges.size(); index = index + 1)
        {
            const Edge &edge = chart.edges[index];
            incoming[edge.to] = incoming[edge.to] + 1;
            // the branch that reaches the next block goes straight down
            if (edge.to == edge.from + 1 && straightUsed[edge.from] == false)
            {
                straightUsed[edge.from] = true;
                continue;
            }
            const Node &from = chart.nodes[edge.from];
            const Node &to = chart.nodes[edge.to];
            Routed item;
            item.edge = (int)index;
            item.left = edge.to <= edge.from;
            bool sideExit = from.shape == SHAPE_DECISION && sideUsed[edge.from] == false;
            if (sideExit)
            {
                sideUsed[edge.from] = true;
            }
            sideExits[index] = sideExit;
            item.exitY = sideExit ? from.y + from.height / 2.0 : from.y + from.height + 9.0;
            item.entryY = to.y - 11.0;
            item.lane = 0;
            routed.push_back(item);
        }
        std::vector<int> byLength(routed.size());
        for (size_t index = 0; index < routed.size(); index = index + 1)
        {
            byLength[index] = (int)index;
        }
        std::sort(byLength.begin(), byLength.end(), [&routed](int first, int second) {
            return std::abs(routed[first].exitY - routed[first].entryY) < std::abs(routed[second].exitY - routed[second].entryY);
        });
        std::vector<std::vector<Span> > leftLanes;
        std::vector<std::vector<Span> > rightLanes;
        for (size_t order = 0; order < byLength.size(); order = order + 1)
        {
            Routed &item = routed[byLength[order]];
            Span span = {std::min(item.exitY, item.entryY), std::max(item.exitY, item.entryY)};
            std::vector<std::vector<Span> > &lanes = item.left ? leftLanes : rightLanes;
            size_t lane = 0;
            while (lane < lanes.size() && overlaps(lanes[lane], span))
            {
                lane = lane + 1;
            }
            if (lane == lanes.size())
            {
                lanes.push_back(std::vector<Span>());
            }
            lanes[lane].push_back(span);
            item.lane = (int)lane;
        }

        double leftWidth = leftLanes.empty() ? 8.0 : LANE_MARGIN + (leftLanes.size() - 1) * LANE_GAP + 10.0;
        double rightWidth = rightLanes.empty() ? 8.0 : LANE_MARGIN + (rightLanes.size() - 1) * LANE_GAP + 22.0;
        double center = leftWidth + widest / 2.0;
        chart.width = leftWidth + widest + rightWidth;
        if (showTitle)
        {
            double titleWidth = glyphCount(chart.title) * options.charWidth * 1.1;
            if (titleWidth > chart.width)
            {
                center += (titleWidth - chart.width) / 2.0;
                chart.width = titleWidth;
            }
        }
        for (size_t index = 0; index < chart.nodes.size(); index = index + 1)
        {
            chart.nodes[index].x = center - chart.nodes[index].width / 2.0;
        }

        for (size_t index = 0; index < chart.edges.size(); index = index + 1)
        {
            Edge &edge = chart.edges[index];
            const Node &from = chart.nodes[edge.from];
            const Node &to = chart.nodes[edge.to];
            double fromBottom = from.y + from.height;
            Point start = {center, fromBottom};
            edge.points.clear();
            edge.points.push_back(start);
            edge.points.push_back(Point{center, to.y});
            edge.labelPosition = Point{center + 8.0, fromBottom + 14.0};
            if (incoming[edge.to] > 1)
            {
                edge.hasJunction = true;
                edge.junction = Point{center, to.y - 11.0};
            }
        }
        for (size_t index = 0; index < routed.size(); index = index + 1)
        {
            const Routed &item = routed[index];
            Edge &edge = chart.edges[item.edge];
            const Node &from = chart.nodes[edge.from];
            const Node &to = chart.nodes[edge.to];
            double laneX = item.left ? center - widest / 2.0 - LANE_MARGIN - item.lane * LANE_GAP
                                     : center + widest / 2.0 + LANE_MARGIN + item.lane * LANE_GAP;
            edge.points.clear();
            if (sideExits[item.edge])
            {
                double vertexX = item.left ? from.x : from.x + from.width;
                edge.points.push_back(Point{vertexX, item.exitY});
                edge.labelPosition = Point{item.left ? vertexX - 6.0 : vertexX + 6.0, item.exitY - 7.0};
            }
            else
            {
                edge.points.push_back(Point{center, from.y + from.height});
                edge.points.push_back(Point{center, item.exitY});
                edge.labelPosition = Point{center + 8.0, item.exitY + 12.0};
            }
            edge.points.push_back(Point{laneX, item.exitY});
            edge.points.push_back(Point{laneX, item.entryY});
            edge.points.push_back(Point{center, item.entryY});
            edge.points.push_back(Point{center, to.y});
            edge.hasJunction = incoming[edge.to] > 1;
            edge.junction = Point{center, item.entryY};
        }
    }

    /* ---------- SVG ---------- */

    std::string escape(const std::string &text)
    {
        std::string result;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            char character = text[index];
            if (character == '&')
            {
                result += "&amp;";
            }
            else if (character == '<')
            {
                result += "&lt;";
            }
            else if (character == '>')
            {
                result += "&gt;";
            }
            else if (character == '"')
            {
                result += "&quot;";
            }
            else
            {
                result += character;
            }
        }
        return result;
    }

    std::string number(double value)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.1f", value);
        std::string text = buffer;
        if (text.size() > 2 && text.compare(text.size() - 2, 2, ".0") == 0)
        {
            text = text.substr(0, text.size() - 2);
        }
        return text;
    }

    const char *shapeClass(Shape shape)
    {
        switch (shape)
        {
        case SHAPE_TERMINAL: return "fc-terminal";
        case SHAPE_DECISION: return "fc-decision";
        case SHAPE_IO: return "fc-io";
        case SHAPE_CALL: return "fc-call";
        default: return "fc-process";
        }
    }

    std::string style(const std::string &theme)
    {
        bool dark = (theme == "dark");
        std::string background = dark ? "#0F1520" : "#FFFFFF";
        std::string ink = dark ? "#E4EBF3" : "#101828";
        std::string line = dark ? "#8D9BB0" : "#475467";
        std::string css = ".fc-bg{fill:" + background + "}";
        css += ".fc-shape{stroke-width:1.5}";
        css += ".fc-process .fc-shape{fill:" + std::string(dark ? "#16202E" : "#FFFFFF") + ";stroke:" + std::string(dark ? "#8D9BB0" : "#344054") + "}";
        css += ".fc-terminal .fc-shape{fill:" + std::string(dark ? "#163252" : "#EAF2FB") + ";stroke:" + std::string(dark ? "#74AAE2" : "#215F9A") + "}";
        css += ".fc-decision .fc-shape{fill:" + std::string(dark ? "#3A2412" : "#FFF4EA") + ";stroke:" + std::string(dark ? "#F0A066" : "#B54708") + "}";
        css += ".fc-io .fc-shape{fill:" + std::string(dark ? "#10321F" : "#ECFDF3") + ";stroke:" + std::string(dark ? "#5FD19A" : "#067647") + "}";
        css += ".fc-call .fc-shape{fill:" + std::string(dark ? "#251E45" : "#F4F3FF") + ";stroke:" + std::string(dark ? "#A99BF5" : "#5925DC") + "}";
        css += ".fc-call .fc-side{stroke:" + std::string(dark ? "#A99BF5" : "#5925DC") + ";stroke-width:1.5}";
        css += ".fc-text{fill:" + ink + ";font-family:'IBM Plex Mono','Plex Mono',ui-monospace,Menlo,Consolas,'DejaVu Sans Mono',monospace;font-size:14px}";
        css += ".fc-edge{fill:none;stroke:" + line + ";stroke-width:1.4}";
        css += ".fc-arrowhead,.fc-dot{fill:" + line + "}";
        css += ".fc-label{fill:" + line + ";font-family:system-ui,-apple-system,'Segoe UI',sans-serif;font-size:12px;font-weight:600}";
        css += ".fc-title{fill:" + ink + ";font-family:system-ui,-apple-system,'Segoe UI',sans-serif;font-size:15px;font-weight:600}";
        return css;
    }
}

Diagram Flowchart::build(const ParseResult &program, const Options &options)
{
    Diagram diagram;
    if (program.errors.empty() == false || program.codeLines.empty())
    {
        return diagram;
    }
    Builder builder(program, options);
    int entry = builder.firstExecutable(0);
    if (program.entryLabel.empty() == false && builder.labelTarget(program.entryLabel) >= 0)
    {
        entry = builder.labelTarget(program.entryLabel);
    }
    if (entry >= (int)program.codeLines.size())
    {
        return diagram;
    }
    std::set<int> calls;
    std::set<int> done;
    diagram.charts.push_back(builder.chart(entry, "Inizio", false, calls));
    std::vector<int> waiting(calls.begin(), calls.end());
    while (waiting.empty() == false && diagram.charts.size() < 24)
    {
        int start = waiting.front();
        waiting.erase(waiting.begin());
        if (done.count(start) != 0 || start == entry)
        {
            continue;
        }
        done.insert(start);
        std::string name = "Procedura";
        for (int index = start; index >= 0; index = index - 1)
        {
            if (program.codeLines[index].isLabel)
            {
                name = program.codeLines[index].labelName;
                break;
            }
            if (index < start && builder.executable(index))
            {
                break;
            }
        }
        std::set<int> more;
        Chart chart = builder.chart(start, name, true, more);
        diagram.charts.push_back(chart);
        for (std::set<int>::const_iterator it = more.begin(); it != more.end(); ++it)
        {
            if (done.count(*it) == 0)
            {
                waiting.push_back(*it);
            }
        }
    }

    bool titles = diagram.charts.size() > 1;
    if (titles)
    {
        diagram.charts[0].title = "Programma principale";
        for (size_t index = 1; index < diagram.charts.size(); index = index + 1)
        {
            diagram.charts[index].title = "Procedura " + diagram.charts[index].title;
        }
    }
    double x = MARGIN;
    double height = 0;
    for (size_t index = 0; index < diagram.charts.size(); index = index + 1)
    {
        Chart &chart = diagram.charts[index];
        layoutChart(chart, options, titles);
        chart.x = x;
        chart.y = MARGIN;
        x += chart.width + CHART_GAP;
        height = std::max(height, chart.height);
    }
    diagram.width = x - CHART_GAP + MARGIN;
    diagram.height = height + 2.0 * MARGIN;
    return diagram;
}

std::string Flowchart::toSvg(const Diagram &diagram, const Options &options, bool standalone, const std::string &theme)
{
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" class=\"fc\" viewBox=\"0 0 " + number(diagram.width) + " " +
                      number(diagram.height) + "\" width=\"" + number(diagram.width) + "\" height=\"" + number(diagram.height) + "\">";
    if (standalone)
    {
        svg += "<style>" + style(theme) + "</style>";
    }
    svg += "<defs><marker id=\"fc-arrow\" viewBox=\"0 0 10 10\" refX=\"10\" refY=\"5\" markerWidth=\"7\" markerHeight=\"7\" orient=\"auto-start-reverse\">"
           "<path class=\"fc-arrowhead\" d=\"M0,0L10,5L0,10z\"/></marker></defs>";
    if (standalone)
    {
        svg += "<rect class=\"fc-bg\" width=\"100%\" height=\"100%\"/>";
    }
    for (size_t chartIndex = 0; chartIndex < diagram.charts.size(); chartIndex = chartIndex + 1)
    {
        const Chart &chart = diagram.charts[chartIndex];
        svg += "<g class=\"fc-chart\" transform=\"translate(" + number(chart.x) + "," + number(chart.y) + ")\">";
        if (diagram.charts.size() > 1)
        {
            svg += "<text class=\"fc-title\" x=\"" + number(chart.width / 2.0) + "\" y=\"16\" text-anchor=\"middle\">" + escape(chart.title) + "</text>";
        }
        for (size_t index = 0; index < chart.edges.size(); index = index + 1)
        {
            const Edge &edge = chart.edges[index];
            if (edge.points.size() < 2)
            {
                continue;
            }
            std::string path = "M" + number(edge.points[0].x) + "," + number(edge.points[0].y);
            for (size_t point = 1; point < edge.points.size(); point = point + 1)
            {
                path += "L" + number(edge.points[point].x) + "," + number(edge.points[point].y);
            }
            svg += "<path class=\"fc-edge\" d=\"" + path + "\" marker-end=\"url(#fc-arrow)\"/>";
            if (edge.hasJunction)
            {
                svg += "<circle class=\"fc-dot\" cx=\"" + number(edge.junction.x) + "\" cy=\"" + number(edge.junction.y) + "\" r=\"3\"/>";
            }
            if (edge.label.empty() == false)
            {
                bool leftSide = edge.points.size() > 2 && edge.points[1].x < edge.points[0].x;
                svg += "<text class=\"fc-label\" x=\"" + number(edge.labelPosition.x) + "\" y=\"" + number(edge.labelPosition.y) +
                       "\" text-anchor=\"" + (leftSide ? "end" : "start") + "\">" + escape(edge.label) + "</text>";
            }
        }
        for (size_t index = 0; index < chart.nodes.size(); index = index + 1)
        {
            const Node &node = chart.nodes[index];
            std::string instructions;
            for (size_t position = 0; position < node.instructions.size(); position = position + 1)
            {
                instructions += (position > 0 ? "," : "") + std::to_string(node.instructions[position]);
            }
            svg += "<g class=\"fc-node " + std::string(shapeClass(node.shape)) + "\" data-ins=\"" + instructions + "\" data-line=\"" +
                   std::to_string(node.firstLine) + "\">";
            double x = node.x;
            double y = node.y;
            double w = node.width;
            double h = node.height;
            if (node.shape == SHAPE_TERMINAL)
            {
                svg += "<rect class=\"fc-shape\" x=\"" + number(x) + "\" y=\"" + number(y) + "\" width=\"" + number(w) + "\" height=\"" +
                       number(h) + "\" rx=\"" + number(h / 2.0) + "\"/>";
            }
            else if (node.shape == SHAPE_DECISION)
            {
                svg += "<polygon class=\"fc-shape\" points=\"" + number(x + w / 2.0) + "," + number(y) + " " + number(x + w) + "," +
                       number(y + h / 2.0) + " " + number(x + w / 2.0) + "," + number(y + h) + " " + number(x) + "," + number(y + h / 2.0) + "\"/>";
            }
            else if (node.shape == SHAPE_IO)
            {
                svg += "<polygon class=\"fc-shape\" points=\"" + number(x + IO_SLANT) + "," + number(y) + " " + number(x + w) + "," + number(y) +
                       " " + number(x + w - IO_SLANT) + "," + number(y + h) + " " + number(x) + "," + number(y + h) + "\"/>";
            }
            else
            {
                svg += "<rect class=\"fc-shape\" x=\"" + number(x) + "\" y=\"" + number(y) + "\" width=\"" + number(w) + "\" height=\"" +
                       number(h) + "\" rx=\"3\"/>";
                if (node.shape == SHAPE_CALL)
                {
                    svg += "<path class=\"fc-side\" d=\"M" + number(x + 8) + "," + number(y) + "V" + number(y + h) + "M" + number(x + w - 8) + "," +
                           number(y) + "V" + number(y + h) + "\"/>";
                }
            }
            const std::vector<std::string> &lines = (options.pseudocode || node.code.empty()) ? node.pseudo : node.code;
            double textTop = y + h / 2.0 - lines.size() * options.lineHeight / 2.0;
            svg += "<text class=\"fc-text\" text-anchor=\"middle\">";
            for (size_t line = 0; line < lines.size(); line = line + 1)
            {
                svg += "<tspan x=\"" + number(x + w / 2.0) + "\" y=\"" + number(textTop + options.lineHeight * line + options.lineHeight * 0.72) + "\">" +
                       escape(lines[line]) + "</tspan>";
            }
            svg += "</text></g>";
        }
        svg += "</g>";
    }
    svg += "</svg>";
    return svg;
}
