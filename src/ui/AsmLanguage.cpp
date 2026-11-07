#include "ui/AsmLanguage.h"
#include "parser/Tokens.h"
#include "docs/Documentation.h"

namespace
{
    TextEditor::LanguageDefinition buildDefinition()
    {
        TextEditor::LanguageDefinition language;
        language.mName = "Assembly 8086";
        std::vector<std::string> mnemonics = Tokens::allMnemonics();
        for (size_t index = 0; index < mnemonics.size(); index = index + 1)
        {
            language.mKeywords.insert(mnemonics[index]);
        }
        const char *directives[] = {
            "DB", "DW", "DD", "DUP", "EQU", "PROC", "ENDP", "END", "MACRO", "ENDM", "OFFSET", "SEG", "PTR",
            "BYTE", "WORD", "DWORD", "NEAR", "FAR", "REP", "REPE", "REPZ", "REPNE", "REPNZ", "ASSUME",
            "SEGMENT", "ENDS", "MODEL", "DATASEG", "CODESEG", "STACK", "STARTUPCODE", "EXITCODE", "IDEAL", "SMALL"};
        for (size_t index = 0; index < sizeof(directives) / sizeof(directives[0]); index = index + 1)
        {
            TextEditor::Identifier identifier;
            identifier.mDeclaration = std::string(directives[index]) + ": direttiva dell'assemblatore";
            std::string note;
            if (Documentation::lookupDirective(directives[index], note))
            {
                identifier.mDeclaration = std::string(directives[index]) + ": " + note;
            }
            language.mPreprocIdentifiers.insert(std::make_pair(std::string(directives[index]), identifier));
        }
        const char *registers[] = {
            "AX", "BX", "CX", "DX", "AL", "AH", "BL", "BH", "CL", "CH", "DL", "DH",
            "SI", "DI", "BP", "SP", "CS", "DS", "ES", "SS", "IP"};
        for (size_t index = 0; index < sizeof(registers) / sizeof(registers[0]); index = index + 1)
        {
            TextEditor::Identifier identifier;
            std::string note;
            Documentation::lookupRegister(registers[index], note);
            identifier.mDeclaration = std::string(registers[index]) + ": " + note;
            language.mIdentifiers.insert(std::make_pair(std::string(registers[index]), identifier));
        }
        typedef TextEditor::PaletteIndex Color;
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("\"[^\"]*\"?"), Color::String));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("'[^']*'?"), Color::String));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("[0-9][0-9a-fA-F]*[hH]"), Color::Number));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("[01]+[bB]"), Color::Number));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("[0-9]+[dD]?"), Color::Number));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("\\.[a-zA-Z][a-zA-Z0-9?]*"), Color::Preprocessor));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("@[a-zA-Z]+"), Color::KnownIdentifier));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("[a-zA-Z_?$][a-zA-Z0-9_?$]*"), Color::Identifier));
        language.mTokenRegexStrings.push_back(std::make_pair(std::string("[\\[\\]\\(\\)\\+\\-\\*\\/,:]"), Color::Punctuation));
        language.mSingleLineComment = ";";
        language.mCommentStart = "\x01\x02";
        language.mCommentEnd = "\x02\x01";
        language.mPreprocChar = '\x01';
        language.mAutoIndentation = true;
        language.mCaseSensitive = false;
        return language;
    }
}

const TextEditor::LanguageDefinition &AsmLanguage::definition()
{
    static TextEditor::LanguageDefinition language = buildDefinition();
    return language;
}

const TextEditor::Palette &AsmLanguage::palette(bool light)
{
    static const TextEditor::Palette darkPalette = {{
        0xffd4d4d4,
        0xffd69c56,
        0xffa8cea8,
        0xff7891ce,
        0xff7891ce,
        0xffb4b4b4,
        0xffc086c5,
        0xffdcdcdc,
        0xfffedc9c,
        0xffc086c5,
        0xff55a66a,
        0xff55a66a,
        0xff1e1e1e,
        0xffe0e0e0,
        0x80a06020,
        0x600020ff,
        0x40f08000,
        0xff858585,
        0x40000000,
        0x40808080,
        0x40a0a0a0,
    }};
    static const TextEditor::Palette lightPalette = {{
        0xff202020,
        0xffc04000,
        0xff588a09,
        0xff1515a3,
        0xff1515a3,
        0xff404040,
        0xff9a2aaf,
        0xff202020,
        0xff7f5a00,
        0xff9a2aaf,
        0xff3c8a3c,
        0xff3c8a3c,
        0xffffffff,
        0xff000000,
        0x60ffbf80,
        0x4c0010ff,
        0x80f08000,
        0xff9a9a9a,
        0x10000000,
        0x10808080,
        0x30a0a0a0,
    }};
    if (light)
    {
        return lightPalette;
    }
    return darkPalette;
}
