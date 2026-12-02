#include "parser/Semantics.h"
#include "parser/Tokens.h"
#include "structures/CodeSegment.h"
#include <vector>

bool Semantics::parseSignedNumber(const std::string &token, long long &value)
{
    std::string trimmed = Tokens::trim(token);
    value = 0;
    if (trimmed.empty())
    {
        return false;
    }
    bool negative = false;
    size_t start = 0;
    if (trimmed[0] == '+' || trimmed[0] == '-')
    {
        if (trimmed[0] == '-')
        {
            negative = true;
        }
        start = 1;
    }
    std::string body = trimmed.substr(start);
    if (body.empty())
    {
        return false;
    }
    if (body[0] == '\'' || body[0] == '"')
    {
        if (body.size() == 4 && body[3] == body[0] && body[1] != body[0])
        {
            // 'AB' is the word 4142h, as in TASM.
            value = ((long long)(unsigned char)body[1] << 8) | (long long)(unsigned char)body[2];
            if (negative)
            {
                value = -value;
            }
            return true;
        }
        if (body.size() == 3 && body[2] == body[0])
        {
            long long charValue = (long long)(unsigned char)body[1];
            if (negative)
            {
                charValue = -charValue;
            }
            value = charValue;
            return true;
        }
        return false;
    }
    std::string upper = Tokens::toUpper(body);
    int base = 10;
    std::string digits = upper;
    char last = upper[upper.size() - 1];
    if (last == 'H')
    {
        base = 16;
        digits = upper.substr(0, upper.size() - 1);
    }
    else if (last == 'B')
    {
        base = 2;
        digits = upper.substr(0, upper.size() - 1);
    }
    else if (last == 'D')
    {
        digits = upper.substr(0, upper.size() - 1);
    }
    else if (last == 'O' || last == 'Q')
    {
        base = 8;
        digits = upper.substr(0, upper.size() - 1);
    }
    if (digits.empty() || digits[0] < '0' || digits[0] > '9')
    {
        return false;
    }
    long long result = 0;
    for (size_t index = 0; index < digits.size(); index = index + 1)
    {
        char currentChar = digits[index];
        int digitValue = 0;
        if (currentChar >= '0' && currentChar <= '9')
        {
            digitValue = currentChar - '0';
        }
        else if (currentChar >= 'A' && currentChar <= 'F')
        {
            digitValue = 10 + (currentChar - 'A');
        }
        else
        {
            return false;
        }
        if (digitValue >= base)
        {
            return false;
        }
        result = result * base + digitValue;
        if (result > 0xFFFFFFFFLL)
        {
            // Far beyond 32 bits: not a value the 8086 can use.
            return false;
        }
    }
    if (negative)
    {
        result = -result;
    }
    value = result;
    return true;
}

bool Semantics::fitsInType(long long value, DataType type)
{
    if (type == TYPE_DB)
    {
        return value >= -128 && value <= 255;
    }
    if (type == TYPE_DW)
    {
        return value >= -32768 && value <= 65535;
    }
    return value >= -2147483648LL && value <= 4294967295LL;
}

int Semantics::registerByteWidth(const std::string &registerName)
{
    std::string upper = Tokens::toUpper(Tokens::trim(registerName));
    const char *byteRegisters[] = {"AL", "AH", "BL", "BH", "CL", "CH", "DL", "DH"};
    int byteCount = (int)(sizeof(byteRegisters) / sizeof(byteRegisters[0]));
    for (int index = 0; index < byteCount; index = index + 1)
    {
        if (upper == byteRegisters[index])
        {
            return 1;
        }
    }
    if (Tokens::isRegister(upper))
    {
        return 2;
    }
    return 0;
}


namespace
{
    struct SymbolTable
    {
        std::vector<std::string> variables;
        std::vector<DataType> variableTypes;
        std::vector<std::string> labels;
    };

    int indexOf(const std::vector<std::string> &names, const std::string &target)
    {
        for (size_t index = 0; index < names.size(); index = index + 1)
        {
            if (names[index] == target)
            {
                return (int)index;
            }
        }
        return -1;
    }

    void addSemanticError(ParseResult &result, const CodeSegment &line, const std::string &message, ParseErrorType type)
    {
        ParseError error;
        error.lineNumber = line.lineNumber;
        error.lineText = line.sourceText;
        error.message = message;
        error.type = type;
        result.errors.push_back(error);
    }

