#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include "app/AppState.h"
#include "app/Settings.h"
#include "filesystem/FileManager.h"
#include "app/Actions.h"
#include "parser/Tokens.h"
#include "parser/Parser.h"
#include "docs/Documentation.h"
#include "intellisense/Intellisense.h"
#include "executor/MachineState.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include "executor/Operands.h"
#include "executor/Flags.h"
#include "executor/Executor.h"
#include "ui/ValueFormat.h"
#include "ui/DataView.h"
#include "parser/Macros.h"
#include "parser/Semantics.h"

void runEngineTests();

void test_macro_no_params() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"clear MACRO", 1});
    input.push_back(SourceLine{"xor ax, ax", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"clear", 4});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.empty());
    assert(out.size() == 1);
    assert(out[0].text == "xor ax, ax");
    assert(out[0].originalLineNumber == 4);
}

void test_macro_with_params() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"saluta MACRO destinatario", 1});
    input.push_back(SourceLine{"mov dx, offset destinatario", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"saluta msg", 4});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.empty());
    assert(out.size() == 1);
    assert(out[0].text == "mov dx, offset msg");
}

void test_macro_whole_word_substitution() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"m MACRO a", 1});
    input.push_back(SourceLine{"mov ax, a", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"m 5", 4});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(out.size() == 1);
    assert(out[0].text == "mov ax, 5");
}

void test_macro_multiple_calls() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"inc2 MACRO r", 1});
    input.push_back(SourceLine{"inc r", 2});
    input.push_back(SourceLine{"inc r", 3});
    input.push_back(SourceLine{"ENDM", 4});
    input.push_back(SourceLine{"inc2 ax", 5});
    input.push_back(SourceLine{"inc2 bx", 6});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(out.size() == 4);
    assert(out[0].text == "inc ax");
    assert(out[1].text == "inc ax");
    assert(out[2].text == "inc bx");
    assert(out[3].text == "inc bx");
}

void test_macro_nested() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"inner MACRO", 1});
    input.push_back(SourceLine{"inc ax", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"outer MACRO", 4});
    input.push_back(SourceLine{"inner", 5});
    input.push_back(SourceLine{"ENDM", 6});
    input.push_back(SourceLine{"outer", 7});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.empty());
    assert(out.size() == 1);
    assert(out[0].text == "inc ax");
    assert(out[0].originalLineNumber == 7);
}

void test_macro_endm_without_macro() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"ENDM", 1});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.size() == 1);
    assert(errors[0].lineNumber == 1);
}

void test_macro_unterminated() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"m MACRO", 1});
    input.push_back(SourceLine{"inc ax", 2});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.size() == 1);
}

void test_parse_standard_directives_no_errors() {
    std::string source =
        ".model small\n"
        ".386\n"
        ".stack 100h\n"
        ".data\n"
        "msg db \"Hi$\"\n"
        ".code\n"
        "start:\n"
        "mov ax, @data\n"
        "mov ds, ax\n"
        "main proc\n"
        "mov ah, 4Ch\n"
        "int 21h\n"
        "main endp\n"
        "end start\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
}

void test_parse_unknown_directive_still_errors() {
    ParseResult result = Parser::parseSource(".code\n.pippo\n");
    assert(result.errors.empty() == false);
}

void test_parse_macro_expanded_in_code() {
    std::string source =
        ".data\n"
        "msg db \"Hi$\"\n"
        ".code\n"
        "stampa MACRO testo\n"
        "mov dx, offset testo\n"
        "mov ah, 09h\n"
        "int 21h\n"
        "ENDM\n"
        "stampa msg\n"
        "mov ah, 4Ch\n"
        "int 21h\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    int movCount = 0;
    int intCount = 0;
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1) {
        if (result.codeLines[index].opcode == OP_MOV) {
            movCount = movCount + 1;
        }
        if (result.codeLines[index].opcode == OP_INT) {
            intCount = intCount + 1;
        }
    }
    assert(movCount == 3);
    assert(intCount == 2);
}

void test_codeline_has_line_number() {
    ParseResult result = Parser::parseSource(".code\nnop\nhlt\n");
    bool foundHlt = false;
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1) {
        if (result.codeLines[index].opcode == OP_HLT) {
            foundHlt = true;
            assert(result.codeLines[index].lineNumber == 3);
        }
    }
    assert(foundHlt);
}

void test_semantics_parse_decimal_and_sign() {
    long long value = 0;
    assert(Semantics::parseSignedNumber("255", value) == true);
    assert(value == 255);
    assert(Semantics::parseSignedNumber("-128", value) == true);
    assert(value == -128);
}

void test_semantics_parse_hex_bin_char() {
    long long value = 0;
    assert(Semantics::parseSignedNumber("0FFh", value) == true);
    assert(value == 255);
    assert(Semantics::parseSignedNumber("1010b", value) == true);
    assert(value == 10);
    assert(Semantics::parseSignedNumber("'A'", value) == true);
    assert(value == 65);
}

void test_semantics_parse_rejects_symbol() {
    long long value = 0;
    assert(Semantics::parseSignedNumber("foo", value) == false);
}

void test_semantics_fits_in_type() {
    assert(Semantics::fitsInType(255, TYPE_DB) == true);
    assert(Semantics::fitsInType(256, TYPE_DB) == false);
    assert(Semantics::fitsInType(-128, TYPE_DB) == true);
    assert(Semantics::fitsInType(-129, TYPE_DB) == false);
    assert(Semantics::fitsInType(65535, TYPE_DW) == true);
    assert(Semantics::fitsInType(65536, TYPE_DW) == false);
    assert(Semantics::fitsInType(4294967295LL, TYPE_DD) == true);
    assert(Semantics::fitsInType(4294967296LL, TYPE_DD) == false);
}

void test_semantics_register_width() {
    assert(Semantics::registerByteWidth("AL") == 1);
    assert(Semantics::registerByteWidth("ax") == 2);
    assert(Semantics::registerByteWidth("foo") == 0);
}

static bool hasErrorType(const ParseResult &result, ParseErrorType type) {
    for (size_t index = 0; index < result.errors.size(); index = index + 1) {
        if (result.errors[index].type == type) {
            return true;
        }
    }
    return false;
}

