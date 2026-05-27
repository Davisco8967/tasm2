#ifndef VALUE_FORMAT_H
#define VALUE_FORMAT_H

#include <cstdint>
#include <string>

enum ValueEncoding
{
    ENC_HEX,
    ENC_DEC,
    ENC_BIN,
    ENC_TEXT
};

namespace ValueFormat
{
    std::string formatByte(uint8_t value, ValueEncoding encoding);
    std::string formatWord(uint16_t value, ValueEncoding encoding);
    std::string formatRegisterByte(uint8_t value, ValueEncoding encoding);
    std::string formatRegisterWord(uint16_t value, ValueEncoding encoding);
    std::string formatDword(uint32_t value, ValueEncoding encoding);
    int autoPlayStepCount(float &accumulator, float deltaTime, float speed);
}

#endif