    bool startsWithKeyword(const std::string &upper, const std::string &keyword)
    {
        if (upper.size() <= keyword.size())
        {
            return false;
        }
        return upper.compare(0, keyword.size(), keyword) == 0 && (upper[keyword.size()] == ' ' || upper[keyword.size()] == '\t');
    }

    bool isSegmentSymbol(const std::string &operand)
    {
        std::string trimmed = Tokens::trim(operand);
        return trimmed.empty() == false && trimmed[0] == '@';
    }

    bool isRealMemory(const std::string &operand, OperandType type)
    {
        if (type != OPERAND_MEMORY && type != OPERAND_INDEXED)
        {
            return false;
        }
        return isSegmentSymbol(operand) == false;
    }

    bool isImmediateLike(const std::string &operand, OperandType type)
    {
        return type == OPERAND_IMMEDIATE || isSegmentSymbol(operand);
    }

    int dataTypeWidth(DataType type)
    {
        if (type == TYPE_DB)
        {
            return 1;
        }
        if (type == TYPE_DW)
        {
            return 2;
        }
        return 4;
    }

    int memoryWidth(const SymbolTable &table, const std::string &operand)
    {
        Tokens::AddressParts parts = Tokens::splitAddress(operand);
        if (parts.explicitSize != 0)
        {
            return parts.explicitSize;
        }
        for (size_t index = 0; index < parts.terms.size(); index = index + 1)
        {
            int position = indexOf(table.variables, Tokens::toUpper(parts.terms[index].text));
            if (position >= 0)
            {
                return dataTypeWidth(table.variableTypes[position]);
            }
        }
        return 0;
    }

    int operandWidth(const SymbolTable &table, const std::string &operand, OperandType type)
    {
        if (type == OPERAND_REGISTER)
        {
            return Semantics::registerByteWidth(operand);
        }
        if (isRealMemory(operand, type))
        {
            return memoryWidth(table, operand);
        }
        return 0;
    }

    std::string bitsText(int width)
    {
        if (width == 1)
        {
            return "8 bit";
        }
        if (width == 2)
        {
            return "16 bit";
        }
        return "32 bit";
    }

    std::string shown(const std::string &operand)
    {
        std::string trimmed = Tokens::trim(operand);
        if (Tokens::isRegister(trimmed))
        {
            return Tokens::toUpper(trimmed);
        }
        return trimmed;
    }

    std::string mnemonicOf(const CodeSegment &line)
    {
        std::string text = Tokens::trim(Tokens::stripComment(line.sourceText));
        size_t colon = text.find(':');
        size_t space = text.find_first_of(" \t");
        if (colon != std::string::npos && (space == std::string::npos || colon < space))
        {
            text = Tokens::trim(text.substr(colon + 1));
        }
        std::string prefix;
        space = text.find_first_of(" \t");
        std::string first = text.substr(0, space);
        if (Tokens::lookupPrefix(first, prefix) && space != std::string::npos)
        {
            text = Tokens::trim(text.substr(space));
            space = text.find_first_of(" \t");
            first = text.substr(0, space);
        }
        return Tokens::toUpper(first);
    }

    void validateAddressRegisters(ParseResult &result, const CodeSegment &line, const Tokens::AddressParts &parts)
    {
        int baseCount = 0;
        int indexCount = 0;
        for (size_t index = 0; index < parts.terms.size(); index = index + 1)
        {
            std::string upper = Tokens::toUpper(parts.terms[index].text);
            if (Tokens::isRegister(upper) == false)
            {
                continue;
            }
            if (upper == "BX" || upper == "BP")
            {
                baseCount = baseCount + 1;
            }
            else if (upper == "SI" || upper == "DI")
            {
                indexCount = indexCount + 1;
            }
            else
            {
                addSemanticError(result, line, "Nell'8086 solo BX, BP, SI e DI possono essere usati come indirizzo, non " + upper +
                                                   " (es. MOV AL, [BX+SI]).",
                                 ERR_INVALID_OPERANDS);
                return;
            }
        }
        if (baseCount > 1 || indexCount > 1)
        {
            addSemanticError(result, line, "Combinazione di registri non valida: si può usare al massimo un registro base (BX o BP) e uno indice (SI o DI).", ERR_INVALID_OPERANDS);
        }
    }