void test_overflow_data_db_too_big() {
    ParseResult result = Parser::parseSource(".data\nb db 300\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_data_db_ok() {
    ParseResult result = Parser::parseSource(".data\nb db 255\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_data_dw_too_big() {
    ParseResult result = Parser::parseSource(".data\nw dw 70000\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_data_negative_ok() {
    ParseResult result = Parser::parseSource(".data\nb db -128\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_data_array_element() {
    ParseResult result = Parser::parseSource(".data\nv db 1, 2, 300\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_validate_undefined_variable() {
    ParseResult result = Parser::parseSource(".code\nmov ax, foo\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL));
}

void test_validate_declared_variable_ok() {
    ParseResult result = Parser::parseSource(".data\nfoo dw 1\n.code\nmov ax, foo\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_undefined_label() {
    ParseResult result = Parser::parseSource(".code\njmp nowhere\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_LABEL));
}

void test_validate_declared_label_ok() {
    ParseResult result = Parser::parseSource(".code\nloop1:\njmp loop1\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_LABEL) == false);
}

void test_validate_segment_symbol_ok() {
    ParseResult result = Parser::parseSource(".code\nmov ax, @data\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_offset_variable_ok() {
    ParseResult result = Parser::parseSource(".data\nmsg db \"x$\"\n.code\nmov dx, offset msg\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_indexed_base_variable() {
    ParseResult result = Parser::parseSource(".data\nv dw 1, 2\n.code\nmov ax, v[bx]\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_array_arithmetic_ok() {
    ParseResult result = Parser::parseSource(".data\nv dw 1, 2\n.code\nmov ax, v+1\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_overflow_code_mov_al_too_big() {
    ParseResult result = Parser::parseSource(".code\nmov al, 300\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_code_mov_ax_too_big() {
    ParseResult result = Parser::parseSource(".code\nmov ax, 70000\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_code_mov_al_ok() {
    ParseResult result = Parser::parseSource(".code\nmov al, 200\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_code_mov_ax_ok() {
    ParseResult result = Parser::parseSource(".code\nmov ax, 300\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_code_mov_var_byte() {
    ParseResult result = Parser::parseSource(".data\nb db 0\n.code\nmov b, 300\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_runtime_overflow_add_note() {
    ParseResult parseResult = Parser::parseSource(".code\nmov al, 100\nadd al, 50\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &machine = Executor::current(ctx);
    // The note is kept apart from what the program prints.
    assert(machine.notice.find("Overflow") != std::string::npos);
    assert(machine.outputBuffer.find("verflow") == std::string::npos);
}

void test_runtime_overflow_absent_when_no_overflow() {
    ParseResult parseResult = Parser::parseSource(".code\nmov al, 10\nadd al, 5\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &machine = Executor::current(ctx);
    assert(machine.outputBuffer.find("overflow") == std::string::npos);
    assert(machine.notice.empty());
}

void test_registers_segment_roundtrip() {
    MachineState state;
    Registers::write16(state, "DS", 0x2000);
    Registers::write16(state, "ES", 0x1234);
    Registers::write16(state, "CS", 0x1000);
    Registers::write16(state, "SS", 0x3000);
    assert(Registers::read16(state, "DS") == 0x2000);
    assert(Registers::read16(state, "ES") == 0x1234);
    assert(Registers::read16(state, "CS") == 0x1000);
    assert(Registers::read16(state, "SS") == 0x3000);
    assert(Registers::is16BitRegister("DS"));
    assert(Registers::is16BitRegister("SS"));
}

void test_executor_atdata_into_ds() {
    ParseResult parseResult = Parser::parseSource(".code\nmov ax, @data\nmov ds, ax\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert(machine.ax == 0x2000);
    assert(machine.ds == 0x2000);
}

void test_executor_push_pop_segment() {
    ParseResult parseResult = Parser::parseSource(".code\npush ds\npop bx\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert(machine.bx == 0x2000);
}

void test_executor_int08_reads_char_no_echo() {
    ParseResult parseResult = Parser::parseSource(".code\nmov ah, 08h\nint 21h\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    ctx.history.back().inputBuffer = "Z";
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert((machine.ax & 0x00FF) == (uint16_t)'Z');
    assert(machine.outputBuffer.empty());
}

void test_executor_int08_waits_when_empty() {
    ParseResult parseResult = Parser::parseSource(".code\nmov ah, 08h\nint 21h\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    int before = Executor::current(ctx).currentInstruction;
    bool advanced = Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert(machine.waitingForInput == true);
    assert(machine.currentInstruction == before);
    assert(advanced == false);
}

void test_valueformat_byte_hex() {
    assert(ValueFormat::formatByte(0x0A, ENC_HEX) == "0Ah");
    assert(ValueFormat::formatByte(0xFF, ENC_HEX) == "FFh");
}

void test_valueformat_word_hex() {
    assert(ValueFormat::formatWord(0x1234, ENC_HEX) == "1234h");
    assert(ValueFormat::formatWord(0x0000, ENC_HEX) == "0000h");
}

void test_valueformat_decimal() {
    assert(ValueFormat::formatByte(10, ENC_DEC) == "10");
    assert(ValueFormat::formatWord(4660, ENC_DEC) == "4660");
}

void test_valueformat_binary() {
    assert(ValueFormat::formatByte(0x0A, ENC_BIN) == "00001010b");
    assert(ValueFormat::formatWord(0x0001, ENC_BIN) == "0000000000000001b");
}

void test_valueformat_text_printable() {
    assert(ValueFormat::formatByte((uint8_t)'A', ENC_TEXT) == "A");
}

void test_valueformat_text_nonprintable() {
    assert(ValueFormat::formatByte(0x0A, ENC_TEXT) == ".");
}

void test_valueformat_text_word_memory_order() {
    uint16_t value = (uint16_t)('B' << 8 | 'A');
    assert(ValueFormat::formatWord(value, ENC_TEXT) == "AB");
}

void test_valueformat_register_text_falls_back_to_hex() {
    assert(ValueFormat::formatRegisterWord(0x1234, ENC_TEXT) == "1234h");
    assert(ValueFormat::formatRegisterByte(0x0A, ENC_TEXT) == "0Ah");
    assert(ValueFormat::formatRegisterWord(4660, ENC_DEC) == "4660");
}

void test_dataView_typeName() {
    assert(DataView::dataTypeName(TYPE_DB) == "DB");
    assert(DataView::dataTypeName(TYPE_DW) == "DW");
    assert(DataView::dataTypeName(TYPE_DD) == "DD");
}

void test_dataView_typeWidth() {
    assert(DataView::typeByteWidth(TYPE_DB) == 1);
    assert(DataView::typeByteWidth(TYPE_DW) == 2);
    assert(DataView::typeByteWidth(TYPE_DD) == 4);
}

void test_dataView_singleByte() {
    Variable variable;
    variable.name = "x";
    variable.offset = 0;
    variable.type = TYPE_DB;
    variable.bytes.push_back(0x0A);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 1);
    assert(elements[0] == "0Ah");
}

void test_dataView_wordArray() {
    Variable variable;
    variable.name = "arr";
    variable.offset = 0;
    variable.type = TYPE_DW;
    variable.bytes.push_back(0x34);
    variable.bytes.push_back(0x12);
    variable.bytes.push_back(0x78);
    variable.bytes.push_back(0x56);
    variable.bytes.push_back(0xCD);
    variable.bytes.push_back(0xAB);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 3);
    assert(elements[0] == "1234h");
    assert(elements[1] == "5678h");
    assert(elements[2] == "ABCDh");
}

void test_dataView_dwordArray() {
    Variable variable;
    variable.name = "d";
    variable.offset = 0;
    variable.type = TYPE_DD;
    variable.bytes.push_back(0xCD);
    variable.bytes.push_back(0xAB);
    variable.bytes.push_back(0x34);
    variable.bytes.push_back(0x12);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 1);
    assert(elements[0] == "1234ABCDh");
}

void test_dataView_residualBytes() {
    Variable variable;
    variable.name = "p";
    variable.offset = 0;
    variable.type = TYPE_DW;
    variable.bytes.push_back(0x34);
    variable.bytes.push_back(0x12);
    variable.bytes.push_back(0xFF);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 1);
    assert(elements[0] == "1234h");
}

void test_formatDword_hex() {
    assert(ValueFormat::formatDword(0x1234ABCDu, ENC_HEX) == "1234ABCDh");
    assert(ValueFormat::formatDword(0x0000000Au, ENC_HEX) == "0000000Ah");
}

void test_formatDword_dec() {
    assert(ValueFormat::formatDword(10u, ENC_DEC) == "10");
}

void test_formatDword_bin() {
    std::string result = ValueFormat::formatDword(0x0000000Au, ENC_BIN);
    assert(result == "00000000000000000000000000001010b");
}

void test_formatDword_text() {
    uint32_t value = (uint32_t)'A' | ((uint32_t)'B' << 8) | ((uint32_t)'C' << 16) | ((uint32_t)'D' << 24);
    assert(ValueFormat::formatDword(value, ENC_TEXT) == "ABCD");
    assert(ValueFormat::formatDword(0x00000041u, ENC_TEXT) == "A...");
}

void test_autoplay_one_step_at_one_ips() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 1.0f, 1.0f);
    assert(steps == 1);
    assert(std::fabs(accumulator) < 0.001f);
}

void test_autoplay_two_steps_at_two_ips() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 1.0f, 2.0f);
    assert(steps == 2);
}

void test_autoplay_accumulates_below_threshold() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 0.4f, 1.0f);
    assert(steps == 0);
    assert(std::fabs(accumulator - 0.4f) < 0.001f);
    steps = ValueFormat::autoPlayStepCount(accumulator, 0.4f, 1.0f);
    assert(steps == 0);
    assert(std::fabs(accumulator - 0.8f) < 0.001f);
    steps = ValueFormat::autoPlayStepCount(accumulator, 0.4f, 1.0f);
    assert(steps == 1);
    assert(std::fabs(accumulator - 0.2f) < 0.001f);
}

void test_autoplay_zero_speed_no_steps() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 1.0f, 0.0f);
    assert(steps == 0);
}

void test_initAppState_defaults() {
    AppState state;
    initAppState(state);
    assert(state.currentScreen == SCREEN_WELCOME);
    assert(state.filePath.empty());
    assert(state.content.empty());
    assert(state.isModified == false);
    assert(state.pendingAction == ACTION_NONE);
    assert(state.showSaveDialog == false);
    assert(state.confirmedQuit == false);
    assert(state.stackLines.empty());
    assert(state.dataLines.empty());
    assert(state.codeLines.empty());
    assert(state.parseErrors.empty());
    assert(state.showHelpWindow == false);
    assert(state.editorNeedsReload == false);
    assert(state.editorNeedsParse == true);
    assert(state.encoding == ENC_HEX);
    assert(state.autoPlaySpeed == 2.0f);
    assert(state.isPlaying == false);
    assert(state.playAccumulator == 0.0f);
    assert(state.executorNeedsInit == false);
    assert(state.execCtx.code.empty());
    assert(state.execCtx.history.empty());
}

void test_appScreen_hasExecutor() {
    AppScreen screen = SCREEN_EXECUTOR;
    assert(screen == SCREEN_EXECUTOR);
    assert(screen != SCREEN_IDE);
}

void test_writeThenRead_roundTrip() {
    std::string path = "test_roundtrip.asm";
    std::string original = "MOV AX, 5\nADD AX, 3\n";
    bool wrote = FileManager::writeTextFile(path, original);
    assert(wrote == true);
    std::string readBack;
    bool read = FileManager::readTextFile(path, readBack);
    assert(read == true);
    assert(readBack == original);
    std::remove(path.c_str());
}

void test_readMissingFile_returnsFalse() {
    std::string readBack;
    bool read = FileManager::readTextFile("definitely_missing_file_12345.asm", readBack);
    assert(read == false);
}

void test_requestNew_whenModified_opensDialog() {
    AppState state;
    initAppState(state);
    state.isModified = true;
    Actions::requestNew(state);
    assert(state.pendingAction == ACTION_NEW);
    assert(state.showSaveDialog == true);
}

void test_requestNew_whenClean_noDialog() {
    AppState state;
    initAppState(state);
    state.isModified = false;
    Actions::requestNew(state);
    assert(state.pendingAction == ACTION_NEW);
    assert(state.showSaveDialog == false);
}

void test_requestOpen_whenModified_opensDialog() {
    AppState state;
    initAppState(state);
    state.isModified = true;
    Actions::requestOpen(state);
    assert(state.pendingAction == ACTION_OPEN);
    assert(state.showSaveDialog == true);
}

void test_requestQuit_whenClean_noDialog() {
    AppState state;
    initAppState(state);
    state.isModified = false;
    Actions::requestQuit(state);
    assert(state.pendingAction == ACTION_QUIT);
    assert(state.showSaveDialog == false);
}

void test_executePending_quit_setsConfirmedQuit() {
    AppState state;
    initAppState(state);
    state.pendingAction = ACTION_QUIT;
    Actions::executePending(state);
    assert(state.confirmedQuit == true);
    assert(state.pendingAction == ACTION_NONE);
}

void test_trim() {
    assert(Tokens::trim("  ciao  ") == "ciao");
    assert(Tokens::trim("\tx\t") == "x");
    assert(Tokens::trim("") == "");
}

void test_toUpper() {
    assert(Tokens::toUpper("MovAx") == "MOVAX");
    assert(Tokens::toUpper("123") == "123");
}

void test_stripComment() {
    assert(Tokens::stripComment("MOV AX, 5 ; commento") == "MOV AX, 5 ");
    assert(Tokens::stripComment("msg DB \"a;b\"") == "msg DB \"a;b\"");
    assert(Tokens::stripComment("; tutto") == "");
    assert(Tokens::stripComment("nessun commento") == "nessun commento");
}

void test_splitByComma() {
    std::vector<std::string> first = Tokens::splitByComma("1, 2, 3");
    assert(first.size() == 3);
    assert(first[0] == "1");
    assert(first[1] == "2");
    assert(first[2] == "3");
    std::vector<std::string> second = Tokens::splitByComma("\"a,b\", c");
    assert(second.size() == 2);
    assert(second[0] == "\"a,b\"");
    assert(second[1] == "c");
}

void test_isRegister() {
    assert(Tokens::isRegister("AX") == true);
    assert(Tokens::isRegister("ax") == true);
    assert(Tokens::isRegister("SI") == true);
    assert(Tokens::isRegister("foo") == false);
}

void test_lookupOpCode() {
    OpCode code = OP_NONE;
    assert(Tokens::lookupOpCode("MOV", code) == true);
    assert(code == OP_MOV);
    assert(Tokens::lookupOpCode("jmp", code) == true);
    assert(code == OP_JMP);
    assert(Tokens::lookupOpCode("xyz", code) == false);
}

void test_expectedOperandCount() {
    assert(Tokens::expectedOperandCount(OP_MOV) == 2);
    assert(Tokens::expectedOperandCount(OP_JMP) == 1);
    assert(Tokens::expectedOperandCount(OP_NOP) == 0);
}

void test_classifyValue() {
    assert(Tokens::classifyValue("\"ciao\"") == VALUE_STRING);
    assert(Tokens::classifyValue("'A'") == VALUE_STRING);
    assert(Tokens::classifyValue("10") == VALUE_NUMBER);
    assert(Tokens::classifyValue("0Ah") == VALUE_NUMBER);
}

void test_classifyOperand() {
    assert(Tokens::classifyOperand("AX") == OPERAND_REGISTER);
    assert(Tokens::classifyOperand("5") == OPERAND_IMMEDIATE);
    assert(Tokens::classifyOperand("0Ah") == OPERAND_IMMEDIATE);
    assert(Tokens::classifyOperand("'A'") == OPERAND_IMMEDIATE);
    assert(Tokens::classifyOperand("[BX+SI]") == OPERAND_INDEXED);
    assert(Tokens::classifyOperand("var") == OPERAND_MEMORY);
    assert(Tokens::classifyOperand("") == OPERAND_NONE);
}

void test_parse_sections_and_stack() {
    std::string source =
        ".model small\n"
        ".stack 100h\n"
        ".code\n"
        "; solo commento\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    assert(result.stackLines.size() == 1);
    assert(result.stackLines[0].size == 256);
    assert(result.codeLines.size() == 1);
    assert(result.codeLines[0].isComment == true);
    assert(result.codeLines[0].commentText == "solo commento");
}

void test_parse_unknownSection() {
    std::string source = ".foo\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_UNKNOWN_SECTION);
    assert(result.errors[0].lineNumber == 1);
}

void test_parse_codeOutsideSection() {
    std::string source = "MOV AX, BX\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_UNKNOWN_SECTION);
}

void test_parse_data_variants() {
    std::string source =
        ".data\n"
        "num DB 5\n"
        "uninit DW ?\n"
        "arr DB 1, 2, 3\n"
        "buf DB 10 DUP(0)\n"
        "msg DB \"ciao\", 0\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    assert(result.dataLines.size() == 5);

    assert(result.dataLines[0].name == "num");
    assert(result.dataLines[0].type == TYPE_DB);
    assert(result.dataLines[0].initValue == "5");
    assert(result.dataLines[0].isArray == false);
    assert(result.dataLines[0].isDup == false);

    assert(result.dataLines[1].name == "uninit");
    assert(result.dataLines[1].type == TYPE_DW);
    assert(result.dataLines[1].initValue == "?");

    assert(result.dataLines[2].name == "arr");
    assert(result.dataLines[2].isArray == true);
    assert(result.dataLines[2].elements.size() == 3);
    assert(result.dataLines[2].elements[1] == "2");

    assert(result.dataLines[3].name == "buf");
    assert(result.dataLines[3].isDup == true);
    assert(result.dataLines[3].dupCount == 10);
    assert(result.dataLines[3].dupValue == "0");

    assert(result.dataLines[4].name == "msg");
    assert(result.dataLines[4].isArray == true);
    assert(result.dataLines[4].elements.size() == 2);
    assert(result.dataLines[4].elements[0] == "\"ciao\"");
    assert(result.dataLines[4].kind == VALUE_STRING);
}

void test_parse_data_badDirective() {
    std::string source =
        ".data\n"
        "x DQ 1\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_BAD_DATA_DIRECTIVE);
    assert(result.dataLines.empty());
}

void test_parse_data_badArray() {
    std::string source =
        ".data\n"
        "arr DB 1,,2\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_BAD_ARRAY);
    assert(result.dataLines.empty());
}

void test_parse_code_variants() {
    std::string source =
        ".code\n"
        "start:\n"
        "MOV AX, BX\n"
        "INC CX\n"
        "loop1: ADD AX, 5\n"
        "NOP\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    assert(result.codeLines.size() == 5);

    assert(result.codeLines[0].isLabel == true);
    assert(result.codeLines[0].labelName == "start");
    assert(result.codeLines[0].opcode == OP_NONE);

    assert(result.codeLines[1].opcode == OP_MOV);
    assert(result.codeLines[1].operand1 == "AX");
    assert(result.codeLines[1].op1Type == OPERAND_REGISTER);
    assert(result.codeLines[1].operand2 == "BX");
    assert(result.codeLines[1].op2Type == OPERAND_REGISTER);

    assert(result.codeLines[2].opcode == OP_INC);
    assert(result.codeLines[2].operand1 == "CX");

    assert(result.codeLines[3].isLabel == true);
    assert(result.codeLines[3].labelName == "loop1");
    assert(result.codeLines[3].opcode == OP_ADD);
    assert(result.codeLines[3].op2Type == OPERAND_IMMEDIATE);

    assert(result.codeLines[4].opcode == OP_NOP);
}

void test_parse_code_unknownOpcode() {
    std::string source =
        ".code\n"
        "FOO AX, BX\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_UNKNOWN_OPCODE);
    assert(result.codeLines.empty());
}

void test_parse_code_missingOperand() {
    std::string source =
        ".code\n"
        "MOV AX\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_MISSING_OPERAND);
    assert(result.codeLines.empty());
}

void test_documentation_opcode() {
    Documentation::OpcodeDoc doc;
    assert(Documentation::lookupOpcode("MOV", doc) == true);
    assert(doc.mnemonic == "MOV");
    assert(doc.signature.empty() == false);
    assert(doc.description.empty() == false);
    assert(doc.resultHandling.empty() == false);
    assert(Documentation::lookupOpcode("mov", doc) == true);
    assert(Documentation::lookupOpcode("XYZ", doc) == false);
}

void test_documentation_register() {
    std::string note;
    assert(Documentation::lookupRegister("AX", note) == true);
    assert(note.empty() == false);
    assert(Documentation::lookupRegister("ax", note) == true);
    assert(Documentation::lookupRegister("ZZ", note) == false);
}

void test_documentation_directive() {
    std::string note;
    assert(Documentation::lookupDirective(".DATA", note) == true);
    assert(note.empty() == false);
    assert(Documentation::lookupDirective("DB", note) == true);
    assert(Documentation::lookupDirective(".foo", note) == false);
}

void test_documentation_allOpcodes_count() {
    std::vector<std::string> all = Tokens::allMnemonics();
    for (size_t index = 0; index < all.size(); index = index + 1) {
        Documentation::OpcodeDoc doc;
        assert(Documentation::lookupOpcode(all[index], doc) == true);
        assert(doc.example.empty() == false);
        assert(doc.flags.empty() == false);
    }
}

void test_intellisense_wordAtColumn() {
    assert(Intellisense::wordAtColumn("MOV AX, BX", 0) == "MOV");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 2) == "MOV");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 3) == "MOV");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 4) == "AX");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 6) == "AX");
    assert(Intellisense::wordAtColumn("", 0) == "");
    assert(Intellisense::wordAtColumn("MOV  AX", 3) == "MOV");
    assert(Intellisense::wordAtColumn(".data", 5) == ".data");
}

void test_intellisense_lookup_opcode() {
    Intellisense::Suggestion s = Intellisense::lookup("ADD");
    assert(s.kind == Intellisense::SUGGESTION_OPCODE);
    assert(s.opcodeDoc.mnemonic == "ADD");
}

void test_intellisense_lookup_prefix() {
    Intellisense::Suggestion s = Intellisense::lookup("AD");
    assert(s.kind == Intellisense::SUGGESTION_OPCODE_LIST);
    bool hasAdd = false;
    bool hasAdc = false;
    for (size_t index = 0; index < s.matches.size(); index = index + 1) {
        if (s.matches[index] == "ADD") {
            hasAdd = true;
        }
        if (s.matches[index] == "ADC") {
            hasAdc = true;
        }
    }
    assert(hasAdd == true);
    assert(hasAdc == true);
}

void test_intellisense_lookup_register() {
    Intellisense::Suggestion s = Intellisense::lookup("AX");
    assert(s.kind == Intellisense::SUGGESTION_REGISTER);
    assert(s.note.empty() == false);
}

void test_intellisense_lookup_directive() {
    Intellisense::Suggestion s = Intellisense::lookup(".data");
    assert(s.kind == Intellisense::SUGGESTION_DIRECTIVE);
}

void test_intellisense_lookup_unknown() {
    Intellisense::Suggestion s = Intellisense::lookup("zzz");
    assert(s.kind == Intellisense::SUGGESTION_NONE);
}

void test_intellisense_lookup_empty() {
    Intellisense::Suggestion s = Intellisense::lookup("");
    assert(s.kind == Intellisense::SUGGESTION_NONE);
}

void test_registers_word_roundtrip() {
    MachineState state;
    Registers::write16(state, "AX", 0x1234);
    assert(Registers::read16(state, "AX") == 0x1234);
    assert(Registers::read8(state, "AH") == 0x12);
    assert(Registers::read8(state, "AL") == 0x34);
}

void test_registers_byte_updates_word() {
    MachineState state;
    Registers::write16(state, "AX", 0x0000);
    Registers::write8(state, "AL", 0xFF);
    assert(Registers::read16(state, "AX") == 0x00FF);
    Registers::write8(state, "AH", 0x12);
    assert(Registers::read16(state, "AX") == 0x12FF);
}

void test_registers_classification() {
    assert(Registers::is8BitRegister("AL") == true);
    assert(Registers::is8BitRegister("AX") == false);
    assert(Registers::is16BitRegister("SI") == true);
    assert(Registers::is16BitRegister("AH") == false);
}

void test_memory_push_pop() {
    MachineState state;
    state.stack.assign(256, 0);
    state.sp = 256;
    Memory::pushWord(state, 0x1234);
    assert(state.sp == 254);
    assert(state.stack[254] == 0x34);
    assert(state.stack[255] == 0x12);
    uint16_t value = Memory::popWord(state);
    assert(value == 0x1234);
    assert(state.sp == 256);
}

void test_memory_variable_word() {
    MachineState state;
    Variable var;
    var.name = "num";
    var.offset = 0;
    var.type = TYPE_DW;
    var.bytes.push_back(0x00);
    var.bytes.push_back(0x00);
    state.variables.push_back(var);
    Memory::writeVarWord(state, "num", 0xABCD);
    assert(Memory::readVarWord(state, "num") == 0xABCD);
    assert(state.variables[0].bytes[0] == 0xCD);
    assert(state.variables[0].bytes[1] == 0xAB);
}

void test_memory_variable_byte() {
    MachineState state;
    Variable var;
    var.name = "ch";
    var.offset = 0;
    var.type = TYPE_DB;
    var.bytes.push_back(0x00);
    state.variables.push_back(var);
    Memory::writeVarByte(state, "ch", 0x41);
    assert(Memory::readVarByte(state, "ch") == 0x41);
}

void test_memory_find_by_offset() {
    MachineState state;
    Variable first;
    first.name = "a";
    first.offset = 0;
    first.type = TYPE_DB;
    first.bytes.assign(3, 0);
    Variable second;
    second.name = "b";
    second.offset = 3;
    second.type = TYPE_DW;
    second.bytes.assign(2, 0);
    state.variables.push_back(first);
    state.variables.push_back(second);
    int index = -1;
    assert(Memory::findVariableByOffset(state, 4, index) == true);
    assert(index == 1);
    assert(Memory::findVariableByOffset(state, 99, index) == false);
}

void test_operands_parse_decimal() {
    int value = -1;
    assert(Operands::parseNumber("42", value) == true);
    assert(value == 42);
    assert(Operands::parseNumber("-7", value) == true);
    assert(value == -7);
}

void test_operands_parse_hex() {
    int value = -1;
    assert(Operands::parseNumber("0Ah", value) == true);
    assert(value == 10);
    assert(Operands::parseNumber("100h", value) == true);
    assert(value == 256);
}

void test_operands_parse_binary() {
    int value = -1;
    assert(Operands::parseNumber("1010b", value) == true);
    assert(value == 10);
}

void test_operands_parse_char() {
    int value = -1;
    assert(Operands::parseNumber("'A'", value) == true);
    assert(value == 65);
}

void test_operands_parse_invalid() {
    int value = -1;
    assert(Operands::parseNumber("xyz", value) == false);
    assert(Operands::parseNumber("", value) == false);
}

void test_flags_zero_sign() {
    MachineState state;
    Flags::updateZeroSignParity(state, 0, false);
    assert(state.zeroFlag == true);
    assert(state.signFlag == false);
    Flags::updateZeroSignParity(state, 0x8000, false);
    assert(state.zeroFlag == false);
    assert(state.signFlag == true);
}

void test_flags_add_carry() {
    MachineState state;
    assert(Flags::add(state, 0xFFFF, 0x0001, 0, false) == 0);
    assert(state.carryFlag == true);
    assert(state.zeroFlag == true);
    assert(Flags::add(state, 1, 2, 0, false) == 3);
    assert(state.carryFlag == false);
}

void test_flags_sub_borrow() {
    MachineState state;
    assert(Flags::subtract(state, 0, 1, 0, false) == 0xFFFF);
    assert(state.carryFlag == true);
    assert(state.signFlag == true);
    assert(Flags::subtract(state, 5, 5, 0, false) == 0);
    assert(state.carryFlag == false);
    assert(state.zeroFlag == true);
}

void test_flags_clear_carry_overflow() {
    MachineState state;
    state.carryFlag = true;
    state.overflowFlag = true;
    Flags::clearCarryOverflow(state);
    assert(state.carryFlag == false);
    assert(state.overflowFlag == false);
}

void test_operands_read_register() {
    MachineState state;
    Registers::write16(state, "BX", 0x00AA);
    assert(Operands::readOperand(state, "BX", OPERAND_REGISTER) == 0x00AA);
    Registers::write8(state, "CL", 0x05);
    assert(Operands::readOperand(state, "CL", OPERAND_REGISTER) == 5);
}

void test_operands_read_immediate() {
    MachineState state;
    assert(Operands::readOperand(state, "10", OPERAND_IMMEDIATE) == 10);
    assert(Operands::readOperand(state, "0Fh", OPERAND_IMMEDIATE) == 15);
}

void test_operands_write_register() {
    MachineState state;
    Operands::writeOperand(state, "AX", OPERAND_REGISTER, 0x1234);
    assert(Registers::read16(state, "AX") == 0x1234);
    Operands::writeOperand(state, "AL", OPERAND_REGISTER, 0x99);
    assert(Registers::read8(state, "AL") == 0x99);
}

void test_operands_read_write_memory() {
    MachineState state;
    Variable var;
    var.name = "num";
    var.offset = 0;
    var.type = TYPE_DW;
    var.bytes.assign(2, 0);
    state.variables.push_back(var);
    Operands::writeOperand(state, "num", OPERAND_MEMORY, 0x0102);
    assert(Operands::readOperand(state, "num", OPERAND_MEMORY) == 0x0102);
}

void test_operands_word_array_arithmetic() {
    MachineState state;
    Variable vett;
    vett.name = "VETT";
    vett.offset = 0;
    vett.type = TYPE_DW;
    vett.bytes.clear();
    vett.bytes.push_back(0x11);
    vett.bytes.push_back(0x11);
    vett.bytes.push_back(0x22);
    vett.bytes.push_back(0x22);
    vett.bytes.push_back(0x33);
    vett.bytes.push_back(0x33);
    state.variables.push_back(vett);

    assert(Operands::readOperand(state, "VETT", OPERAND_MEMORY) == 0x1111);
    assert(Operands::readOperand(state, "VETT+2", OPERAND_MEMORY) == 0x2222);
    assert(Operands::readOperand(state, "[VETT+4]", OPERAND_INDEXED) == 0x3333);
    assert(Operands::readOperand(state, "VETT[4]", OPERAND_INDEXED) == 0x3333);

    Operands::writeOperand(state, "VETT+2", OPERAND_MEMORY, 0xABCD);
    assert(Operands::readOperand(state, "VETT+2", OPERAND_MEMORY) == 0xABCD);
    assert(Operands::readOperand(state, "VETT", OPERAND_MEMORY) == 0x1111);
}

void test_operands_byte_array_arithmetic() {
    MachineState state;
    Variable buffer;
    buffer.name = "BUF";
    buffer.offset = 10;
    buffer.type = TYPE_DB;
    buffer.bytes.clear();
    buffer.bytes.push_back(0x0A);
    buffer.bytes.push_back(0x0B);
    buffer.bytes.push_back(0x0C);
    state.variables.push_back(buffer);

    assert(Operands::readOperand(state, "BUF", OPERAND_MEMORY) == 0x0A);
    assert(Operands::readOperand(state, "BUF+1", OPERAND_MEMORY) == 0x0B);
    assert(Operands::readOperand(state, "BUF+2", OPERAND_MEMORY) == 0x0C);

    Operands::writeOperand(state, "BUF+1", OPERAND_MEMORY, 0x77);
    assert(Operands::readOperand(state, "BUF+1", OPERAND_MEMORY) == 0x77);
}

void test_executor_mov_to_array_element() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "VET DW 1111h, 2222h, 3333h\n"
        ".code\n"
        "MOV AX, 5\n"
        "MOV VET+2, AX\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &state = Executor::current(ctx);
    int idx = 0;
    assert(Memory::findVariable(state, "VET", idx) == true);
    const Variable &vett = state.variables[idx];
    int element0 = (int)vett.bytes[0] | ((int)vett.bytes[1] << 8);
    int element1 = (int)vett.bytes[2] | ((int)vett.bytes[3] << 8);
    assert(element0 == 0x1111);
    assert(element1 == 5);
}

void test_executor_mov_to_array_element_uninit() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "VET DW 5, 0\n"
        ".code\n"
        "MOV AX, 5\n"
        "MOV VET+2, AX\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &state = Executor::current(ctx);
    int idx = 0;
    assert(Memory::findVariable(state, "VET", idx) == true);
    const Variable &vett = state.variables[idx];
    int element0 = (int)vett.bytes[0] | ((int)vett.bytes[1] << 8);
    int element1 = (int)vett.bytes[2] | ((int)vett.bytes[3] << 8);
    assert(element0 == 5);
    assert(element1 == 5);
}

void test_executor_mov_to_array_element_multi() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "VET DW 5, 7, 3, 4, 3\n"
        ".code\n"
        "MOV AX, 5\n"
        "MOV VET+2, AX\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &state = Executor::current(ctx);
    int idx = 0;
    assert(Memory::findVariable(state, "VET", idx) == true);
    const Variable &vett = state.variables[idx];
    int element0 = (int)vett.bytes[0] | ((int)vett.bytes[1] << 8);
    int element1 = (int)vett.bytes[2] | ((int)vett.bytes[3] << 8);
    int element2 = (int)vett.bytes[4] | ((int)vett.bytes[5] << 8);
    assert(element0 == 5);
    assert(element1 == 5);
    assert(element2 == 3);
}

void test_executor_init_loads_variables() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "num DB 5\n"
        "word1 DW 0ABCDh\n"
        ".code\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(ctx.history.size() == 1);
    const MachineState& state = Executor::current(ctx);
    assert(state.variables.size() == 2);
    assert(state.variables[0].name == "num");
    assert(state.variables[0].offset == 0);
    assert(state.variables[0].bytes.size() == 1);
    assert(state.variables[0].bytes[0] == 5);
    assert(state.variables[1].name == "word1");
    assert(state.variables[1].offset == 1);
    assert(state.variables[1].bytes.size() == 2);
    assert(state.variables[1].bytes[0] == 0xCD);
    assert(state.variables[1].bytes[1] == 0xAB);
}

