// Copyright © 2003-2012 Ullrich von Bassewitz

/*****************************************************************************/
/*                                                                           */
/*                                  6502.c                                   */
/*                                                                           */
/*                           CPU core for the 6502                           */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2003-2012, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
/*                                                                           */
/*                                                                           */
/* This software is provided 'as-is', without any expressed or implied       */
/* warranty.  In no event will the authors be held liable for any damages    */
/* arising from the use of this software.                                    */
/*                                                                           */
/* Permission is granted to anyone to use this software for any purpose,     */
/* including commercial applications, and to alter it and redistribute it    */
/* freely, subject to the following restrictions:                            */
/*                                                                           */
/* 1. The origin of this software must not be misrepresented; you must not   */
/*    claim that you wrote the original software. If you use this software   */
/*    in a product, an acknowledgment in the product documentation would be  */
/*    appreciated but is not required.                                       */
/* 2. Altered source versions must be plainly marked as such, and must not   */
/*    be misrepresented as being the original software.                      */
/* 3. This notice may not be removed or altered from any source              */
/*    distribution.                                                          */
/*                                                                           */
/*****************************************************************************/



#include <cstdint>

#include <format>
#include <iostream>
#include <stdexcept>
#include <string>
#include <tuple>

#include "cbmtest/6502.h"
#include "cbmtest/fileutils.h"
#include "cbmtest/memory.h"
#include "cbmtest/opcode.h"
#include "cbmtest/opcodes.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Current CPU */
CPUType CPU;

/* Type of an opcode handler function */
typedef void (*OPFunc) (void);

/* The CPU registers */
static CPURegs Regs;

/* Cycles for the current insn */
static unsigned Cycles;

/* Total number of CPU cycles exec'd */
static uint64_t TotalCycles;

/* NMI request active */
static unsigned HaveNMIRequest;

/* IRQ request active */
static unsigned HaveIRQRequest;



/*****************************************************************************/
/*                        Helper functions and macros                        */
/*****************************************************************************/



/* Return the flags as a boolean value (0/1) */
#define GET_CF()        ((Regs.SR & CF) != 0)
#define GET_ZF()        ((Regs.SR & ZF) != 0)
#define GET_IF()        ((Regs.SR & IF) != 0)
#define GET_DF()        ((Regs.SR & DF) != 0)
#define GET_BF()        ((Regs.SR & BF) != 0)
#define GET_OF()        ((Regs.SR & OF) != 0)
#define GET_SF()        ((Regs.SR & SF) != 0)

/* Set the flags. The parameter is a boolean flag that says if the flag should be
** set or reset.
*/
static void SET_CF(bool f) {
  do {
    if (f) {
      Regs.SR |= CF;
    } else {
      Regs.SR &= ~CF;
    }
  } while (0);
}

static void SET_ZF(bool f) {
  do {
    if (f) {
      Regs.SR |= ZF;
    } else {
      Regs.SR &= ~ZF;
    }
  } while (0);
}

static void SET_IF(bool f) {
  do {
    if (f) {
      Regs.SR |= IF;
    } else {
      Regs.SR &= ~IF;
    }
  } while (0);
}

static void SET_DF(bool f) {
  do {
    if (f) {
      Regs.SR |= DF;
    } else {
      Regs.SR &= ~DF;
    }
  } while (0);
}

static void SET_BF(bool f) {
  do {
    if (f) {
      Regs.SR |= BF;
    } else {
      Regs.SR &= ~BF;
    }
  } while (0);
}

static void SET_OF(bool f) {
  do {
    if (f) {
      Regs.SR |= OF;
    } else {
      Regs.SR &= ~OF;
    }
  } while (0);
}

static void SET_SF(bool f) {
  do {
    if (f) {
      Regs.SR |= SF;
    } else {
      Regs.SR &= ~SF;
    }
  } while (0);
}

/* Special test and set macros. The meaning of the parameter depends on the
** actual flag that should be set or reset.
*/
#define TEST_ZF(v)      SET_ZF (((v) & 0xFF) == 0)
#define TEST_SF(v)      SET_SF (((v) & 0x80) != 0)
#define TEST_CF(v)      SET_CF (((v) & 0xFF00) != 0)

/* Program counter halves */
#define PCL             (Regs.PC & 0xFF)
#define PCH             ((Regs.PC >> 8) & 0xFF)

/* Stack operations */
static constexpr void PUSH(unsigned char Val) {
    if (Regs.SP == 0x0000) {
        throw std::overflow_error("Stack overflow error");
    }
    MemWriteByte(0x0100 + Regs.SP--, Val);
}

static constexpr uint8_t POP() {
    if (Regs.SP >= 0x0100) {
        throw std::underflow_error("Stack underflow error");
    }
    return MemReadByte(0x0100 + ++Regs.SP);
}

/* Test for page cross */
#define PAGE_CROSS(addr, offs)   ((((addr) & 0xFF) + offs) >= 0x100)

/* #imm */
#define AC_OP_IMM(op)                                           \
    Cycles = 2;                                                 \
    Regs.AC = Regs.AC op MemReadByte(Regs.PC+1);                \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 2

/* zp */
#define AC_OP_ZP(op)                                            \
    Cycles = 3;                                                 \
    Regs.AC = Regs.AC op MemReadByte(MemReadByte(Regs.PC+1));   \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 2

/* zp,x */
#define AC_OP_ZPX(op)                                           \
    unsigned char ZPAddr;                                       \
    Cycles = 4;                                                 \
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;                  \
    Regs.AC = Regs.AC op MemReadByte(ZPAddr);                   \
     TEST_ZF(Regs.AC);                                          \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 2

/* zp,y */
#define AC_OP_ZPY(op)                                           \
    unsigned char ZPAddr;                                       \
    Cycles = 4;                                                 \
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.YR;                  \
    Regs.AC = Regs.AC op MemReadByte(ZPAddr);                   \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 2

/* abs */
#define AC_OP_ABS(op)                                           \
    unsigned Addr;                                              \
    Cycles = 4;                                                 \
    Addr = MemReadWord(Regs.PC+1);                              \
    Regs.AC = Regs.AC op MemReadByte(Addr);                     \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 3

/* abs,x */
#define AC_OP_ABSX(op)                                          \
    unsigned Addr;                                              \
    Cycles = 4;                                                 \
    Addr = MemReadWord(Regs.PC+1);                              \
    if (PAGE_CROSS(Addr, Regs.XR)) {                            \
        ++Cycles;                                               \
    }                                                           \
    Regs.AC = Regs.AC op MemReadByte(Addr + Regs.XR);           \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 3

/* abs,y */
#define AC_OP_ABSY(op)                                          \
    unsigned Addr;                                              \
    Cycles = 4;                                                 \
    Addr = MemReadWord(Regs.PC+1);                              \
    if (PAGE_CROSS(Addr, Regs.YR)) {                            \
        ++Cycles;                                               \
    }                                                           \
    Regs.AC = Regs.AC op MemReadByte(Addr + Regs.YR);           \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 3

