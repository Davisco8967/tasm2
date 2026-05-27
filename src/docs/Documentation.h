#ifndef DOCUMENTATION_H
#define DOCUMENTATION_H

#include <string>
#include <vector>

namespace Documentation
{
    struct OpcodeDoc
    {
        std::string mnemonic;
        std::string signature;
        std::string description;
        std::string resultHandling;
    };

    bool lookupOpcode(const std::string &mnemonic, OpcodeDoc &out);
    bool lookupRegister(const std::string &name, std::string &out);
    bool lookupDirective(const std::string &name, std::string &out);
    std::vector<std::string> allOpcodeMnemonics();
}

#endif
