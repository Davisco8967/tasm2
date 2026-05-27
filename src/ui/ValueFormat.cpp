#include "ui/ValueFormat.h"
#include <cstdio>

namespace
{
    char asciiChar(uint8_t value)
    {
        if (value >= 0x20 && value <= 0x7E)
        {
            return (char)value;
        }
        return '.';
    }

    std::string binaryString(unsigned int value, int bits)
    {
        std::string result;
        int bit = bits - 1;
        while (bit >= 0)
        {
            if (((value >> bit) & 1u) == 1u)
            {
                result.push_back('1');
            }
            else
            {
                result.push_back('0');
            }
            bit = bit - 1;
        }
        result.push_back('b');
        return result;
    }
}

std::string ValueFormat::formatByte(uint8_t value, ValueEncoding encoding)
{
    if (encoding == ENC_HEX)
    {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "%02Xh", value);
        return std::string(buffer);
    }
    if (encoding == ENC_DEC)
    {
        return std::to_string((unsigned int)value);
    }
    if (encoding == ENC_BIN)
    {
        return binaryString(value, 8);
    }
    std::string text;
    text.push_back(asciiChar(value));
    return text;
}

std::string ValueFormat::formatWord(uint16_t value, ValueEncoding encoding)
{
    if (encoding == ENC_HEX)
    {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "%04Xh", value);
        return std::string(buffer);
    }
    if (encoding == ENC_DEC)
    {
        return std::to_string((unsigned int)value);
    }
    if (encoding == ENC_BIN)
    {
        return binaryString(value, 16);
    }
    std::string text;
    text.push_back(asciiChar((uint8_t)(value & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 8) & 0xFF)));
    return text;
}

std::string ValueFormat::formatDword(uint32_t value, ValueEncoding encoding)
{
    if (encoding == ENC_HEX)
    {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%08Xh", value);
        return std::string(buffer);
    }
    if (encoding == ENC_DEC)
    {
        return std::to_string((unsigned long)value);
    }
    if (encoding == ENC_BIN)
    {
        return binaryString(value, 32);
    }
    std::string text;
    text.push_back(asciiChar((uint8_t)(value & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 8) & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 16) & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 24) & 0xFF)));
    return text;
}

std::string ValueFormat::formatRegisterByte(uint8_t value, ValueEncoding encoding)
{
    ValueEncoding effective = encoding;
    if (effective == ENC_TEXT)
    {
        effective = ENC_HEX;
    }
    return formatByte(value, effective);
}

std::string ValueFormat::formatRegisterWord(uint16_t value, ValueEncoding encoding)
{
    ValueEncoding effective = encoding;
    if (effective == ENC_TEXT)
    {
        effective = ENC_HEX;
    }
    return formatWord(value, effective);
}

int ValueFormat::autoPlayStepCount(float &accumulator, float deltaTime, float speed)
{
    if (speed <= 0.0f)
    {
        return 0;
    }
    accumulator = accumulator + deltaTime;
    float interval = 1.0f / speed;
    int steps = 0;
    while (accumulator >= interval)
    {
        accumulator = accumulator - interval;
        steps = steps + 1;
    }
    return steps;
}
