#ifndef ASM_LANGUAGE_H
#define ASM_LANGUAGE_H

#include <TextEditor.h>

namespace AsmLanguage
{
    const TextEditor::LanguageDefinition &definition();
    const TextEditor::Palette &palette(bool light);
}

#endif