void test_executor_init_state_defaults() {
    ParseResult result = Parser::parseSource(".code\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    const MachineState& state = Executor::current(ctx);
    assert(state.ax == 0);
    assert(state.halted == false);
    assert(state.sp == state.stack.size());
    assert(state.currentInstruction == 0);
}

void test_executor_init_labels() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 1\n"
        "done: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(ctx.labels.find("DONE") != ctx.labels.end());
    assert(ctx.labels["DONE"] == 1);
}

void test_executor_stepback_at_start() {
    ParseResult result = Parser::parseSource(".code\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(Executor::stepBack(ctx) == false);
    assert(ctx.history.size() == 1);
}

void test_executor_mov() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nMOV BX, AX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 5);
    assert(Registers::read16(state, "BX") == 5);
}

void test_executor_xchg() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nMOV BX, 2\nXCHG AX, BX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 2);
    assert(Registers::read16(state, "BX") == 1);
}

void test_executor_push_pop() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1234h\nPUSH AX\nMOV AX, 0\nPOP BX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 0x1234);
}

void test_executor_pop_empty_stack_halts() {
    ParseResult result = Parser::parseSource(".code\nPOP AX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(state.outputBuffer.find("stack") != std::string::npos);
}

void test_executor_ret_empty_stack_halts() {
    ParseResult result = Parser::parseSource(".code\nRET\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(state.outputBuffer.find("stack") != std::string::npos);
}

void test_executor_div_by_zero_message() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 10\nMOV BL, 0\nDIV BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(state.outputBuffer.find("divisione") != std::string::npos);
}

void test_executor_lea() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "first DB 0\n"
        "second DB 0\n"
        ".code\n"
        "LEA BX, second\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 1);
}

