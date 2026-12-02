#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <string>
#include "parser/Parser.h"
#include "executor/Executor.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include "app/Examples.h"
#include "flow/Flowchart.h"

namespace
{
    ParseResult parseOk(const std::string &source)
    {
        ParseResult result = Parser::parseSource(source);
        for (size_t index = 0; index < result.errors.size(); index = index + 1)
        {
            std::fprintf(stderr, "riga %d: %s\n", result.errors[index].lineNumber, result.errors[index].message.c_str());
        }
        assert(result.errors.empty());
        return result;
    }

    bool hasError(const std::string &source, const std::string &fragment)
    {
        ParseResult result = Parser::parseSource(source);
        for (size_t index = 0; index < result.errors.size(); index = index + 1)
        {
            if (result.errors[index].message.find(fragment) != std::string::npos)
            {
                return true;
            }
        }
        return false;
    }

    MachineState runProgram(ExecutionContext &ctx, const std::string &source, const std::string &input)
    {
        Executor::init(ctx, parseOk(source));
        ctx.history.back().inputBuffer = input;
        Executor::run(ctx, 10000);
        return Executor::current(ctx);
    }

    MachineState runProgram(const std::string &source)
    {
        ExecutionContext ctx;
        return runProgram(ctx, source, "");
    }

    std::string code(const std::string &body)
    {
        return ".data\nvar1 DW 0\n.code\n" + body + "\nmov ah, 4Ch\nint 21h\n";
    }

    void test_constant_expressions_are_computed()
    {
        MachineState state = runProgram(
            ".data\nN EQU 5\nM EQU (N+1)*2\ntab DB 10 DUP(0)\n.code\n"
            "mov ax, @data\nmov ds, ax\n"
            "mov ax, 10+5\nmov bx, N*2\nmov cx, M\nmov dl, 'a'+1\nmov dh, -2*3\n"
            "mov si, OFFSET tab + 2*2\nmov byte ptr [si-1*1], 7\nmov al, tab[N-2]\n"
            "mov ah, 4Ch\nint 21h\n");
        assert(state.bx == 10 && state.cx == 12);
        assert(state.dx == 0xFA62);
        assert(state.si == 4);
        assert((state.ax & 0xFF) == 7);
        ExecutionContext ctx;
        runProgram(ctx, code("mov ax, 100/7\nmov bx, 100 MOD 7\nmov cx, (2+3)*(4-1)"), "");
        assert((Executor::current(ctx).ax & 0xFF) == 14 && Executor::current(ctx).bx == 2 && Executor::current(ctx).cx == 15);
    }

    void test_location_counter_in_equ()
    {
        MachineState state = runProgram(
            ".data\nmsg DB 'Ciao, mondo!'\nLUNG EQU $ - msg\ntab DW 1, 2, 3\nNTAB = ($ - tab) / 2\n.code\n"
            "mov ax, @data\nmov ds, ax\nmov cx, LUNG\nmov dx, NTAB\nmov ah, 4Ch\nint 21h\n");
        assert(state.cx == 12);
        assert(state.dx == 3);
    }

    void test_nested_dup_and_word_strings()
    {
        MachineState state = runProgram(
            ".data\ntab DB 2 DUP(1, 2 DUP(7))\ndopo DB 9\nw DW 'AB'\n.code\n"
            "mov ax, @data\nmov ds, ax\nmov al, tab[2]\nmov ah, tab[3]\nmov bl, dopo\nmov cx, w\nmov ah, 4Ch\nint 21h\n");
        assert((state.ax & 0xFF) == 7);
        assert((state.bx & 0xFF) == 9);
        assert(state.cx == 0x4142);
        assert(state.variables[0].bytes.size() == 6);
    }