    void validateSymbols(ParseResult &result, const CodeSegment &line, const std::string &operand, OperandType type, const SymbolTable &table)
    {
        if (type == OPERAND_NONE || type == OPERAND_REGISTER)
        {
            return;
        }
        std::string trimmed = Tokens::trim(operand);
        std::string upper = Tokens::toUpper(trimmed);
        if (Tokens::isLabelOpcode(line.opcode))
        {
            long long numeric = 0;
            if (Semantics::parseSignedNumber(trimmed, numeric))
            {
                return;
            }
            if (indexOf(table.labels, upper) >= 0)
            {
                return;
            }
            if (indexOf(table.variables, upper) >= 0)
            {
                addSemanticError(result, line, mnemonicOf(line) + " vuole un'etichetta del codice, ma '" + trimmed + "' è una variabile.", ERR_UNDEFINED_LABEL);
                return;
            }
            addSemanticError(result, line, "Etichetta non definita: " + trimmed, ERR_UNDEFINED_LABEL);
            return;
        }
        std::string addressText = trimmed;
        if (type == OPERAND_IMMEDIATE)
        {
            if (startsWithKeyword(upper, "OFFSET"))
            {
                addressText = trimmed.substr(6);
            }
            else if (startsWithKeyword(upper, "SEG"))
            {
                addressText = trimmed.substr(3);
            }
            else
            {
                long long numeric = 0;
                if (Semantics::parseSignedNumber(trimmed, numeric) == false)
                {
                    addSemanticError(result, line, "Valore non valido: " + trimmed +
                                                       ". Usa un numero (es. 10, 0Ah, 1010b), un carattere tra apici o un'espressione come 5*2.",
                                     ERR_INVALID_OPERANDS);
                }
                return;
            }
        }
        if (isSegmentSymbol(addressText))
        {
            std::string symbol = Tokens::toUpper(Tokens::trim(addressText));
            if (symbol != "@DATA" && symbol != "@CODE" && symbol != "@STACK")
            {
                addSemanticError(result, line, "Simbolo sconosciuto: " + Tokens::trim(addressText) + " (forse intendevi @data?)", ERR_UNDEFINED_SYMBOL);
            }
            return;
        }
        Tokens::AddressParts parts = Tokens::splitAddress(addressText);
        for (size_t index = 0; index < parts.terms.size(); index = index + 1)
        {
            std::string term = parts.terms[index].text;
            std::string upperTerm = Tokens::toUpper(term);
            long long numeric = 0;
            if (Tokens::isRegister(upperTerm) || Semantics::parseSignedNumber(term, numeric))
            {
                continue;
            }
            if (indexOf(table.variables, upperTerm) >= 0)
            {
                continue;
            }
            if (indexOf(table.labels, upperTerm) >= 0)
            {
                addSemanticError(result, line, "'" + term + "' è un'etichetta del codice, non una variabile: qui serve una variabile dichiarata in .data.", ERR_UNDEFINED_SYMBOL);
                continue;
            }
            addSemanticError(result, line, "Variabile o simbolo non dichiarato: " + term, ERR_UNDEFINED_SYMBOL);
        }
        if (type != OPERAND_IMMEDIATE)
        {
            validateAddressRegisters(result, line, parts);
        }
        if (parts.segmentOverride.empty() == false && Tokens::isSegmentRegister(parts.segmentOverride) == false)
        {
            addSemanticError(result, line, "Prefisso di segmento non valido: " + parts.segmentOverride + ": (usa CS:, DS:, ES: o SS:).", ERR_INVALID_OPERANDS);
        }
    }

    bool isTwoOperandData(OpCode opcode)
    {
        return opcode == OP_MOV || opcode == OP_XCHG || opcode == OP_ADD || opcode == OP_ADC ||
               opcode == OP_SUB || opcode == OP_SBB || opcode == OP_CMP || opcode == OP_AND ||
               opcode == OP_OR || opcode == OP_XOR || opcode == OP_TEST;
    }

    bool isOneOperandData(OpCode opcode)
    {
        return opcode == OP_INC || opcode == OP_DEC || opcode == OP_NEG || opcode == OP_NOT ||
               opcode == OP_MUL || opcode == OP_IMUL || opcode == OP_DIV || opcode == OP_IDIV;
    }

    void reportAmbiguousSize(ParseResult &result, const CodeSegment &line, const std::string &operand)
    {
        addSemanticError(result, line, "Dimensione ambigua per " + Tokens::trim(operand) +
                                           ": specifica BYTE PTR o WORD PTR (es. " + mnemonicOf(line) + " BYTE PTR " + Tokens::trim(operand) + ", ...).",
                         ERR_INVALID_OPERANDS);
    }

