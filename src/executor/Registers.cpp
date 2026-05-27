#include "executor/Registers.h"
#include "parser/Tokens.h"

bool Registers::is8BitRegister(const std::string &name)
{
    std::string upper = Tokens::toUpper(name);
    if (upper == "AL" || upper == "AH" || upper == "BL" || upper == "BH" ||
        upper == "CL" || upper == "CH" || upper == "DL" || upper == "DH")
    {
        return true;
    }
    return false;
}

bool Registers::is16BitRegister(const std::string &name)
{
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX" || upper == "BX" || upper == "CX" || upper == "DX" ||
        upper == "SI" || upper == "DI" || upper == "BP" || upper == "SP" ||
        upper == "IP" || upper == "CS" || upper == "DS" || upper == "ES" ||
        upper == "SS")
    {
        return true;
    }
    return false;
}

uint16_t Registers::read16(const MachineState &state, const std::string &name)
{
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX")
    {
        return state.ax;
    }
    if (upper == "BX")
    {
        return state.bx;
    }
    if (upper == "CX")
    {
        return state.cx;
    }
    if (upper == "DX")
    {
        return state.dx;
    }
    if (upper == "SI")
    {
        return state.si;
    }
    if (upper == "DI")
    {
        return state.di;
    }
    if (upper == "BP")
    {
        return state.bp;
    }
    if (upper == "SP")
    {
        return state.sp;
    }
    if (upper == "IP")
    {
        return state.ip;
    }
    if (upper == "CS")
    {
        return state.cs;
    }
    if (upper == "DS")
    {
        return state.ds;
    }
    if (upper == "ES")
    {
        return state.es;
    }
    if (upper == "SS")
    {
        return state.ss;
    }
    return 0;
}

void Registers::write16(MachineState &state, const std::string &name, uint16_t value)
{
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX")
    {
        state.ax = value;
        return;
    }
    if (upper == "BX")
    {
        state.bx = value;
        return;
    }
    if (upper == "CX")
    {
        state.cx = value;
        return;
    }
    if (upper == "DX")
    {
        state.dx = value;
        return;
    }
    if (upper == "SI")
    {
        state.si = value;
        return;
    }
    if (upper == "DI")
    {
        state.di = value;
        return;
    }
    if (upper == "BP")
    {
        state.bp = value;
        return;
    }
    if (upper == "SP")
    {
        state.sp = value;
        return;
    }
    if (upper == "IP")
    {
        state.ip = value;
        return;
    }
    if (upper == "CS")
    {
        state.cs = value;
        return;
    }
    if (upper == "DS")
    {
        state.ds = value;
        return;
    }
    if (upper == "ES")
    {
        state.es = value;
        return;
    }
    if (upper == "SS")
    {
        state.ss = value;
        return;
    }
}

uint8_t Registers::read8(const MachineState &state, const std::string &name)
{
    std::string upper = Tokens::toUpper(name);
    if (upper == "AL")
    {
        return (uint8_t)(state.ax & 0x00FF);
    }
    if (upper == "AH")
    {
        return (uint8_t)((state.ax >> 8) & 0x00FF);
    }
    if (upper == "BL")
    {
        return (uint8_t)(state.bx & 0x00FF);
    }
    if (upper == "BH")
    {
        return (uint8_t)((state.bx >> 8) & 0x00FF);
    }
    if (upper == "CL")
    {
        return (uint8_t)(state.cx & 0x00FF);
    }
    if (upper == "CH")
    {
        return (uint8_t)((state.cx >> 8) & 0x00FF);
    }
    if (upper == "DL")
    {
        return (uint8_t)(state.dx & 0x00FF);
    }
    if (upper == "DH")
    {
        return (uint8_t)((state.dx >> 8) & 0x00FF);
    }
    return 0;
}

void Registers::write8(MachineState &state, const std::string &name, uint8_t value)
{
    std::string upper = Tokens::toUpper(name);
    if (upper == "AL")
    {
        state.ax = (uint16_t)((state.ax & 0xFF00) | value);
        return;
    }
    if (upper == "AH")
    {
        state.ax = (uint16_t)((state.ax & 0x00FF) | ((uint16_t)value << 8));
        return;
    }
    if (upper == "BL")
    {
        state.bx = (uint16_t)((state.bx & 0xFF00) | value);
        return;
    }
    if (upper == "BH")
    {
        state.bx = (uint16_t)((state.bx & 0x00FF) | ((uint16_t)value << 8));
        return;
    }
    if (upper == "CL")
    {
        state.cx = (uint16_t)((state.cx & 0xFF00) | value);
        return;
    }
    if (upper == "CH")
    {
        state.cx = (uint16_t)((state.cx & 0x00FF) | ((uint16_t)value << 8));
        return;
    }
    if (upper == "DL")
    {
        state.dx = (uint16_t)((state.dx & 0xFF00) | value);
        return;
    }
    if (upper == "DH")
    {
        state.dx = (uint16_t)((state.dx & 0x00FF) | ((uint16_t)value << 8));
        return;
    }
}