    void test_data_holds_offsets_of_variables()
    {
        MachineState state = runProgram(
            ".data\nmsg1 DB 'A$'\ntabella DW msg1, OFFSET msg2\nmsg2 DB 'B$'\n.code\n"
            "mov ax, @data\nmov ds, ax\nmov dx, tabella[2]\nmov ah, 09h\nint 21h\nmov ah, 4Ch\nint 21h\n");
        assert(state.outputBuffer == "B");
        assert(hasError(".data\nx DW pippo\n.code\nhlt\n", "Valore non valido"));
        assert(hasError(".code\nmov ax, 5+pippo\nhlt\n", "pippo"));
    }

    void test_overflow_note_stays_out_of_output()
    {
        MachineState state = runProgram(code("mov al, 127\nadd al, 1\nmov dl, al\nmov ah, 02h\nint 21h"));
        assert(state.outputBuffer == "\x80");
        ExecutionContext ctx;
        Executor::init(ctx, parseOk(code("mov al, 100\nmov bl, 3\nmul bl")));
        Executor::step(ctx);
        Executor::step(ctx);
        Executor::step(ctx);
        // MUL setting OF is not an error: no note.
        assert(Executor::current(ctx).overflowFlag && Executor::current(ctx).notice.empty());
    }

    void test_source_text_keeps_constant_names()
    {
        ParseResult result = parseOk(".data\nQUANTI EQU 5\n.code\nmov cx, QUANTI\nhlt\n");
        assert(result.codeLines[0].sourceText.find("QUANTI") != std::string::npos);
        assert(result.codeLines[0].operand2 == "5");
    }

    void test_full_segment_definitions()
    {
        std::string source =
            "PILA SEGMENT STACK\n"
            "    DW 64 DUP(?)\n"
            "PILA ENDS\n"
            "DATI SEGMENT\n"
            "    msg DB 'ok$'\n"
            "    LUNG EQU $ - msg\n"
            "DATI ENDS\n"
            "CODICE SEGMENT\n"
            "    ASSUME CS:CODICE, DS:DATI, SS:PILA\n"
            "inizio:\n"
            "    mov ax, DATI\n"
            "    mov ds, ax\n"
            "    mov dx, OFFSET msg\n"
            "    mov ah, 09h\n"
            "    int 21h\n"
            "    mov cx, LUNG\n"
            "    mov ah, 4Ch\n"
            "    int 21h\n"
            "CODICE ENDS\n"
            "END inizio\n";
        ExecutionContext ctx;
        Executor::init(ctx, parseOk(source));
        assert(Executor::current(ctx).sp == 128);
        Executor::run(ctx, 1000);
        const MachineState &state = Executor::current(ctx);
        assert(state.outputBuffer == "ok");
        assert(state.cx == 3);
        assert(state.ds == 0x2000);
    }

    void test_bad_values_are_reported()
    {
        assert(hasError(".code\nmov ax, 99999999999999999999\nhlt\n", "Valore non valido"));
        assert(hasError(".data\nmsg DB 'ciao\n.code\nhlt\n", "Stringa non chiusa"));
        assert(hasError(".data\nx DB 70000 DUP(0)\n.code\nhlt\n", "64 KB"));
        assert(hasError(".data\nx DW 40000 DUP(1)\n.code\nhlt\n", "64 KB"));
        assert(hasError(".data\nx DB 300 DUP(300 DUP(300 DUP(0)))\n.code\nhlt\n", "troppo grande"));
        MachineState state = runProgram(code("mov ax, 'ab'+1"));
        assert(state.ax == 0x4C63);
    }

    void test_offset_prints_string()
    {
        MachineState state = runProgram(".data\nprima DB 'xx'\nmsg DB 'Ciao$'\n.code\nmov ax, @data\nmov ds, ax\nmov dx, offset msg\nmov ah, 09h\nint 21h\nmov ah, 4Ch\nint 21h\n");
        assert(state.outputBuffer == "Ciao");
        assert(state.halted);
    }

    void test_print_string_without_dollar_is_error()
    {
        MachineState state = runProgram(".data\nmsg DB 'Ciao'\n.code\nmov dx, offset msg\nmov ah, 09h\nint 21h\nmov ah, 4Ch\nint 21h\n");
        assert(state.outputBuffer.find("'$'") != std::string::npos);
    }