/* (zp,x) */
#define AC_OP_ZPXIND(op)                                        \
    unsigned char ZPAddr;                                       \
    unsigned Addr;                                              \
    Cycles = 6;                                                 \
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;                  \
    Addr = MemReadZPWord(ZPAddr);                               \
    Regs.AC = Regs.AC op MemReadByte(Addr);                     \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 2

/* (zp),y */
#define AC_OP_ZPINDY(op)                                        \
    unsigned char ZPAddr;                                       \
    unsigned Addr;                                              \
    Cycles = 5;                                                 \
    ZPAddr = MemReadByte(Regs.PC+1);                            \
    Addr = MemReadZPWord(ZPAddr) + Regs.YR;                     \
    Regs.AC = Regs.AC op MemReadByte(Addr);                     \
    TEST_ZF(Regs.AC);                                           \
    TEST_SF(Regs.AC);                                           \
    Regs.PC += 2

/* ADC */
#define ADC(v)                                                  \
    do {                                                        \
        unsigned old = Regs.AC;                                 \
        unsigned rhs = (v & 0xFF);                              \
        if (GET_DF()) {                                         \
            unsigned lo;                                        \
            int res;                                            \
            lo = (old & 0x0F) + (rhs & 0x0F) + GET_CF();        \
            if (lo >= 0x0A) {                                   \
                lo = ((lo + 0x06) & 0x0F) + 0x10;               \
            }                                                   \
            Regs.AC = (old & 0xF0) + (rhs & 0xF0) + lo;         \
            res = (signed char)(old & 0xF0) +                   \
                  (signed char)(rhs & 0xF0) +                   \
                  (signed char)lo;                              \
            TEST_ZF(old + rhs + GET_CF());                      \
            TEST_SF(Regs.AC);                                   \
            if (Regs.AC >= 0xA0) {                              \
                Regs.AC += 0x60;                                \
            }                                                   \
            TEST_CF(Regs.AC);                                   \
            SET_OF((res < -128) || (res > 127));                \
        } else {                                                \
            Regs.AC += rhs + GET_CF();                          \
            TEST_ZF(Regs.AC);                                   \
            TEST_SF(Regs.AC);                                   \
            TEST_CF(Regs.AC);                                   \
            SET_OF(!((old ^ rhs) & 0x80) &&                     \
                    ((old ^ Regs.AC) & 0x80));                  \
            Regs.AC &= 0xFF;                                    \
        }                                                       \
    } while (0)

/* branches */
#define BRANCH(cond)                                            \
    Cycles = 2;                                                 \
    if (cond) {                                                 \
        signed char Offs;                                       \
        unsigned char OldPCH;                                   \
        ++Cycles;                                               \
        Offs = (signed char) MemReadByte(Regs.PC+1);            \
        OldPCH = PCH;                                           \
        Regs.PC += 2 + static_cast<int>(Offs);                  \
        if (PCH != OldPCH) {                                    \
            ++Cycles;                                           \
        }                                                       \
    } else {                                                    \
        Regs.PC += 2;                                           \
    }

/* compares */
#define CMP(v1, v2)                                             \
    do {                                                        \
        unsigned Result = v1 - v2;                              \
        TEST_ZF(Result & 0xFF);                                 \
        TEST_SF(Result);                                        \
        SET_CF(Result <= 0xFF);                                 \
    } while (0)


/* ROL */
#define ROL(Val)                                                \
    Val <<= 1;                                                  \
    if (GET_CF()) {                                             \
        Val |= 0x01;                                            \
    }                                                           \
    TEST_ZF(Val);                                               \
    TEST_SF(Val);                                               \
    TEST_CF(Val)

/* ROR */
#define ROR(Val)                                                \
    if (GET_CF()) {                                             \
        Val |= 0x100;                                           \
    }                                                           \
    SET_CF(Val & 0x01);                                         \
    Val >>= 1;                                                  \
    TEST_ZF(Val);                                               \
    TEST_SF(Val)

/* SBC */
#define SBC(v)                                                  \
    do {                                                        \
        unsigned old = Regs.AC;                                 \
        unsigned rhs = (v & 0xFF);                              \
        if (GET_DF()) {                                         \
            unsigned lo;                                        \
            int res;                                            \
            lo = (old & 0x0F) - (rhs & 0x0F) + GET_CF() - 1;    \
            if (lo & 0x80) {                                    \
                lo = ((lo - 0x06) & 0x0F) - 0x10;               \
            }                                                   \
            Regs.AC = (old & 0xF0) - (rhs & 0xF0) + lo;         \
            if (Regs.AC & 0x80) {                               \
                Regs.AC -= 0x60;                                \
            }                                                   \
            res = Regs.AC - rhs + (!GET_CF());                  \
            TEST_ZF(res);                                       \
            TEST_SF(res);                                       \
            SET_CF(res <= 0xFF);                                \
            SET_OF(((old^rhs) & (old^res) & 0x80));             \
        } else {                                                \
            Regs.AC -= rhs + (!GET_CF());                       \
            TEST_ZF(Regs.AC);                                   \
            TEST_SF(Regs.AC);                                   \
            SET_CF(Regs.AC <= 0xFF);                            \
            SET_OF(((old^rhs) & (old^Regs.AC) & 0x80));         \
            Regs.AC &= 0xFF;                                    \
        }                                                       \
    } while (0)



/*****************************************************************************/
/*                         Opcode handling functions                         */
/*****************************************************************************/



static void OPC_Illegal(void) {
    fail(std::format("Illegal opcode ${:02X} at address ${:04X}\n",
        MemReadByte(Regs.PC), Regs.PC));
}



/* Opcode $00: BRK */
static void OPC_6502_00(void) {
    Cycles = 7;
    Regs.PC += 2;
    SET_BF(1);
    PUSH(PCH);
    PUSH(PCL);
    PUSH(Regs.SR);
    SET_IF(1);
    Regs.PC = MemReadWord(0xFFFE);
}



/* Opcode $01: ORA (ind,x) */
static void OPC_6502_01(void) {
    AC_OP_ZPXIND(|);
}



/* Opcode $05: ORA zp */
static void OPC_6502_05(void) {
    AC_OP_ZP(|);
}



/* Opcode $06: ASL zp */
static void OPC_6502_06(void) {
    unsigned char ZPAddr;
    unsigned Val;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr) << 1;
    MemWriteByte(ZPAddr, (unsigned char) Val);
    TEST_ZF(Val & 0xFF);
    TEST_SF(Val);
    SET_CF(Val & 0x100);
    Regs.PC += 2;
}



/* Opcode $08: PHP */
static void OPC_6502_08(void) {
    Cycles = 3;
    PUSH(Regs.SR & ~BF);
    Regs.PC += 1;
}



/* Opcode $09: ORA #imm */
static void OPC_6502_09(void) {
    AC_OP_IMM(|);
}