void test_executor_add() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nADD AX, 3\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
    assert(state.zeroFlag == false);
    assert(state.carryFlag == false);
}

void test_executor_sub_to_zero() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nSUB AX, 5\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0);
    assert(state.zeroFlag == true);
}

void test_executor_sub_below_zero() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 0\nSUB AX, 1\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0xFFFF);
    assert(state.carryFlag == true);
    assert(state.signFlag == true);
}

void test_executor_inc_dec() {
    ParseResult result = Parser::parseSource(".code\nMOV CX, 10\nINC CX\nDEC CX\nDEC CX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "CX") == 9);
}

void test_executor_cmp_sets_flags_not_dest() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 7\nCMP AX, 7\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 7);
    assert(state.zeroFlag == true);
}

void test_executor_mul_byte() {
    ParseResult result = Parser::parseSource(".code\nMOV AL, 4\nMOV BL, 5\nMUL BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 20);
}

void test_executor_mul_word() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1000\nMOV BX, 3\nMUL BX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 3000);
    assert(Registers::read16(state, "DX") == 0);
}

void test_executor_div_byte() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 23\nMOV BL, 5\nDIV BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == 4);
    assert(Registers::read8(state, "AH") == 3);
}

void test_executor_idiv_negative() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 0\nSUB AX, 20\nMOV BL, 5\nIDIV BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert((int8_t)Registers::read8(state, "AL") == -4);
}