    void test_proc_call_and_end_entry()
    {
        std::string source =
            ".code\n"
            "raddoppia PROC\n"
            "  add ax, ax\n"
            "  ret\n"
            "raddoppia ENDP\n"
            "main PROC\n"
            "  mov ax, 21\n"
            "  call raddoppia\n"
            "  mov ah, 4Ch\n"
            "  int 21h\n"
            "main ENDP\n"
            "END main\n";
        MachineState state = runProgram(source);
        assert((state.ax & 0xFF) == 42);
        assert(state.outputBuffer.find("Errore") == std::string::npos);
    }

    void test_end_with_unknown_label_is_error()
    {
        assert(hasError(".code\nnop\nEND pippo\n", "END"));
    }

    void test_bp_reads_stack_parameter()
    {
        std::string source =
            ".code\n"
            "start:\n"
            "  mov ax, 7\n"
            "  push ax\n"
            "  call leggi\n"
            "  mov ah, 4Ch\n"
            "  int 21h\n"
            "leggi PROC\n"
            "  push bp\n"
            "  mov bp, sp\n"
            "  mov bx, [bp+4]\n"
            "  pop bp\n"
            "  ret 2\n"
            "leggi ENDP\n"
            "END start\n";
        MachineState state = runProgram(source);
        assert(state.bx == 7);
        assert(state.sp == state.stack.size());
    }

    void test_byte_store_through_register_writes_one_byte()
    {
        MachineState state = runProgram(".data\nbuf DB 1, 2, 3\n.code\nmov bx, offset buf\nmov al, 9\nmov [bx], al\nmov ah, 4Ch\nint 21h\n");
        assert(state.variables[0].bytes[0] == 9);
        assert(state.variables[0].bytes[1] == 2);
    }

    void test_ptr_sizes()
    {
        MachineState state = runProgram(".data\nbuf DB 0, 0, 0\n.code\nmov bx, offset buf\nmov byte ptr [bx], 5\nmov word ptr [bx+1], 0102h\nmov ah, 4Ch\nint 21h\n");
        assert(state.variables[0].bytes[0] == 5);
        assert(state.variables[0].bytes[1] == 2);
        assert(state.variables[0].bytes[2] == 1);
    }

    void test_word_across_two_variables()
    {
        MachineState state = runProgram(".data\na DB 34h\nb DB 12h\n.code\nmov ax, word ptr a\nmov ah, ah\nmov bx, ax\nmov ah, 4Ch\nint 21h\n");
        assert(state.bx == 0x1234);
    }

    void test_invalid_memory_access_is_error()
    {
        MachineState state = runProgram(".data\nx DB 1\n.code\nmov bx, 500\nmov al, [bx]\nmov ah, 4Ch\nint 21h\n");
        assert(state.halted);
        assert(state.outputBuffer.find("accesso alla memoria non valido") != std::string::npos);
    }

    void test_array_index_is_in_bytes()
    {
        MachineState state = runProgram(".data\nvet DW 10, 20, 30\n.code\nmov ax, vet[2]\nmov bx, vet+4\nmov si, 2\nmov cx, vet[si]\nmov ah, 4Ch\nint 21h\n");
        assert((state.ax & 0xFF) == 20);
        assert(state.bx == 30);
        assert(state.cx == 20);
    }

    void test_lea_with_index()
    {
        MachineState state = runProgram(".data\nx DB 1\nvet DW 10, 20\n.code\nlea si, vet\nmov bx, 1\nlea di, [bx+si+2]\nmov ah, 4Ch\nint 21h\n");
        assert(state.si == 1);
        assert(state.di == 4);
    }

    void test_imul_sets_carry_overflow()
    {
        MachineState state = runProgram(code("mov al, 100\nmov bl, 2\nimul bl\nmov cl, 0\njnc fine\nmov cl, 1\nfine:"));
        assert(state.cx == 1);
    }

