#ifndef DOCUMENTATION_H
#define DOCUMENTATION_H

#include <string>
#include <vector>

namespace Documentation
{
    struct OpcodeDoc
    {
        std::string mnemonic;
        std::string category;
        std::string signature;
        std::string description;
        std::string resultHandling;
        std::string flags;
        std::string example;
    };

    bool lookupOpcode(const std::string &mnemonic, OpcodeDoc &out);
    bool lookupRegister(const std::string &name, std::string &out);
    bool lookupDirective(const std::string &name, std::string &out);
    std::vector<std::string> allOpcodeMnemonics();
    std::vector<std::string> categories();
}

#endif