void test_executor_push_full_stack_halts() {
    ParseResult result = Parser::parseSource(".stack 4\n.code\nPUSH AX\nPUSH AX\nPUSH AX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(state.outputBuffer.find("pieno") != std::string::npos);
}

void test_executor_div_overflow_message() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 65535\nMOV BL, 1\nDIV BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(state.outputBuffer.find("overflow") != std::string::npos);
}

void test_executor_and() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 12\nAND AX, 10\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
    assert(state.carryFlag == false);
    assert(state.overflowFlag == false);
}

void test_executor_or_xor() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 12\nOR AX, 1\nXOR AX, 13\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0);
    assert(state.zeroFlag == true);
}

void test_executor_not() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 0\nNOT AX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0xFFFF);
}

void test_executor_test_keeps_dest() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 8\nTEST AX, 8\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
    assert(state.zeroFlag == false);
}

void test_executor_shl() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nSHL AX, 3\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
}

void test_executor_shr() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 8\nSHR AX, 2\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 2);
}

void test_executor_rol() {
    ParseResult result = Parser::parseSource(".code\nMOV AL, 81h\nROL AL, 1\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == 0x03);
    assert(state.carryFlag == true);
}

void test_executor_ror() {
    ParseResult result = Parser::parseSource(".code\nMOV AL, 01h\nROR AL, 1\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == 0x80);
    assert(state.carryFlag == true);
}

void test_executor_jmp() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 1\n"
        "JMP fine\n"
        "MOV AX, 99\n"
        "fine: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 1);
}

void test_executor_je_taken() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 5\n"
        "CMP AX, 5\n"
        "JE uguale\n"
        "MOV BX, 1\n"
        "JMP fine\n"
        "uguale: MOV BX, 2\n"
        "fine: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 2);
}