/* Opcode $0A: ASL a */
static void OPC_6502_0A(void) {
    Cycles = 2;
    Regs.AC <<= 1;
    TEST_ZF(Regs.AC & 0xFF);
    TEST_SF(Regs.AC);
    SET_CF(Regs.AC & 0x100);
    Regs.AC &= 0xFF;
    Regs.PC += 1;
}



/* Opcode $0D: ORA abs */
static void OPC_6502_0D(void) {
    AC_OP_ABS(|);
}



/* Opcode $0E: ALS abs */
static void OPC_6502_0E(void) {
    unsigned Addr;
    unsigned Val;
    Cycles = 6;
    Addr = MemReadWord(Regs.PC+1);
    Val  = MemReadByte(Addr) << 1;
    MemWriteByte(Addr, (unsigned char) Val);
    TEST_ZF(Val & 0xFF);
    TEST_SF(Val);
    SET_CF(Val & 0x100);
    Regs.PC += 3;
}



/* Opcode $10: BPL */
static void OPC_6502_10(void) {
    BRANCH(!GET_SF());
}



/* Opcode $11: ORA (zp),y */
static void OPC_6502_11(void) {
    AC_OP_ZPINDY(|);
}



/* Opcode $15: ORA zp,x */
static void OPC_6502_15(void) {
    AC_OP_ZPX(|);
}



/* Opcode $16: ASL zp,x */
static void OPC_6502_16(void) {
    unsigned char ZPAddr;
    unsigned Val;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val    = MemReadByte(ZPAddr) << 1;
    MemWriteByte(ZPAddr, (unsigned char) Val);
    TEST_ZF(Val & 0xFF);
    TEST_SF(Val);
    SET_CF(Val & 0x100);
    Regs.PC += 2;
}



/* Opcode $18: CLC */
static void OPC_6502_18(void) {
    Cycles = 2;
    SET_CF(0);
    Regs.PC += 1;
}



/* Opcode $19: ORA abs,y */
static void OPC_6502_19(void) {
    AC_OP_ABSY(|);
}



/* Opcode $1D: ORA abs,x */
static void OPC_6502_1D(void) {
    AC_OP_ABSX(|);
}



/* Opcode $1E: ASL abs,x */
static void OPC_6502_1E(void) {
    unsigned Addr;
    unsigned Val;
    Cycles = 7;
    Addr = MemReadWord(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(Addr) << 1;
    MemWriteByte(Addr, (unsigned char) Val);
    TEST_ZF(Val & 0xFF);
    TEST_SF(Val);
    SET_CF(Val & 0x100);
    Regs.PC += 3;
}



/* Opcode $20: JSR */
static void OPC_6502_20(void) {
    unsigned Addr;
    Cycles = 6;
    Addr   = MemReadWord(Regs.PC+1);
    Regs.PC += 2;
    PUSH(PCH);
    PUSH(PCL);
    Regs.PC = Addr;
}



/* Opcode $21: AND (zp,x) */
static void OPC_6502_21(void) {
    AC_OP_ZPXIND(&);
}



/* Opcode $24: BIT zp */
static void OPC_6502_24(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr);
    SET_SF(Val & 0x80);
    SET_OF(Val & 0x40);
    SET_ZF((Val & Regs.AC) == 0);
    Regs.PC += 2;
}



/* Opcode $25: AND zp */
static void OPC_6502_25(void) {
    AC_OP_ZP(&);
}



/* Opcode $26: ROL zp */
static void OPC_6502_26(void) {
    unsigned char ZPAddr;
    unsigned Val;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr);
    ROL(Val);
    MemWriteByte(ZPAddr, Val);
    Regs.PC += 2;
}



/* Opcode $28: PLP */
static void OPC_6502_28(void) {
    Cycles = 4;
    Regs.SR = (POP() & ~BF);
    Regs.PC += 1;
}



/* Opcode $29: AND #imm */
static void OPC_6502_29(void) {
    AC_OP_IMM(&);
}



/* Opcode $2A: ROL a */
static void OPC_6502_2A(void) {
    Cycles = 2;
    ROL(Regs.AC);
    Regs.AC &= 0xFF;
    Regs.PC += 1;
}



/* Opcode $2C: BIT abs */
static void OPC_6502_2C(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 4;
    Addr = MemReadByte(Regs.PC+1);
    Val  = MemReadByte(Addr);
    SET_SF(Val & 0x80);
    SET_OF(Val & 0x40);
    SET_ZF((Val & Regs.AC) == 0);
    Regs.PC += 3;
}



/* Opcode $2D: AND abs */
static void OPC_6502_2D(void) {
    AC_OP_ABS(&);
}



/* Opcode $2E: ROL abs */
static void OPC_6502_2E(void) {
    unsigned Addr;
    unsigned Val;
    Cycles = 6;
    Addr = MemReadWord(Regs.PC+1);
    Val  = MemReadByte(Addr);
    ROL(Val);
    MemWriteByte(Addr, Val);
    Regs.PC += 3;
}



/* Opcode $30: BMI */
static void OPC_6502_30(void) {
    BRANCH(GET_SF());
}



/* Opcode $31: AND (zp),y */
static void OPC_6502_31(void) {
    AC_OP_ZPINDY(&);
}



/* Opcode $35: AND zp,x */
static void OPC_6502_35(void) {
    AC_OP_ZPX(&);
}



/* Opcode $36: ROL zp,x */
static void OPC_6502_36(void) {
    unsigned char ZPAddr;
    unsigned Val;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val    = MemReadByte(ZPAddr);
    ROL(Val);
    MemWriteByte(ZPAddr, Val);
    Regs.PC += 2;
}



/* Opcode $38: SEC */
static void OPC_6502_38(void) {
    Cycles = 2;
    SET_CF(1);
    Regs.PC += 1;
}



/* Opcode $39: AND abs,y */
static void OPC_6502_39(void) {
    AC_OP_ABSY(&);
}



/* Opcode $3D: AND abs,x */
static void OPC_6502_3D(void) {
    AC_OP_ABSX(&);
}



