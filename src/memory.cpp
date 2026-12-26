// Copyright © 2002-2012 Ullrich von Bassewitz

/*****************************************************************************/
/*                                                                           */
/*                                 memory.h                                  */
/*                                                                           */
/*                  Memory subsystem for the 6502 simulator                  */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2002-2012, Ullrich von Bassewitz                                      */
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



#include <cassert>
#include <cstdint>
#include <cstring>

#include <format>
#include <optional>
#include <ranges>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/path.hpp>

#include "cbmtest/fileutils.h"
#include "cbmtest/memconf.h"
#include "cbmtest/memory.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* THE memory */
static unsigned char Mem[0x10000];

static unsigned char Basic[BASIC_ROM_SIZE];
static unsigned char CharGen[CHARGEN_ROM_SIZE];
static unsigned char IO[IO_ROM_SIZE];
static unsigned char Kernal[KERNAL_ROM_SIZE];



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



static void LoadROM(const char *Rom, unsigned char TargetMem[], std::size_t TargetSize) {
    std::optional<boost::filesystem::path> rom = find_shared_resource(boost::filesystem::path("cbmtest") / Rom);
    if (!rom.has_value()) {
        fail(std::format("File not found: {}", Rom));
    }

    auto [rom_data, rom_size] = read_file(rom.value());

    assert(rom_data && "Empty ROM file");
    assert(rom_size == TargetSize && "Invalid ROM file");

    memcpy(TargetMem, rom_data.get(), TargetSize);
}



void MemWriteByte(unsigned Addr, unsigned char Val) {
/* Write a byte to a memory location */
    MemConf memoryConfiguration = MemConf(Mem[0x0001]);

    if (Addr < 0xd000) {
        return memoryConfiguration.writeTo0000ToCFFF(Addr, Val, Mem);
    } else if (0xd000 <= Addr && Addr < 0xe000) {
        return memoryConfiguration.writeToD000ToDFFF(Addr, Val, Mem, IO);
    } else if (0xe000 <= Addr && Addr < 0x10000) {
        return memoryConfiguration.writeToE000ToFFFF(Addr, Val, Mem);
    }

    fail(std::format("Write into invalid memory address: ${:X}", Addr));
    __builtin_unreachable();
}



void MemWriteBytes(unsigned Addr, std::vector<unsigned char> Vals) {
    for (auto [Index, Val] : std::views::enumerate(Vals)) {
        // "Val" is a reference to "Data[Index]":
        MemWriteByte(Addr + Index, Val);
    }
}



unsigned char MemReadByte(unsigned Addr) {
/* Read a byte from a memory location */
    MemConf memoryConfiguration = MemConf(Mem[0x0001]);

    if (Addr < 0xa000) {
        return memoryConfiguration.readFrom0000To9FFF(Addr, Mem);
    } else if (0xa000 <= Addr && Addr < 0xc000) {
        return memoryConfiguration.readFromA000ToBFFF(Addr, Mem, Basic);
    } else if (0xc000 <= Addr && Addr < 0xd000) {
        return memoryConfiguration.readFromC000ToCFFF(Addr, Mem);
    } else if (0xd000 <= Addr && Addr < 0xe000) {
        return memoryConfiguration.readFromD000ToDFFF(Addr, Mem, CharGen, IO);
    } else if (0xe000 <= Addr && Addr < 0x10000) {
        return memoryConfiguration.readFromE000ToFFFF(Addr, Mem, Kernal);
    }

    fail(std::format("Read from invalid memory address: ${:X}", Addr));
    __builtin_unreachable();
}



std::vector<unsigned char> MemReadBytes(unsigned Addr, uint16_t Count) {
    std::vector<unsigned char> Data(Count);

    for (auto [Index, Val] : std::views::enumerate(Data)) {
        // "Val" is a reference to "Data[Index]":
        Val = MemReadByte(Addr + Index);
    }

    return Data;
}



unsigned MemReadWord(unsigned Addr) {
/* Read a word from a memory location */
    unsigned W = MemReadByte(Addr++);
    return (W | (MemReadByte(Addr) << 8));
}



unsigned MemReadZPWord(unsigned char Addr) {
/* Read a word from the zero page. This function differs from ReadMemW in that
** the read will always be in the zero page, even in case of an address
** overflow.
*/
    unsigned W = MemReadByte(Addr++);
    return (W | (MemReadByte(Addr) << 8));
}



void MemInit(void) {
/* Initialize the memory subsystem */
    /* Fill memory with illegal opcode */
    memset(Mem, 0xFF, sizeof(Mem));

    /* Set RESET vector to 0x0200 */
    Mem[0xFFFC] = 0x00;
    Mem[0xFFFD] = 0x02;

    LoadROM(BASIC_ROM, Basic, BASIC_ROM_SIZE);
    LoadROM(CHARGEN_ROM, CharGen, CHARGEN_ROM_SIZE);
    LoadROM(KERNAL_ROM, Kernal, KERNAL_ROM_SIZE);

    memcpy(IO, Kernal + 0x0cb9, 0x0030);
    memset(IO + 0x0030, 0xFF, sizeof(IO) - 0x0030);
}