    void test_rotate_keeps_zero_flag()
    {
        MachineState state = runProgram(code("xor ax, ax\nmov bl, 81h\nrol bl, 1\nmov cx, 0\njnz fine\nmov cx, 1\nfine:"));
        assert(state.bx == 0x03);
        assert(state.cx == 1);
    }

    void test_adc_edge_carry()
    {
        MachineState state = runProgram(code("stc\nmov al, 0FFh\nadc al, 0FFh\nmov bl, 0\nadc bl, 0"));
        assert((state.ax & 0xFF) == 0xFF);
        assert(state.bx == 1);
    }

    void test_add_negative_immediate_sets_carry()
    {
        MachineState state = runProgram(code("mov ax, 1\nadd ax, -1\nmov bx, 0\njnc fine\nmov bx, 1\nfine:"));
        assert((state.ax & 0xFF) == 0);
        assert(state.bx == 1);
    }

    void test_input_enter_is_carriage_return()
    {
        ExecutionContext ctx;
        MachineState state = runProgram(ctx, code("mov ah, 1\nint 21h\nmov bl, al"), "");
        assert(state.waitingForInput);
        Executor::provideInput(ctx, "");
        Executor::run(ctx, 100);
        assert(Executor::current(ctx).bx == 13);
    }

    void test_single_char_reads_do_not_consume_enter()
    {
        ExecutionContext ctx;
        runProgram(ctx, code("mov ah, 1\nint 21h\nmov bl, al\nmov ah, 1\nint 21h\nmov bh, al"), "");
        Executor::provideInput(ctx, "5");
        Executor::run(ctx, 100);
        assert(Executor::current(ctx).waitingForInput);
        Executor::provideInput(ctx, "3");
        Executor::run(ctx, 100);
        assert(Executor::current(ctx).bx == 0x3335);
    }

    void test_buffered_input_stores_cr()
    {
        ExecutionContext ctx;
        std::string source = ".data\nbuf DB 6, ?, 6 DUP(0)\n.code\nmov dx, offset buf\nmov ah, 0Ah\nint 21h\nmov ah, 4Ch\nint 21h\n";
        runProgram(ctx, source, "");
        Executor::provideInput(ctx, "ciao mondo");
        Executor::run(ctx, 100);
        const MachineState &state = Executor::current(ctx);
        assert(state.variables[0].bytes[1] == 5);
        assert(state.variables[0].bytes[2] == 'c');
        assert(state.variables[0].bytes[7] == 0x0D);
    }

    void test_equ_and_assignment_constants()
    {
        MachineState state = runProgram(".data\nN EQU 10\nM = 3\nvet DB N DUP(M)\n.code\nmov cx, N\nmov al, vet[9]\nmov ah, 4Ch\nint 21h\n");
        assert(state.cx == 10);
        assert((state.ax & 0xFF) == 3);
    }

    void test_data_question_section()
    {
        MachineState state = runProgram(".data\na DB 1\n.data?\nb DB ?\n.code\nmov b, 7\nmov al, b\nmov ah, 4Ch\nint 21h\n");
        assert((state.ax & 0xFF) == 7);
    }

    void test_anonymous_data_line_continues_string()
    {
        MachineState state = runProgram(".data\nmsg DB 'Ci'\n    DB 'ao$'\n.code\nmov dx, offset msg\nmov ah, 9\nint 21h\nmov ah, 4Ch\nint 21h\n");
        assert(state.outputBuffer == "Ciao");
    }

    void test_run_stops_infinite_loop_with_message()
    {
        ExecutionContext ctx;
        Executor::init(ctx, parseOk(".code\nciclo:\njmp ciclo\n"));
        Executor::run(ctx, 500);
        assert(Executor::current(ctx).outputBuffer.find("ciclo infinito") != std::string::npos);
        assert((int)ctx.history.size() <= Executor::HISTORY_LIMIT);
        Executor::reset(ctx);
        assert(ctx.history.size() == 1);
    }