    void validateIpUsage(ParseResult &result, const CodeSegment &line)
    {
        if (Tokens::toUpper(shown(line.operand1)) == "IP" || Tokens::toUpper(shown(line.operand2)) == "IP")
        {
            addSemanticError(result, line, "IP non è accessibile direttamente: cambia solo con salti, CALL e RET.", ERR_INVALID_OPERANDS);
        }
    }

    void validateTwoOperand(ParseResult &result, const CodeSegment &line, const SymbolTable &table)
    {
        std::string mnemonic = mnemonicOf(line);
        if (isImmediateLike(line.operand1, line.op1Type))
        {
            addSemanticError(result, line, "La destinazione di " + mnemonic + " non può essere un valore immediato: deve essere un registro o una variabile.", ERR_INVALID_OPERANDS);
            return;
        }
        if (line.opcode == OP_XCHG && isImmediateLike(line.operand2, line.op2Type))
        {
            addSemanticError(result, line, "XCHG scambia due registri o un registro e una variabile: non accetta valori immediati.", ERR_INVALID_OPERANDS);
            return;
        }
        if (isRealMemory(line.operand1, line.op1Type) && isRealMemory(line.operand2, line.op2Type))
        {
            addSemanticError(result, line, "Due operandi in memoria nella stessa istruzione non sono permessi: usa un registro come appoggio (es. MOV AX, " +
                                               shown(line.operand2) + " poi " + mnemonic + " " + shown(line.operand1) + ", AX).",
                             ERR_INVALID_OPERANDS);
            return;
        }
        bool firstIsSegment = (line.op1Type == OPERAND_REGISTER && Tokens::isSegmentRegister(line.operand1));
        bool secondIsSegment = (line.op2Type == OPERAND_REGISTER && Tokens::isSegmentRegister(line.operand2));
        if ((firstIsSegment || secondIsSegment) && line.opcode != OP_MOV)
        {
            addSemanticError(result, line, "I registri di segmento (CS, DS, ES, SS) si usano solo con MOV, PUSH e POP.", ERR_INVALID_OPERANDS);
            return;
        }
        if (firstIsSegment)
        {
            if (Tokens::toUpper(shown(line.operand1)) == "CS")
            {
                addSemanticError(result, line, "CS non si può modificare con MOV: cambia solo con salti e chiamate far.", ERR_INVALID_OPERANDS);
                return;
            }
            if (isImmediateLike(line.operand2, line.op2Type))
            {
                addSemanticError(result, line, "Non si può caricare un valore immediato in un registro di segmento: passa da un registro generale (es. MOV AX, @data poi MOV " +
                                                   Tokens::toUpper(shown(line.operand1)) + ", AX).",
                                 ERR_INVALID_OPERANDS);
                return;
            }
            if (secondIsSegment)
            {
                addSemanticError(result, line, "Non si può copiare un registro di segmento in un altro: passa da un registro generale (es. MOV AX, DS poi MOV ES, AX).", ERR_INVALID_OPERANDS);
                return;
            }
        }
        int firstWidth = operandWidth(table, line.operand1, line.op1Type);
        int secondWidth = operandWidth(table, line.operand2, line.op2Type);
        if (firstWidth != 0 && secondWidth != 0 && firstWidth != secondWidth)
        {
            addSemanticError(result, line, "Dimensioni diverse: " + shown(line.operand1) + " è a " + bitsText(firstWidth) + ", " +
                                               shown(line.operand2) + " è a " + bitsText(secondWidth) + ". Gli operandi devono avere la stessa dimensione.",
                             ERR_INVALID_OPERANDS);
            return;
        }
        if (firstWidth == 0 && secondWidth == 0 && isRealMemory(line.operand1, line.op1Type))
        {
            reportAmbiguousSize(result, line, line.operand1);
        }
    }

    void validateOneOperand(ParseResult &result, const CodeSegment &line, const SymbolTable &table)
    {
        std::string mnemonic = mnemonicOf(line);
        if (isImmediateLike(line.operand1, line.op1Type))
        {
            addSemanticError(result, line, mnemonic + " non accetta un valore immediato: carica prima il valore in un registro (es. MOV BL, 5 poi " + mnemonic + " BL).", ERR_INVALID_OPERANDS);
            return;
        }
        if (line.op1Type == OPERAND_REGISTER && Tokens::isSegmentRegister(line.operand1))
        {
            addSemanticError(result, line, "I registri di segmento (CS, DS, ES, SS) si usano solo con MOV, PUSH e POP.", ERR_INVALID_OPERANDS);
            return;
        }
        if (isRealMemory(line.operand1, line.op1Type) && memoryWidth(table, line.operand1) == 0)
        {
            reportAmbiguousSize(result, line, line.operand1);
        }
    }