/* Opcode $3E: ROL abs,x */
static void OPC_6502_3E(void) {
    unsigned Addr;
    unsigned Val;
    Cycles = 7;
    Addr = MemReadWord(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(Addr);
    ROL(Val);
    MemWriteByte(Addr, Val);
    Regs.PC += 2;
}



/* Opcode $40: RTI */
static void OPC_6502_40(void) {
    Cycles = 6;
    Regs.SR = POP();
    Regs.PC = POP();                /* PCL */
    Regs.PC |= (POP() << 8);        /* PCH */
}



/* Opcode $41: EOR (zp,x) */
static void OPC_6502_41(void) {
    AC_OP_ZPXIND(^);
}



/* Opcode $45: EOR zp */
static void OPC_6502_45(void) {
    AC_OP_ZP(^);
}



/* Opcode $46: LSR zp */
static void OPC_6502_46(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr);
    SET_CF(Val & 0x01);
    Val >>= 1;
    MemWriteByte(ZPAddr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 2;
}



/* Opcode $48: PHA */
static void OPC_6502_48(void) {
    Cycles = 3;
    PUSH(Regs.AC);
    Regs.PC += 1;
}



/* Opcode $49: EOR #imm */
static void OPC_6502_49(void) {
    AC_OP_IMM(^);
}



/* Opcode $4A: LSR a */
static void OPC_6502_4A(void) {
    Cycles = 2;
    SET_CF(Regs.AC & 0x01);
    Regs.AC >>= 1;
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 1;
}



/* Opcode $4C: JMP abs */
static void OPC_6502_4C(void) {
    Cycles = 3;
    Regs.PC = MemReadWord(Regs.PC+1);
}



/* Opcode $4D: EOR abs */
static void OPC_6502_4D(void) {
    AC_OP_ABS(^);
}



/* Opcode $4E: LSR abs */
static void OPC_6502_4E(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 6;
    Addr = MemReadWord(Regs.PC+1);
    Val  = MemReadByte(Addr);
    SET_CF(Val & 0x01);
    Val >>= 1;
    MemWriteByte(Addr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 3;
}



/* Opcode $50: BVC */
static void OPC_6502_50(void) {
    BRANCH(!GET_OF());
}



/* Opcode $51: EOR (zp),y */
static void OPC_6502_51(void) {
    AC_OP_ZPINDY(^);
}



/* Opcode $55: EOR zp,x */
static void OPC_6502_55(void) {
    AC_OP_ZPX(^);
}



/* Opcode $56: LSR zp,x */
static void OPC_6502_56(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val    = MemReadByte(ZPAddr);
    SET_CF(Val & 0x01);
    Val >>= 1;
    MemWriteByte(ZPAddr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 2;
}



/* Opcode $58: CLI */
static void OPC_6502_58(void) {
    Cycles = 2;
    SET_IF(0);
    Regs.PC += 1;
}



/* Opcode $59: EOR abs,y */
static void OPC_6502_59(void) {
    AC_OP_ABSY(^);
}



/* Opcode $5D: EOR abs,x */
static void OPC_6502_5D(void) {
    AC_OP_ABSX(^);
}



/* Opcode $5E: LSR abs,x */
static void OPC_6502_5E(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 7;
    Addr = MemReadWord(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(Addr);
    SET_CF(Val & 0x01);
    Val >>= 1;
    MemWriteByte(Addr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 3;
}



/* Opcode $60: RTS */
static void OPC_6502_60(void) {
    Cycles = 6;
    Regs.PC = POP();                /* PCL */
    Regs.PC |= (POP() << 8);        /* PCH */
    Regs.PC += 1;
}



/* Opcode $61: ADC (zp,x) */
static void OPC_6502_61(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Addr   = MemReadZPWord(ZPAddr);
    ADC(MemReadByte(Addr));
    Regs.PC += 2;
}



/* Opcode $65: ADC zp */
static void OPC_6502_65(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    ADC(MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $66: ROR zp */
static void OPC_6502_66(void) {
    unsigned char ZPAddr;
    unsigned Val;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr);
    ROR(Val);
    MemWriteByte(ZPAddr, Val);
    Regs.PC += 2;
}



/* Opcode $68: PLA */
static void OPC_6502_68(void) {
    Cycles = 4;
    Regs.AC = POP();
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 1;
}



/* Opcode $69: ADC #imm */
static void OPC_6502_69(void) {
    Cycles = 2;
    ADC(MemReadByte(Regs.PC+1));
    Regs.PC += 2;
}



/* Opcode $6A: ROR a */
static void OPC_6502_6A(void) {
    Cycles = 2;
    ROR(Regs.AC);
    Regs.PC += 1;
}



/* Opcode $6C: JMP (ind) */
static void OPC_6502_6C(void) {
    unsigned PC, Lo, Hi;
    Cycles = 5;
    PC = Regs.PC;
    Lo = MemReadWord(PC+1);

    /* Emulate the 6502 bug */
    Regs.PC = MemReadByte(Lo);
    Hi = (Lo & 0xFF00) | ((Lo + 1) & 0xFF);
    Regs.PC |= (MemReadByte(Hi) << 8);

    /* Output a warning if the bug is triggered */
    if (Hi != Lo + 1) {
        std::cerr << std::format("6502 indirect jump bug triggered at ${:04X}, ind addr = ${:04X}\n",
            PC, Lo);
    }
}



/* Opcode $6C: JMP (ind) */
static void OPC_65C02_6C(void) {
    /* 6502 bug fixed here */
    Cycles = 5;
    Regs.PC = MemReadWord(MemReadWord(Regs.PC+1));
}



/* Opcode $6D: ADC abs */
static void OPC_6502_6D(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    ADC(MemReadByte(Addr));
    Regs.PC += 3;
}



/* Opcode $6E: ROR abs */
static void OPC_6502_6E(void) {
    unsigned Addr;
    unsigned Val;
    Cycles = 6;
    Addr = MemReadWord(Regs.PC+1);
    Val  = MemReadByte(Addr);
    ROR(Val);
    MemWriteByte(Addr, Val);
    Regs.PC += 3;
}



/* Opcode $70: BVS */
static void OPC_6502_70(void) {
    BRANCH(GET_OF());
}



/* Opcode $71: ADC (zp),y */
static void OPC_6502_71(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Addr   = MemReadZPWord(ZPAddr);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    ADC(MemReadByte(Addr + Regs.YR));
    Regs.PC += 2;
}



/* Opcode $75: ADC zp,x */
static void OPC_6502_75(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    ADC(MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $76: ROR zp,x */
static void OPC_6502_76(void) {
    unsigned char ZPAddr;
    unsigned Val;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val    = MemReadByte(ZPAddr);
    ROR(Val);
    MemWriteByte(ZPAddr, Val);
    Regs.PC += 2;
}



/* Opcode $78: SEI */
static void OPC_6502_78(void) {
    Cycles = 2;
    SET_IF(1);
    Regs.PC += 1;
}



/* Opcode $79: ADC abs,y */
static void OPC_6502_79(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    ADC(MemReadByte(Addr + Regs.YR));
    Regs.PC += 3;
}



/* Opcode $7D: ADC abs,x */
static void OPC_6502_7D(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.XR)) {
        ++Cycles;
    }
    ADC(MemReadByte(Addr + Regs.XR));
    Regs.PC += 3;
}



/* Opcode $7E: ROR abs,x */
static void OPC_6502_7E(void) {
    unsigned Addr;
    unsigned Val;
    Cycles = 7;
    Addr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(Addr);
    ROR(Val);
    MemWriteByte(Addr, Val);
    Regs.PC += 3;
}



/* Opcode $81: STA (zp,x) */
static void OPC_6502_81(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Addr   = MemReadZPWord(ZPAddr);
    MemWriteByte(Addr, Regs.AC);
    Regs.PC += 2;
}



/* Opcode $84: STY zp */
static void OPC_6502_84(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    MemWriteByte(ZPAddr, Regs.YR);
    Regs.PC += 2;
}



/* Opcode $85: STA zp */
static void OPC_6502_85(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    MemWriteByte(ZPAddr, Regs.AC);
    Regs.PC += 2;
}



/* Opcode $86: STX zp */
static void OPC_6502_86(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    MemWriteByte(ZPAddr, Regs.XR);
    Regs.PC += 2;
}



/* Opcode $88: DEY */
static void OPC_6502_88(void) {
    Cycles = 2;
    Regs.YR = (Regs.YR - 1) & 0xFF;
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 1;
}



/* Opcode $8A: TXA */
static void OPC_6502_8A(void) {
    Cycles = 2;
    Regs.AC = Regs.XR;
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 1;
}



/* Opcode $8C: STY abs */
static void OPC_6502_8C(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    MemWriteByte(Addr, Regs.YR);
    Regs.PC += 3;
}



/* Opcode $8D: STA abs */
static void OPC_6502_8D(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    MemWriteByte(Addr, Regs.AC);
    Regs.PC += 3;
}



/* Opcode $8E: STX abs */
static void OPC_6502_8E(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    MemWriteByte(Addr, Regs.XR);
    Regs.PC += 3;
}



/* Opcode $90: BCC */
static void OPC_6502_90(void) {
    BRANCH(!GET_CF());
}



/* Opcode $91: sta (zp),y */
static void OPC_6502_91(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1);
    Addr   = MemReadZPWord(ZPAddr) + Regs.YR;
    MemWriteByte(Addr, Regs.AC);
    Regs.PC += 2;
}



/* Opcode $94: STY zp,x */
static void OPC_6502_94(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    MemWriteByte(ZPAddr, Regs.YR);
    Regs.PC += 2;
}



/* Opcode $95: STA zp,x */
static void OPC_6502_95(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    MemWriteByte(ZPAddr, Regs.AC);
    Regs.PC += 2;
}



/* Opcode $96: stx zp,y */
static void OPC_6502_96(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.YR;
    MemWriteByte(ZPAddr, Regs.XR);
    Regs.PC += 2;
}



/* Opcode $98: TYA */
static void OPC_6502_98(void) {
    Cycles = 2;
    Regs.AC = Regs.YR;
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 1;
}



/* Opcode $99: STA abs,y */
static void OPC_6502_99(void) {
    unsigned Addr;
    Cycles = 5;
    Addr   = MemReadWord(Regs.PC+1) + Regs.YR;
    MemWriteByte(Addr, Regs.AC);
    Regs.PC += 3;
}



/* Opcode $9A: TXS */
static void OPC_6502_9A(void) {
    Cycles = 2;
    Regs.SP = Regs.XR;
    Regs.PC += 1;
}



/* Opcode $9D: STA abs,x */
static void OPC_6502_9D(void) {
    unsigned Addr;
    Cycles = 5;
    Addr   = MemReadWord(Regs.PC+1) + Regs.XR;
    MemWriteByte(Addr, Regs.AC);
    Regs.PC += 3;
}



/* Opcode $A0: LDY #imm */
static void OPC_6502_A0(void) {
    Cycles = 2;
    Regs.YR = MemReadByte(Regs.PC+1);
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 2;
}



/* Opcode $A1: LDA (zp,x) */
static void OPC_6502_A1(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Addr = MemReadZPWord(ZPAddr);
    Regs.AC = MemReadByte(Addr);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 2;
}



/* Opcode $A2: LDX #imm */
static void OPC_6502_A2(void) {
    Cycles = 2;
    Regs.XR = MemReadByte(Regs.PC+1);
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 2;
}



/* Opcode $A4: LDY zp */
static void OPC_6502_A4(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    Regs.YR = MemReadByte(ZPAddr);
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 2;
}



/* Opcode $A5: LDA zp */
static void OPC_6502_A5(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    Regs.AC = MemReadByte(ZPAddr);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 2;
}



/* Opcode $A6: LDX zp */
static void OPC_6502_A6(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    Regs.XR = MemReadByte(ZPAddr);
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 2;
}



/* Opcode $A8: TAY */
static void OPC_6502_A8(void) {
    Cycles = 2;
    Regs.YR = Regs.AC;
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 1;
}



/* Opcode $A9: LDA #imm */
static void OPC_6502_A9(void) {
    Cycles = 2;
    Regs.AC = MemReadByte(Regs.PC+1);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 2;
}



/* Opcode $AA: TAX */
static void OPC_6502_AA(void) {
    Cycles = 2;
    Regs.XR = Regs.AC;
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 1;
}



/* Opcode $Regs.AC: LDY abs */
static void OPC_6502_AC(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    Regs.YR = MemReadByte(Addr);
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 3;
}



/* Opcode $AD: LDA abs */
static void OPC_6502_AD(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    Regs.AC = MemReadByte(Addr);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 3;
}



/* Opcode $AE: LDX abs */
static void OPC_6502_AE(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    Regs.XR = MemReadByte(Addr);
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 3;
}



/* Opcode $B0: BCS */
static void OPC_6502_B0(void) {
    BRANCH(GET_CF());
}



/* Opcode $B1: LDA (zp),y */
static void OPC_6502_B1(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Addr   = MemReadZPWord(ZPAddr);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    Regs.AC = MemReadByte(Addr + Regs.YR);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 2;
}



/* Opcode $B4: LDY zp,x */
static void OPC_6502_B4(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Regs.YR = MemReadByte(ZPAddr);
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 2;
}



/* Opcode $B5: LDA zp,x */
static void OPC_6502_B5(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Regs.AC = MemReadByte(ZPAddr);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 2;
}



/* Opcode $B6: LDX zp,y */
static void OPC_6502_B6(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.YR;
    Regs.XR = MemReadByte(ZPAddr);
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 2;
}



/* Opcode $B8: CLV */
static void OPC_6502_B8(void) {
    Cycles = 2;
    SET_OF(0);
    Regs.PC += 1;
}



/* Opcode $B9: LDA abs,y */
static void OPC_6502_B9(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    Regs.AC = MemReadByte(Addr + Regs.YR);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 3;
}



/* Opcode $BA: TSX */
static void OPC_6502_BA(void) {
    Cycles = 2;
    Regs.XR = Regs.SP;
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 1;
}



/* Opcode $BC: LDY abs,x */
static void OPC_6502_BC(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.XR)) {
        ++Cycles;
    }
    Regs.YR = MemReadByte(Addr + Regs.XR);
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 3;
}



/* Opcode $BD: LDA abs,x */
static void OPC_6502_BD(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.XR)) {
        ++Cycles;
    }
    Regs.AC = MemReadByte(Addr + Regs.XR);
    TEST_ZF(Regs.AC);
    TEST_SF(Regs.AC);
    Regs.PC += 3;
}



/* Opcode $BE: LDX abs,y */
static void OPC_6502_BE(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    Regs.XR = MemReadByte(Addr + Regs.YR);
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 3;
}



/* Opcode $C0: CPY #imm */
static void OPC_6502_C0(void) {
    Cycles = 2;
    CMP(Regs.YR, MemReadByte(Regs.PC+1));
    Regs.PC += 2;
}



/* Opcode $C1: CMP (zp,x) */
static void OPC_6502_C1(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Addr   = MemReadZPWord(ZPAddr);
    CMP(Regs.AC, MemReadByte(Addr));
    Regs.PC += 2;
}



/* Opcode $C4: CPY zp */
static void OPC_6502_C4(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    CMP(Regs.YR, MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $C5: CMP zp */
static void OPC_6502_C5(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    CMP(Regs.AC, MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $C6: DEC zp */
static void OPC_6502_C6(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr) - 1;
    MemWriteByte(ZPAddr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 2;
}



/* Opcode $C8: INY */
static void OPC_6502_C8(void) {
    Cycles = 2;
    Regs.YR = (Regs.YR + 1) & 0xFF;
    TEST_ZF(Regs.YR);
    TEST_SF(Regs.YR);
    Regs.PC += 1;
}



/* Opcode $C9: CMP #imm */
static void OPC_6502_C9(void) {
    Cycles = 2;
    CMP(Regs.AC, MemReadByte(Regs.PC+1));
    Regs.PC += 2;
}



/* Opcode $CA: DEX */
static void OPC_6502_CA(void) {
    Cycles = 2;
    Regs.XR = (Regs.XR - 1) & 0xFF;
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 1;
}



/* Opcode $CC: CPY abs */
static void OPC_6502_CC(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    CMP(Regs.YR, MemReadByte(Addr));
    Regs.PC += 3;
}



/* Opcode $CD: CMP abs */
static void OPC_6502_CD(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    CMP(Regs.AC, MemReadByte(Addr));
    Regs.PC += 3;
}



/* Opcode $CE: DEC abs */
static void OPC_6502_CE(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 6;
    Addr = MemReadWord(Regs.PC+1);
    Val  = MemReadByte(Addr) - 1;
    MemWriteByte(Addr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 3;
}



/* Opcode $D0: BNE */
static void OPC_6502_D0(void) {
    BRANCH(!GET_ZF());
}



/* Opcode $D1: CMP (zp),y */
static void OPC_6502_D1(void) {
    unsigned ZPAddr;
    unsigned Addr;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Addr   = MemReadWord(ZPAddr);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    CMP(Regs.AC, MemReadByte(Addr + Regs.YR));
    Regs.PC += 2;
}



/* Opcode $D5: CMP zp,x */
static void OPC_6502_D5(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    CMP(Regs.AC, MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $D6: DEC zp,x */
static void OPC_6502_D6(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val = MemReadByte(ZPAddr) - 1;
    MemWriteByte(ZPAddr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 2;
}



/* Opcode $D8: CLD */
static void OPC_6502_D8(void) {
    Cycles = 2;
    SET_DF(0);
    Regs.PC += 1;
}



/* Opcode $D9: CMP abs,y */
static void OPC_6502_D9(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    CMP(Regs.AC, MemReadByte(Addr + Regs.YR));
    Regs.PC += 3;
}



/* Opcode $DD: CMP abs,x */
static void OPC_6502_DD(void) {
    unsigned Addr;
    Cycles = 4;
    Addr = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.XR)) {
        ++Cycles;
    }
    CMP(Regs.AC, MemReadByte(Addr + Regs.XR));
    Regs.PC += 3;
}



/* Opcode $DE: DEC abs,x */
static void OPC_6502_DE(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 7;
    Addr = MemReadWord(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(Addr) - 1;
    MemWriteByte(Addr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 3;
}



/* Opcode $E0: CPX #imm */
static void OPC_6502_E0(void) {
    Cycles = 2;
    CMP(Regs.XR, MemReadByte(Regs.PC+1));
    Regs.PC += 2;
}



/* Opcode $E1: SBC (zp,x) */
static void OPC_6502_E1(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Addr   = MemReadZPWord(ZPAddr);
    SBC(MemReadByte(Addr));
    Regs.PC += 2;
}



/* Opcode $E4: CPX zp */
static void OPC_6502_E4(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    CMP(Regs.XR, MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $E5: SBC zp */
static void OPC_6502_E5(void) {
    unsigned char ZPAddr;
    Cycles = 3;
    ZPAddr = MemReadByte(Regs.PC+1);
    SBC(MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $E6: INC zp */
static void OPC_6502_E6(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Val    = MemReadByte(ZPAddr) + 1;
    MemWriteByte(ZPAddr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 2;
}



/* Opcode $E8: INX */
static void OPC_6502_E8(void) {
    Cycles = 2;
    Regs.XR = (Regs.XR + 1) & 0xFF;
    TEST_ZF(Regs.XR);
    TEST_SF(Regs.XR);
    Regs.PC += 1;
}



/* Opcode $E9: SBC #imm */
static void OPC_6502_E9(void) {
    Cycles = 2;
    SBC(MemReadByte(Regs.PC+1));
    Regs.PC += 2;
}



/* Opcode $EA: NOP */
static void OPC_6502_EA(void) {
    Cycles = 2;
    Regs.PC += 1;
}



/* Opcode $EC: CPX abs */
static void OPC_6502_EC(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    CMP(Regs.XR, MemReadByte(Addr));
    Regs.PC += 3;
}



/* Opcode $ED: SBC abs */
static void OPC_6502_ED(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    SBC(MemReadByte(Addr));
    Regs.PC += 3;
}



/* Opcode $EE: INC abs */
static void OPC_6502_EE(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 6;
    Addr = MemReadWord(Regs.PC+1);
    Val  = MemReadByte(Addr) + 1;
    MemWriteByte(Addr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 3;
}



/* Opcode $F0: BEQ */
static void OPC_6502_F0(void) {
    BRANCH(GET_ZF());
}



/* Opcode $F1: SBC (zp),y */
static void OPC_6502_F1(void) {
    unsigned char ZPAddr;
    unsigned Addr;
    Cycles = 5;
    ZPAddr = MemReadByte(Regs.PC+1);
    Addr   = MemReadZPWord(ZPAddr);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    SBC(MemReadByte(Addr + Regs.YR));
    Regs.PC += 2;
}



/* Opcode $F5: SBC zp,x */
static void OPC_6502_F5(void) {
    unsigned char ZPAddr;
    Cycles = 4;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    SBC(MemReadByte(ZPAddr));
    Regs.PC += 2;
}



/* Opcode $F6: INC zp,x */
static void OPC_6502_F6(void) {
    unsigned char ZPAddr;
    unsigned char Val;
    Cycles = 6;
    ZPAddr = MemReadByte(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(ZPAddr) + 1;
    MemWriteByte(ZPAddr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 2;
}



/* Opcode $F8: SED */
static void OPC_6502_F8(void) {
    SET_DF(1);
}



/* Opcode $F9: SBC abs,y */
static void OPC_6502_F9(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.YR)) {
        ++Cycles;
    }
    SBC(MemReadByte(Addr + Regs.YR));
    Regs.PC += 3;
}



/* Opcode $FD: SBC abs,x */
static void OPC_6502_FD(void) {
    unsigned Addr;
    Cycles = 4;
    Addr   = MemReadWord(Regs.PC+1);
    if (PAGE_CROSS(Addr, Regs.XR)) {
        ++Cycles;
    }
    SBC(MemReadByte(Addr + Regs.XR));
    Regs.PC += 3;
}



/* Opcode $FE: INC abs,x */
static void OPC_6502_FE(void) {
    unsigned Addr;
    unsigned char Val;
    Cycles = 7;
    Addr = MemReadWord(Regs.PC+1) + Regs.XR;
    Val  = MemReadByte(Addr) + 1;
    MemWriteByte(Addr, Val);
    TEST_ZF(Val);
    TEST_SF(Val);
    Regs.PC += 3;
}



/*****************************************************************************/
/*                           Opcode handler tables                           */
/*****************************************************************************/



/* Opcode handler table for the 6502 */
static const OPFunc OP6502Table[256] = {
    OPC_6502_00,
    OPC_6502_01,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_05,
    OPC_6502_06,
    OPC_Illegal,
    OPC_6502_08,
    OPC_6502_09,
    OPC_6502_0A,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_0D,
    OPC_6502_0E,
    OPC_Illegal,
    OPC_6502_10,
    OPC_6502_11,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_15,
    OPC_6502_16,
    OPC_Illegal,
    OPC_6502_18,
    OPC_6502_19,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_1D,
    OPC_6502_1E,
    OPC_Illegal,
    OPC_6502_20,
    OPC_6502_21,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_24,
    OPC_6502_25,
    OPC_6502_26,
    OPC_Illegal,
    OPC_6502_28,
    OPC_6502_29,
    OPC_6502_2A,
    OPC_Illegal,
    OPC_6502_2C,
    OPC_6502_2D,
    OPC_6502_2E,
    OPC_Illegal,
    OPC_6502_30,
    OPC_6502_31,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_35,
    OPC_6502_36,
    OPC_Illegal,
    OPC_6502_38,
    OPC_6502_39,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_3D,
    OPC_6502_3E,
    OPC_Illegal,
    OPC_6502_40,
    OPC_6502_41,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_45,
    OPC_6502_46,
    OPC_Illegal,
    OPC_6502_48,
    OPC_6502_49,
    OPC_6502_4A,
    OPC_Illegal,
    OPC_6502_4C,
    OPC_6502_4D,
    OPC_6502_4E,
    OPC_Illegal,
    OPC_6502_50,
    OPC_6502_51,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_55,
    OPC_6502_56,
    OPC_Illegal,
    OPC_6502_58,
    OPC_6502_59,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_5D,
    OPC_6502_5E,
    OPC_Illegal,
    OPC_6502_60,
    OPC_6502_61,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_65,
    OPC_6502_66,
    OPC_Illegal,
    OPC_6502_68,
    OPC_6502_69,
    OPC_6502_6A,
    OPC_Illegal,
    OPC_6502_6C,
    OPC_6502_6D,
    OPC_6502_6E,
    OPC_Illegal,
    OPC_6502_70,
    OPC_6502_71,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_75,
    OPC_6502_76,
    OPC_Illegal,
    OPC_6502_78,
    OPC_6502_79,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_7D,
    OPC_6502_7E,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_81,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_84,
    OPC_6502_85,
    OPC_6502_86,
    OPC_Illegal,
    OPC_6502_88,
    OPC_Illegal,
    OPC_6502_8A,
    OPC_Illegal,
    OPC_6502_8C,
    OPC_6502_8D,
    OPC_6502_8E,
    OPC_Illegal,
    OPC_6502_90,
    OPC_6502_91,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_94,
    OPC_6502_95,
    OPC_6502_96,
    OPC_Illegal,
    OPC_6502_98,
    OPC_6502_99,
    OPC_6502_9A,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_9D,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_A0,
    OPC_6502_A1,
    OPC_6502_A2,
    OPC_Illegal,
    OPC_6502_A4,
    OPC_6502_A5,
    OPC_6502_A6,
    OPC_Illegal,
    OPC_6502_A8,
    OPC_6502_A9,
    OPC_6502_AA,
    OPC_Illegal,
    OPC_6502_AC,
    OPC_6502_AD,
    OPC_6502_AE,
    OPC_Illegal,
    OPC_6502_B0,
    OPC_6502_B1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_B4,
    OPC_6502_B5,
    OPC_6502_B6,
    OPC_Illegal,
    OPC_6502_B8,
    OPC_6502_B9,
    OPC_6502_BA,
    OPC_Illegal,
    OPC_6502_BC,
    OPC_6502_BD,
    OPC_6502_BE,
    OPC_Illegal,
    OPC_6502_C0,
    OPC_6502_C1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_C4,
    OPC_6502_C5,
    OPC_6502_C6,
    OPC_Illegal,
    OPC_6502_C8,
    OPC_6502_C9,
    OPC_6502_CA,
    OPC_Illegal,
    OPC_6502_CC,
    OPC_6502_CD,
    OPC_6502_CE,
    OPC_Illegal,
    OPC_6502_D0,
    OPC_6502_D1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_D5,
    OPC_6502_D6,
    OPC_Illegal,
    OPC_6502_D8,
    OPC_6502_D9,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_DD,
    OPC_6502_DE,
    OPC_Illegal,
    OPC_6502_E0,
    OPC_6502_E1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_E4,
    OPC_6502_E5,
    OPC_6502_E6,
    OPC_Illegal,
    OPC_6502_E8,
    OPC_6502_E9,
    OPC_6502_EA,
    OPC_Illegal,
    OPC_6502_EC,
    OPC_6502_ED,
    OPC_6502_EE,
    OPC_Illegal,
    OPC_6502_F0,
    OPC_6502_F1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_F5,
    OPC_6502_F6,
    OPC_Illegal,
    OPC_6502_F8,
    OPC_6502_F9,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_FD,
    OPC_6502_FE,
    OPC_Illegal,
};



/* Opcode handler table for the 65C02 */
static const OPFunc OP65C02Table[256] = {
    OPC_6502_00,
    OPC_6502_01,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_05,
    OPC_6502_06,
    OPC_Illegal,
    OPC_6502_08,
    OPC_6502_09,
    OPC_6502_0A,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_0D,
    OPC_6502_0E,
    OPC_Illegal,
    OPC_6502_10,
    OPC_6502_11,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_15,
    OPC_6502_16,
    OPC_Illegal,
    OPC_6502_18,
    OPC_6502_19,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_1D,
    OPC_6502_1E,
    OPC_Illegal,
    OPC_6502_20,
    OPC_6502_21,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_24,
    OPC_6502_25,
    OPC_6502_26,
    OPC_Illegal,
    OPC_6502_28,
    OPC_6502_29,
    OPC_6502_2A,
    OPC_Illegal,
    OPC_6502_2C,
    OPC_6502_2D,
    OPC_6502_2E,
    OPC_Illegal,
    OPC_6502_30,
    OPC_6502_31,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_35,
    OPC_6502_36,
    OPC_Illegal,
    OPC_6502_38,
    OPC_6502_39,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_3D,
    OPC_6502_3E,
    OPC_Illegal,
    OPC_6502_40,
    OPC_6502_41,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_45,
    OPC_6502_46,
    OPC_Illegal,
    OPC_6502_48,
    OPC_6502_49,
    OPC_6502_4A,
    OPC_Illegal,
    OPC_6502_4C,
    OPC_6502_4D,
    OPC_6502_4E,
    OPC_Illegal,
    OPC_6502_50,
    OPC_6502_51,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_55,
    OPC_6502_56,
    OPC_Illegal,
    OPC_6502_58,
    OPC_6502_59,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_5D,
    OPC_6502_5E,
    OPC_Illegal,
    OPC_6502_60,
    OPC_6502_61,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_65,
    OPC_6502_66,
    OPC_Illegal,
    OPC_6502_68,
    OPC_6502_69,
    OPC_6502_6A,
    OPC_Illegal,
    OPC_65C02_6C,
    OPC_6502_6D,
    OPC_6502_6E,
    OPC_Illegal,
    OPC_6502_70,
    OPC_6502_71,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_75,
    OPC_6502_76,
    OPC_Illegal,
    OPC_6502_78,
    OPC_6502_79,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_7D,
    OPC_6502_7E,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_81,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_84,
    OPC_6502_85,
    OPC_6502_86,
    OPC_Illegal,
    OPC_6502_88,
    OPC_Illegal,
    OPC_6502_8A,
    OPC_Illegal,
    OPC_6502_8C,
    OPC_6502_8D,
    OPC_6502_8E,
    OPC_Illegal,
    OPC_6502_90,
    OPC_6502_91,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_94,
    OPC_6502_95,
    OPC_6502_96,
    OPC_Illegal,
    OPC_6502_98,
    OPC_6502_99,
    OPC_6502_9A,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_9D,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_A0,
    OPC_6502_A1,
    OPC_6502_A2,
    OPC_Illegal,
    OPC_6502_A4,
    OPC_6502_A5,
    OPC_6502_A6,
    OPC_Illegal,
    OPC_6502_A8,
    OPC_6502_A9,
    OPC_6502_AA,
    OPC_Illegal,
    OPC_6502_AC,
    OPC_6502_AD,
    OPC_6502_AE,
    OPC_Illegal,
    OPC_6502_B0,
    OPC_6502_B1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_B4,
    OPC_6502_B5,
    OPC_6502_B6,
    OPC_Illegal,
    OPC_6502_B8,
    OPC_6502_B9,
    OPC_6502_BA,
    OPC_Illegal,
    OPC_6502_BC,
    OPC_6502_BD,
    OPC_6502_BE,
    OPC_Illegal,
    OPC_6502_C0,
    OPC_6502_C1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_C4,
    OPC_6502_C5,
    OPC_6502_C6,
    OPC_Illegal,
    OPC_6502_C8,
    OPC_6502_C9,
    OPC_6502_CA,
    OPC_Illegal,
    OPC_6502_CC,
    OPC_6502_CD,
    OPC_6502_CE,
    OPC_Illegal,
    OPC_6502_D0,
    OPC_6502_D1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_D5,
    OPC_6502_D6,
    OPC_Illegal,
    OPC_6502_D8,
    OPC_6502_D9,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_DD,
    OPC_6502_DE,
    OPC_Illegal,
    OPC_6502_E0,
    OPC_6502_E1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_E4,
    OPC_6502_E5,
    OPC_6502_E6,
    OPC_Illegal,
    OPC_6502_E8,
    OPC_6502_E9,
    OPC_6502_EA,
    OPC_Illegal,
    OPC_6502_EC,
    OPC_6502_ED,
    OPC_6502_EE,
    OPC_Illegal,
    OPC_6502_F0,
    OPC_6502_F1,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_F5,
    OPC_6502_F6,
    OPC_Illegal,
    OPC_6502_F8,
    OPC_6502_F9,
    OPC_Illegal,
    OPC_Illegal,
    OPC_Illegal,
    OPC_6502_FD,
    OPC_6502_FE,
    OPC_Illegal,
};



/* Tables with opcode handlers */
static const OPFunc* Handlers[2] = {OP6502Table, OP65C02Table};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



/* Generate an IRQ */
void IRQRequest(void) {
    /* Remember the request */
    HaveIRQRequest = 1;
}



/* Generate an NMI */
void NMIRequest(void) {
    /* Remember the request */
    HaveNMIRequest = 1;
}



/* Generate a CPU RESET */
void Reset(void) {
    /* Reset the CPU */
    HaveIRQRequest = 0;
    HaveNMIRequest = 0;
    Regs.SR = 0;
    Regs.SP = 0xFF;
    Regs.PC = MemReadWord(0xFFFC);
}



/* Execute one CPU instruction */
std::tuple<unsigned, InsnStatus> ExecuteInsn(
    const ExecuteInsnCallback<bool>& BeforeExecute,
    const ExecuteInsnCallback<InsnStatus>& AfterExecute) {
    InsnStatus status = InsnStatus::None;

    /* If we have an NMI request, handle it */
    if (HaveNMIRequest) {
        HaveNMIRequest = 0;
        PUSH(PCH);
        PUSH(PCL);
        PUSH(Regs.SR);
        SET_IF(1);
        Regs.PC = MemReadWord(0xFFFA);
        Cycles = 7;
    } else if (HaveIRQRequest && GET_IF() == 0) {
        HaveIRQRequest = 0;
        PUSH(PCH);
        PUSH(PCL);
        PUSH(Regs.SR);
        SET_IF(1);
        Regs.PC = MemReadWord(0xFFFE);
        Cycles = 7;
    } else {
        /* Normal instruction - read the next opcode */
        unsigned char OPC = MemReadByte(Regs.PC);

        OpCode& opcode = OpCodes {}(OPC);
        opcode.init();

        bool ignoreStackUnderflow = BeforeExecute(opcode);

        /* Execute it */
        try {
            Handlers[CPU][OPC] ();
        } catch (const std::underflow_error& e) {
            if (!ignoreStackUnderflow) {
                throw e;
            }
        } catch (...) {
            throw;
        }

        status = AfterExecute(opcode);
    }

    /* Count cycles */
    TotalCycles += Cycles;

    /* Return the number of clock cycles needed by this insn */
    return std::make_tuple(Cycles, status);
}



/* Return the total number of cycles executed */
uint64_t GetCycles(void) {
    /* Return the total number of cycles */
    return TotalCycles;
}



/* Set the total number of cycles executed */
void SetCycles(uint64_t Cycles) {
    TotalCycles = Cycles;
}



CPURegs& GetRegs(void) {
    return Regs;
}