    void test_unsupported_interrupt_warns()
    {
        MachineState state = runProgram(code("int 10h"));
        assert(state.outputBuffer.find("INT 10h") != std::string::npos);
        assert(state.halted);
    }

    void test_end_of_code_without_exit_warns()
    {
        MachineState state = runProgram(".code\nmov ax, 1\n");
        assert(state.outputBuffer.find("4Ch") != std::string::npos);
    }

    void test_divide_overflow_explains_dx()
    {
        MachineState state = runProgram(code("mov dx, 5\nmov ax, 0\nmov bx, 2\ndiv bx"));
        assert(state.outputBuffer.find("DX") != std::string::npos);
    }

    void test_semantic_errors_are_explained()
    {
        assert(hasError(".code\nmov ax, bl\n", "Dimensioni diverse"));
        assert(hasError(".data\na DW 1\nb DW 2\n.code\nmov a, b\n", "Due operandi in memoria"));
        assert(hasError(".code\nmov ds, 5\n", "registro di segmento"));
        assert(hasError(".code\nmov ds, @data\n", "registro di segmento"));
        assert(hasError(".code\nmov [bx], 5\n", "BYTE PTR"));
        assert(hasError(".code\nshl ax, 3\n", "1 oppure CL"));
        assert(hasError(".code\npush al\n", "16 bit"));
        assert(hasError(".code\npush 5\n", "immediati"));
        assert(hasError(".code\nmov al, [cx]\n", "BX, BP, SI e DI"));
        assert(hasError(".code\nmov 5, ax\n", "destinazione"));
        assert(hasError(".code\nmul 5\n", "immediato"));
        assert(hasError(".code\nmov ax, bx, cx\n", "Troppi operandi"));
        assert(hasError(".code\nrep add ax, bx\n", "stringhe"));
        assert(hasError(".data\nx DB 1\nx DB 2\n.code\nnop\n", "già dichiarata"));
        assert(hasError(".data\nx DB 1\n.code\njmp x\n", "variabile"));
        assert(Parser::parseSource(".data\nv DB 1\n.code\nmov al, v\nmov ax, word ptr v\nshl ax, cl\nshr ax, 1\nmov ax, @data\nmov ds, ax\n").errors.empty());
    }

    void test_ideal_mode_segments()
    {
        MachineState state = runProgram("MODEL small\nSTACK 100h\nDATASEG\nx DB 5\nCODESEG\nSTARTUPCODE\nmov al, x\nEXITCODE\nEND\n");
        assert((state.ax & 0xFF) == 5);
        assert(state.halted);
    }

    void test_flag_instructions()
    {
        MachineState state = runProgram(code("stc\ncmc\nstd\ncld\nmov ah, 0\nsahf\nlahf\nmov bl, ah\npushf\npop cx"));
        assert(state.carryFlag == false);
        assert(state.directionFlag == false);
        assert((state.bx & 0x02) == 0x02);
        assert((state.cx & 0xF000) == 0xF000);
    }

    void test_cbw_cwd()
    {
        MachineState state = runProgram(code("mov al, -2\ncbw\nmov bx, ax\nmov ax, -5\ncwd"));
        assert(state.bx == 0xFFFE);
        assert(state.dx == 0xFFFF);
    }

    void test_jcxz_loope_jp()
    {
        MachineState state = runProgram(code("mov bx, 0\nmov cx, 0\njcxz salta\nmov bx, 1\nsalta:\nmov cx, 3\nmov dx, 0\nciclo:\ninc dx\ncmp ax, ax\nloope ciclo\nmov al, 3\nor al, al\njp pari\nmov bx, 9\npari:"));
        assert(state.bx == 0);
        assert(state.dx == 3);
    }

    void test_rep_movsb_copies_string()
    {
        MachineState state = runProgram(".data\nsrc DB 'ABC'\ndst DB 3 DUP(0)\n.code\ncld\nlea si, src\nlea di, dst\nmov cx, 3\nrep movsb\nmov ah, 4Ch\nint 21h\n");
        assert(state.variables[1].bytes[0] == 'A');
        assert(state.variables[1].bytes[2] == 'C');
        assert(state.cx == 0);
    }