void test_executor_jne_not_taken() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 5\n"
        "CMP AX, 5\n"
        "JNE diverso\n"
        "MOV BX, 7\n"
        "JMP fine\n"
        "diverso: MOV BX, 8\n"
        "fine: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 7);
}

void test_executor_loop() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV CX, 3\n"
        "MOV AX, 0\n"
        "ancora: INC AX\n"
        "LOOP ancora\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 3);
    assert(Registers::read16(state, "CX") == 0);
}

void test_executor_call_ret() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 1\n"
        "CALL imposta\n"
        "INC AX\n"
        "HLT\n"
        "imposta: MOV BX, 7\n"
        "RET\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 2);
    assert(Registers::read16(state, "BX") == 7);
}

void test_executor_hlt_stops() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nHLT\nMOV AX, 99\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(Registers::read16(state, "AX") == 1);
}

void test_executor_int_print_string() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "msg DB \"Ciao\", '$'\n"
        ".code\n"
        "LEA DX, msg\n"
        "MOV AH, 9\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.outputBuffer == "Ciao");
    assert(state.halted == true);
}

void test_executor_int_print_char() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV DL, 'X'\n"
        "MOV AH, 2\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.outputBuffer == "X");
}

void test_executor_int_read_char() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AH, 1\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    ctx.history[0].inputBuffer = "Z";
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == (uint8_t)'Z');
}