    void validatePushPop(ParseResult &result, const CodeSegment &line, const SymbolTable &table)
    {
        std::string mnemonic = mnemonicOf(line);
        if (line.op1Type == OPERAND_IMMEDIATE)
        {
            addSemanticError(result, line, "Sull'8086 " + mnemonic + " non accetta valori immediati: carica prima il valore in un registro (es. MOV AX, 5 poi PUSH AX).", ERR_INVALID_OPERANDS);
            return;
        }
        if (isSegmentSymbol(line.operand1))
        {
            addSemanticError(result, line, mnemonic + " non accetta @data: usa MOV AX, @data poi PUSH AX.", ERR_INVALID_OPERANDS);
            return;
        }
        if (operandWidth(table, line.operand1, line.op1Type) == 1)
        {
            addSemanticError(result, line, mnemonic + " lavora solo con operandi a 16 bit: usa ad esempio AX invece di AL.", ERR_INVALID_OPERANDS);
            return;
        }
        if (line.opcode == OP_POP && Tokens::toUpper(shown(line.operand1)) == "CS")
        {
            addSemanticError(result, line, "POP CS non è permesso: CS cambia solo con salti e chiamate far.", ERR_INVALID_OPERANDS);
        }
    }

    void validateShift(ParseResult &result, const CodeSegment &line, const SymbolTable &table)
    {
        validateOneOperand(result, line, table);
        std::string count = Tokens::toUpper(shown(line.operand2));
        long long value = 0;
        bool isOne = (line.op2Type == OPERAND_IMMEDIATE && Semantics::parseSignedNumber(count, value) && value == 1);
        if (isOne == false && count != "CL")
        {
            addSemanticError(result, line, "Sull'8086 il numero di posizioni deve essere 1 oppure CL (es. MOV CL, " + shown(line.operand2) +
                                               " poi " + mnemonicOf(line) + " " + shown(line.operand1) + ", CL).",
                             ERR_INVALID_OPERANDS);
        }
    }

    void validateLea(ParseResult &result, const CodeSegment &line)
    {
        if (line.op1Type != OPERAND_REGISTER || Semantics::registerByteWidth(line.operand1) != 2 || Tokens::isSegmentRegister(line.operand1))
        {
            addSemanticError(result, line, "LEA vuole come destinazione un registro a 16 bit (es. LEA SI, vettore).", ERR_INVALID_OPERANDS);
            return;
        }
        if (isRealMemory(line.operand2, line.op2Type) == false)
        {
            addSemanticError(result, line, "LEA vuole come sorgente una variabile o un indirizzo in memoria (es. LEA SI, vettore oppure LEA SI, [BX+2]).", ERR_INVALID_OPERANDS);
        }
    }

    void checkImmediateOverflow(ParseResult &result, const CodeSegment &line, const SymbolTable &table)
    {
        if (isTwoOperandData(line.opcode) == false || line.opcode == OP_XCHG || line.op2Type != OPERAND_IMMEDIATE)
        {
            return;
        }
        long long value = 0;
        if (Semantics::parseSignedNumber(line.operand2, value) == false)
        {
            return;
        }
        int width = operandWidth(table, line.operand1, line.op1Type);
        if (width == 0)
        {
            return;
        }
        DataType type = TYPE_DD;
        if (width == 1)
        {
            type = TYPE_DB;
        }
        else if (width == 2)
        {
            type = TYPE_DW;
        }
        if (Semantics::fitsInType(value, type) == false)
        {
            addSemanticError(result, line, "Valore immediato fuori range per l'operando: " + line.operand2 + " non sta in " + bitsText(width) + ".", ERR_OVERFLOW);
        }
    }

