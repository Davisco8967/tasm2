#include "parser/Semantics.h"
#include "parser/Tokens.h"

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
    if (body[0] == '\'')
    {
        if (body.size() == 3 && body[2] == '\'')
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
    if (digits.empty())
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

void Semantics::validate(ParseResult &result)
{
}