void test_executor_int_terminate() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n"
        "MOV AX, 99\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(Registers::read16(state, "AX") != 99);
}

void test_executor_int_waiting_for_input() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AH, 1\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    bool progressed = Executor::step(ctx);
    const MachineState& state = Executor::current(ctx);
    assert(progressed == false);
    assert(state.waitingForInput == true);
    assert(state.halted == false);
}

void test_executor_history_growth_and_stepback() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nMOV AX, 2\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(ctx.history.size() == 1);
    assert(Executor::current(ctx).ax == 0);
    Executor::step(ctx);
    assert(ctx.history.size() == 2);
    assert(Executor::current(ctx).ax == 1);
    Executor::step(ctx);
    assert(ctx.history.size() == 3);
    assert(Executor::current(ctx).ax == 2);
    bool back = Executor::stepBack(ctx);
    assert(back == true);
    assert(ctx.history.size() == 2);
    assert(Executor::current(ctx).ax == 1);
}

void test_executor_reset_restores_initial() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nMOV BX, 6\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    Executor::reset(ctx);
    assert(ctx.history.size() == 1);
    const MachineState& state = Executor::current(ctx);
    assert(state.ax == 0);
    assert(state.bx == 0);
    assert(Executor::stepBack(ctx) == false);
}

void test_executor_stepback_restores_memory() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "num DW 0\n"
        ".code\n"
        "MOV AX, 42\n"
        "MOV num, AX\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    assert(Memory::readVarWord(Executor::current(ctx), "num") == 42);
    Executor::stepBack(ctx);
    assert(Memory::readVarWord(Executor::current(ctx), "num") == 0);
}

void test_settings_round_trip() {
    AppState original;
    initAppState(original);
    original.themeMode = THEME_LIGHT;
    original.accentR = 0.10f;
    original.accentG = 0.20f;
    original.accentB = 0.30f;
    original.encoding = ENC_BIN;
    original.autoPlaySpeed = 7.5f;
    original.splitMainRegisters = true;

    std::string text = Settings::serialize(original);

    AppState restored;
    initAppState(restored);
    Settings::deserialize(restored, text);

    assert(restored.themeMode == THEME_LIGHT);
    assert(restored.encoding == ENC_BIN);
    assert(restored.splitMainRegisters == true);
    assert(std::fabs(restored.accentR - 0.10f) < 0.001f);
    assert(std::fabs(restored.accentG - 0.20f) < 0.001f);
    assert(std::fabs(restored.accentB - 0.30f) < 0.001f);
    assert(std::fabs(restored.autoPlaySpeed - 7.5f) < 0.001f);
}