    void test_repne_scasb_finds_char()
    {
        MachineState state = runProgram(".data\ntesto DB 'ciao'\n.code\nlea di, testo\nmov al, 'a'\nmov cx, 4\nrepne scasb\nmov ah, 4Ch\nint 21h\n");
        assert(state.zeroFlag);
        assert(state.di == 3);
        assert(state.cx == 1);
    }

    void test_repe_cmpsb_and_stosw_lodsb()
    {
        MachineState state = runProgram(".data\na DB 'abc'\nb DB 'abd'\nw DW 2 DUP(0)\n.code\nlea si, a\nlea di, b\nmov cx, 3\nrepe cmpsb\nmov bx, cx\nlea di, w\nmov ax, 1234h\nstosw\nlea si, a\nlodsb\nmov ah, 4Ch\nint 21h\n");
        assert(state.zeroFlag == false);
        assert(state.bx == 0);
        assert(state.variables[2].bytes[0] == 0x34);
        assert((state.ax & 0xFF) == 'a' || (state.ax & 0xFF) == 0x4C);
    }

    void test_xlat()
    {
        MachineState state = runProgram(".data\ntab DB '0123456789ABCDEF'\n.code\nlea bx, tab\nmov al, 12\nxlat\nmov cl, al\nmov ah, 4Ch\nint 21h\n");
        assert((state.cx & 0xFF) == 'C');
    }

    void test_bcd_adjust()
    {
        MachineState state = runProgram(code("mov ax, 0009h\nadd al, 8\naaa\nmov bx, ax\nmov al, 38h\nadd al, 45h\ndaa\nmov cl, al\nmov al, 47\naam\nmov dx, ax\nmov ax, 0407h\naad\nmov si, ax"));
        assert(state.bx == 0x0107);
        assert((state.cx & 0xFF) == 0x83);
        assert(state.dx == 0x0407);
        assert(state.si == 47);
    }

    void test_utf8_bom_is_ignored()
    {
        MachineState state = runProgram("\xEF\xBB\xBF.data\r\nmsg DB 'ok$'\r\n.code\r\nmov ax, @data\r\nmov ds, ax\r\nmov dx, offset msg\r\nmov ah, 09h\r\nint 21h\r\nmov ah, 4Ch\r\nint 21h\r\n");
        assert(state.outputBuffer == "ok");
        assert(state.halted);
    }

    void test_step_count_survives_history_limit()
    {
        ExecutionContext ctx;
        Executor::init(ctx, parseOk(".code\nciclo:\njmp ciclo\n"));
        Executor::run(ctx, Executor::HISTORY_LIMIT + 500);
        assert((int)ctx.history.size() == Executor::HISTORY_LIMIT);
        assert(Executor::current(ctx).stepCount == Executor::HISTORY_LIMIT + 500);
        Executor::stepBack(ctx);
        assert(Executor::current(ctx).stepCount == Executor::HISTORY_LIMIT + 499);
        Executor::reset(ctx);
        assert(Executor::current(ctx).stepCount == 0);
    }

    Flowchart::Diagram flow(const std::string &source, bool pseudocode)
    {
        Flowchart::Options options;
        options.pseudocode = pseudocode;
        return Flowchart::build(parseOk(source), options);
    }

    bool hasText(const Flowchart::Chart &chart, const std::string &text)
    {
        for (size_t index = 0; index < chart.nodes.size(); index = index + 1)
        {
            const Flowchart::Node &node = chart.nodes[index];
            for (size_t line = 0; line < node.pseudo.size(); line = line + 1)
            {
                if (node.pseudo[line] == text)
                {
                    return true;
                }
            }
        }
        return false;
    }