    void validateLine(ParseResult &result, const CodeSegment &line, const SymbolTable &table)
    {
        validateSymbols(result, line, line.operand1, line.op1Type, table);
        validateSymbols(result, line, line.operand2, line.op2Type, table);
        validateIpUsage(result, line);
        if (line.prefix.empty() == false && Tokens::isStringOpcode(line.opcode) == false)
        {
            addSemanticError(result, line, line.prefix + " si usa solo con le istruzioni su stringhe (MOVSB, STOSB, CMPSB, SCASB, LODSB e le versioni W).", ERR_INVALID_OPERANDS);
        }
        if (isTwoOperandData(line.opcode))
        {
            validateTwoOperand(result, line, table);
        }
        else if (isOneOperandData(line.opcode))
        {
            validateOneOperand(result, line, table);
        }
        else if (line.opcode == OP_PUSH || line.opcode == OP_POP)
        {
            validatePushPop(result, line, table);
        }
        else if (line.opcode >= OP_SHL && line.opcode <= OP_RCR)
        {
            validateShift(result, line, table);
        }
        else if (line.opcode == OP_LEA)
        {
            validateLea(result, line);
        }
        else if ((line.opcode == OP_INT || line.opcode == OP_RET) && line.op1Type != OPERAND_NONE && line.op1Type != OPERAND_IMMEDIATE)
        {
            addSemanticError(result, line, mnemonicOf(line) + " vuole un numero (es. INT 21h).", ERR_INVALID_OPERANDS);
        }
        checkImmediateOverflow(result, line, table);
    }
}

void Semantics::validate(ParseResult &result)
{
    SymbolTable table;
    for (size_t index = 0; index < result.dataLines.size(); index = index + 1)
    {
        const DataSegment &data = result.dataLines[index];
        std::string upper = Tokens::toUpper(data.name);
        if (upper.empty())
        {
            continue;
        }
        if (indexOf(table.variables, upper) >= 0)
        {
            ParseError error;
            error.lineNumber = data.lineNumber;
            error.lineText = "";
            error.message = "Variabile già dichiarata: " + data.name;
            error.type = ERR_UNDEFINED_SYMBOL;
            result.errors.push_back(error);
            continue;
        }
        table.variables.push_back(upper);
        table.variableTypes.push_back(data.type);
    }
    // Every initial value must be a number, a string, ? or a variable name
    // (its offset): anything else would silently become 0.
    for (size_t index = 0; index < result.dataLines.size(); index = index + 1)
    {
        const DataSegment &data = result.dataLines[index];
        std::vector<std::string> values;
        if (data.isDup)
        {
            values = Tokens::splitByComma(data.dupValue);
        }
        else if (data.isArray)
        {
            values = data.elements;
        }
        else
        {
            values.push_back(data.initValue);
        }
        for (size_t value = 0; value < values.size(); value = value + 1)
        {
            std::string trimmed = Tokens::trim(values[value]);
            long long numeric = 0;
            if (trimmed.empty() || trimmed == "?" || Tokens::classifyValue(trimmed) == VALUE_STRING ||
                Semantics::parseSignedNumber(trimmed, numeric))
            {
                continue;
            }
            std::string name = Tokens::toUpper(trimmed);
            if (startsWithKeyword(name, "OFFSET"))
            {
                name = Tokens::trim(name.substr(6));
            }
            if (indexOf(table.variables, name) >= 0)
            {
                continue;
            }
            ParseError error;
            error.lineNumber = data.lineNumber;
            error.lineText = "";
            error.message = "Valore non valido: " + trimmed +
                            ". Usa un numero (es. 10, 0Ah, 1010b), un carattere tra apici, ? o il nome di una variabile.";
            error.type = ERR_BAD_ARRAY;
            result.errors.push_back(error);
            break;
        }
    }
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1)
    {
        const CodeSegment &line = result.codeLines[index];
        if (line.isLabel == false)
        {
            continue;
        }
        std::string upper = Tokens::toUpper(line.labelName);
        if (indexOf(table.labels, upper) >= 0)
        {
            addSemanticError(result, line, "Etichetta già definita: " + line.labelName, ERR_UNDEFINED_LABEL);
            continue;
        }
        if (indexOf(table.variables, upper) >= 0)
        {
            addSemanticError(result, line, "Il nome '" + line.labelName + "' è già usato da una variabile.", ERR_UNDEFINED_LABEL);
            continue;
        }
        table.labels.push_back(upper);
    }
    if (result.entryLabel.empty() == false && indexOf(table.labels, Tokens::toUpper(result.entryLabel)) < 0)
    {
        ParseError error;
        error.lineNumber = result.entryLine;
        error.lineText = "";
        error.message = "L'etichetta di avvio indicata in END non esiste: " + result.entryLabel;
        error.type = ERR_UNDEFINED_LABEL;
        result.errors.push_back(error);
    }
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1)
    {
        const CodeSegment &line = result.codeLines[index];
        if (line.isComment || line.opcode == OP_NONE)
        {
            continue;
        }
        validateLine(result, line, table);
    }
}