void test_settings_malformed_ignored() {
    AppState state;
    initAppState(state);
    std::string text = "garbage line\nthemeMode=1\n=bad\nnokeyvalue\naccentR=0.42\n";
    Settings::deserialize(state, text);

    assert(state.themeMode == THEME_LIGHT);
    assert(std::fabs(state.accentR - 0.42f) < 0.001f);
}

int main() {
    test_initAppState_defaults();
    test_settings_round_trip();
    test_settings_malformed_ignored();
    test_appScreen_hasExecutor();
    test_valueformat_byte_hex();
    test_valueformat_word_hex();
    test_valueformat_decimal();
    test_valueformat_binary();
    test_valueformat_text_printable();
    test_valueformat_text_nonprintable();
    test_valueformat_text_word_memory_order();
    test_valueformat_register_text_falls_back_to_hex();
    test_dataView_typeName();
    test_dataView_typeWidth();
    test_dataView_singleByte();
    test_dataView_wordArray();
    test_dataView_dwordArray();
    test_dataView_residualBytes();
    test_formatDword_hex();
    test_formatDword_dec();
    test_formatDword_bin();
    test_formatDword_text();
    test_autoplay_one_step_at_one_ips();
    test_autoplay_two_steps_at_two_ips();
    test_autoplay_accumulates_below_threshold();
    test_autoplay_zero_speed_no_steps();
    test_macro_no_params();
    test_macro_with_params();
    test_macro_whole_word_substitution();
    test_macro_multiple_calls();
    test_macro_nested();
    test_macro_endm_without_macro();
    test_macro_unterminated();
    test_parse_standard_directives_no_errors();
    test_parse_unknown_directive_still_errors();
    test_parse_macro_expanded_in_code();
    test_codeline_has_line_number();
    test_semantics_parse_decimal_and_sign();
    test_semantics_parse_hex_bin_char();
    test_semantics_parse_rejects_symbol();
    test_semantics_fits_in_type();
    test_semantics_register_width();
    test_overflow_data_db_too_big();
    test_overflow_data_db_ok();
    test_overflow_data_dw_too_big();
    test_overflow_data_negative_ok();
    test_overflow_data_array_element();
    test_validate_undefined_variable();
    test_validate_declared_variable_ok();
    test_validate_undefined_label();
    test_validate_declared_label_ok();
    test_validate_segment_symbol_ok();
    test_validate_offset_variable_ok();
    test_validate_indexed_base_variable();
    test_validate_array_arithmetic_ok();
    test_overflow_code_mov_al_too_big();
    test_overflow_code_mov_ax_too_big();
    test_overflow_code_mov_al_ok();
    test_overflow_code_mov_ax_ok();
    test_overflow_code_mov_var_byte();
    test_runtime_overflow_add_note();
    test_runtime_overflow_absent_when_no_overflow();
    test_registers_segment_roundtrip();
    test_executor_atdata_into_ds();
    test_executor_push_pop_segment();
    test_executor_int08_reads_char_no_echo();
    test_executor_int08_waits_when_empty();
    test_registers_word_roundtrip();
    test_registers_byte_updates_word();
    test_registers_classification();
    test_memory_push_pop();
    test_memory_variable_word();
    test_memory_variable_byte();
    test_memory_find_by_offset();
    test_operands_parse_decimal();
    test_operands_parse_hex();
    test_operands_parse_binary();
    test_operands_parse_char();
    test_operands_parse_invalid();
    test_flags_zero_sign();
    test_flags_add_carry();
    test_flags_sub_borrow();
    test_flags_clear_carry_overflow();
    test_operands_read_register();
    test_operands_read_immediate();
    test_operands_write_register();
    test_operands_read_write_memory();
    test_operands_word_array_arithmetic();
    test_operands_byte_array_arithmetic();
    test_executor_mov_to_array_element();
    test_executor_mov_to_array_element_uninit();
    test_executor_mov_to_array_element_multi();
    test_executor_init_loads_variables();
    test_executor_init_state_defaults();
    test_executor_init_labels();
    test_executor_stepback_at_start();
    test_executor_mov();
    test_executor_xchg();
    test_executor_push_pop();
    test_executor_pop_empty_stack_halts();
    test_executor_ret_empty_stack_halts();
    test_executor_div_by_zero_message();
    test_executor_lea();
    test_executor_add();
    test_executor_sub_to_zero();
    test_executor_sub_below_zero();
    test_executor_inc_dec();
    test_executor_cmp_sets_flags_not_dest();
    test_executor_mul_byte();
    test_executor_mul_word();
    test_executor_div_byte();
    test_executor_push_full_stack_halts();
    test_executor_div_overflow_message();
    test_executor_idiv_negative();
    test_executor_and();
    test_executor_or_xor();
    test_executor_not();
    test_executor_test_keeps_dest();
    test_executor_shl();
    test_executor_shr();
    test_executor_rol();
    test_executor_ror();
    test_executor_jmp();
    test_executor_je_taken();
    test_executor_jne_not_taken();
    test_executor_loop();
    test_executor_call_ret();
    test_executor_hlt_stops();
    test_executor_int_print_string();
    test_executor_int_print_char();
    test_executor_int_read_char();
    test_executor_int_terminate();
    test_executor_int_waiting_for_input();
    test_executor_history_growth_and_stepback();
    test_executor_reset_restores_initial();
    test_executor_stepback_restores_memory();
    test_documentation_opcode();
    test_documentation_register();
    test_documentation_directive();
    test_documentation_allOpcodes_count();
    test_intellisense_wordAtColumn();
    test_intellisense_lookup_opcode();
    test_intellisense_lookup_prefix();
    test_intellisense_lookup_register();
    test_intellisense_lookup_directive();
    test_intellisense_lookup_unknown();
    test_intellisense_lookup_empty();
    test_parse_sections_and_stack();
    test_parse_unknownSection();
    test_parse_codeOutsideSection();
    test_parse_data_variants();
    test_parse_data_badDirective();
    test_parse_data_badArray();
    test_parse_code_variants();
    test_parse_code_unknownOpcode();
    test_parse_code_missingOperand();
    test_trim();
    test_toUpper();
    test_stripComment();
    test_splitByComma();
    test_isRegister();
    test_lookupOpCode();
    test_expectedOperandCount();
    test_classifyValue();
    test_classifyOperand();
    test_writeThenRead_roundTrip();
    test_readMissingFile_returnsFalse();
    test_requestNew_whenModified_opensDialog();
    test_requestNew_whenClean_noDialog();
    test_requestOpen_whenModified_opensDialog();
    test_requestQuit_whenClean_noDialog();
    test_executePending_quit_setsConfirmedQuit();
    runEngineTests();
    printf("All tests passed.\n");
    return 0;
}