    void test_flowchart_loop_and_io()
    {
        Flowchart::Diagram diagram = flow(".code\ninizio:\nmov cx, 10\nmov dl, '0'\nciclo:\nmov ah, 02h\nint 21h\ninc dl\nloop ciclo\nmov ah, 4Ch\nint 21h\nend inizio\n", true);
        assert(diagram.charts.size() == 1);
        const Flowchart::Chart &chart = diagram.charts[0];
        Flowchart::Shape expected[] = {Flowchart::SHAPE_TERMINAL, Flowchart::SHAPE_PROCESS, Flowchart::SHAPE_IO, Flowchart::SHAPE_PROCESS,
                                       Flowchart::SHAPE_DECISION, Flowchart::SHAPE_TERMINAL};
        assert(chart.nodes.size() == 6);
        for (int index = 0; index < 6; index = index + 1)
        {
            assert(chart.nodes[index].shape == expected[index]);
        }
        assert(hasText(chart, "CX \xE2\x86\x90 10"));
        assert(hasText(chart, "CX \xE2\x89\xA0 0 ?"));
        assert(hasText(chart, "Scrivi il carattere in DL"));
        assert(hasText(chart, "Fine"));
        // the "sì" branch of the loop goes back up to the I/O block
        bool loopBack = false;
        for (size_t index = 0; index < chart.edges.size(); index = index + 1)
        {
            if (chart.edges[index].from == 4 && chart.edges[index].to == 2 && chart.edges[index].label == "s\xC3\xAC")
            {
                loopBack = true;
                assert(chart.edges[index].points.size() == 5);
            }
        }
        assert(loopBack);
        std::string svg = Flowchart::toSvg(diagram, Flowchart::Options(), true, "light");
        assert(svg.find("<svg") == 0 && svg.find("fc-decision") != std::string::npos);
    }

    void test_flowchart_compare_procedure_and_message()
    {
        Flowchart::Diagram diagram = flow(".data\nmsg DB 'Ciao$'\n.code\nScrivi PROC\nmov dx, offset msg\nmov ah, 09h\nint 21h\nret\nScrivi ENDP\n"
                                          "inizio:\nmov ax, 5\ncmp ax, 3\njg grande\ncall Scrivi\ngrande:\nmov ah, 4Ch\nint 21h\nend inizio\n", true);
        assert(diagram.charts.size() == 2);
        assert(diagram.charts[0].title == "Programma principale");
        assert(diagram.charts[1].title == "Procedura Scrivi");
        assert(hasText(diagram.charts[0], "AX > 3 ?"));
        assert(hasText(diagram.charts[0], "(con segno)"));
        assert(hasText(diagram.charts[0], "Scrivi"));
        assert(hasText(diagram.charts[1], "Scrivi \xC2\xAB" "Ciao" "\xC2\xBB"));
        assert(hasText(diagram.charts[1], "Ritorno"));
        // the CMP is part of the decision, not a separate block
        assert(hasText(diagram.charts[0], "Confronta AX con 3") == false);
    }

    void test_flowchart_assembly_mode_and_errors()
    {
        Flowchart::Diagram diagram = flow(".code\ninizio:\nxor ax, ax\nmov ah, 4Ch\nint 21h\nend inizio\n", false);
        const Flowchart::Chart &chart = diagram.charts[0];
        assert(chart.nodes.size() == 3);
        assert(chart.nodes[1].code.size() == 1 && chart.nodes[1].code[0] == "xor ax, ax");
        assert(chart.nodes[1].pseudo[0] == "AX \xE2\x86\x90 0");
        assert(chart.nodes[2].code.size() == 1 && chart.nodes[2].code[0] == "Fine");
        assert(chart.nodes[2].instructions.size() == 2);
        ParseResult broken = Parser::parseSource(".code\nmov ax, bl\n");
        assert(Flowchart::build(broken, Flowchart::Options()).charts.empty());
    }

    void test_flowchart_endless_jump_and_missing_exit()
    {
        Flowchart::Diagram endless = flow(".code\ninizio:\nmov ax, 1\nfine:\njmp fine\nend inizio\n", true);
        assert(hasText(endless.charts[0], "Ripete all'infinito"));
        Flowchart::Diagram open = flow(".code\ninizio:\nmov ax, 1\nend inizio\n", true);
        assert(hasText(open.charts[0], "Fine del codice (manca 4Ch)"));
    }

    void test_flowchart_every_example()
    {
        for (int index = 0; index < Examples::count(); index = index + 1)
        {
            Flowchart::Diagram diagram = Flowchart::build(parseOk(Examples::source(index)), Flowchart::Options());
            assert(diagram.charts.empty() == false);
            assert(diagram.width > 0 && diagram.height > 0);
            for (size_t chart = 0; chart < diagram.charts.size(); chart = chart + 1)
            {
                const Flowchart::Chart &current = diagram.charts[chart];
                assert(current.nodes.front().shape == Flowchart::SHAPE_TERMINAL);
                for (size_t edge = 0; edge < current.edges.size(); edge = edge + 1)
                {
                    assert(current.edges[edge].to >= 0 && current.edges[edge].to < (int)current.nodes.size());
                    assert(current.edges[edge].points.size() >= 2);
                }
            }
        }
    }

    void test_history_step_back_after_call()
    {
        ExecutionContext ctx;
        Executor::init(ctx, parseOk(".code\nmov ax, 1\ncall p\nhlt\np:\nmov ax, 2\nret\n"));
        Executor::step(ctx);
        Executor::step(ctx);
        assert(Executor::current(ctx).sp == Executor::current(ctx).stack.size() - 2);
        Executor::stepBack(ctx);
        assert(Executor::current(ctx).sp == Executor::current(ctx).stack.size());
    }
}

namespace
{
    void test_embedded_examples_have_no_errors()
    {
        assert(Examples::count() >= 10);
        for (int index = 0; index < Examples::count(); index = index + 1)
        {
            assert(Examples::title(index).empty() == false);
            parseOk(Examples::source(index));
        }
    }
}

void runEngineTests()
{
    test_embedded_examples_have_no_errors();
    test_offset_prints_string();
    test_print_string_without_dollar_is_error();
    test_proc_call_and_end_entry();
    test_end_with_unknown_label_is_error();
    test_bp_reads_stack_parameter();
    test_byte_store_through_register_writes_one_byte();
    test_ptr_sizes();
    test_word_across_two_variables();
    test_invalid_memory_access_is_error();
    test_array_index_is_in_bytes();
    test_lea_with_index();
    test_imul_sets_carry_overflow();
    test_rotate_keeps_zero_flag();
    test_adc_edge_carry();
    test_add_negative_immediate_sets_carry();
    test_input_enter_is_carriage_return();
    test_single_char_reads_do_not_consume_enter();
    test_buffered_input_stores_cr();
    test_equ_and_assignment_constants();
    test_data_question_section();
    test_anonymous_data_line_continues_string();
    test_run_stops_infinite_loop_with_message();
    test_unsupported_interrupt_warns();
    test_end_of_code_without_exit_warns();
    test_divide_overflow_explains_dx();
    test_semantic_errors_are_explained();
    test_ideal_mode_segments();
    test_flag_instructions();
    test_cbw_cwd();
    test_jcxz_loope_jp();
    test_rep_movsb_copies_string();
    test_repne_scasb_finds_char();
    test_repe_cmpsb_and_stosw_lodsb();
    test_xlat();
    test_bcd_adjust();
    test_history_step_back_after_call();
    test_utf8_bom_is_ignored();
    test_step_count_survives_history_limit();
    test_flowchart_loop_and_io();
    test_flowchart_compare_procedure_and_message();
    test_flowchart_assembly_mode_and_errors();
    test_flowchart_endless_jump_and_missing_exit();
    test_flowchart_every_example();
    test_constant_expressions_are_computed();
    test_location_counter_in_equ();
    test_nested_dup_and_word_strings();
    test_data_holds_offsets_of_variables();
    test_overflow_note_stays_out_of_output();
    test_source_text_keeps_constant_names();
    test_full_segment_definitions();
    test_bad_values_are_reported();
}
