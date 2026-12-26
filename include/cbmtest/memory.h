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



#pragma once

#include <cstdint>
#include <vector>



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



#define BASIC_ROM "basic-901226-01.bin"
#define CHARGEN_ROM "chargen-901225-01.bin"
#define KERNAL_ROM "kernal-901227-03.bin"

#define BASIC_ROM_SIZE 0x2000
#define CHARGEN_ROM_SIZE 0x1000
#define IO_ROM_SIZE 0x1000
#define KERNAL_ROM_SIZE 0x2000



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void MemWriteByte(unsigned Addr, unsigned char Val);
/* Write a byte to a memory location */

void MemWriteBytes(unsigned Addr, std::vector<unsigned char> Vals);

unsigned char MemReadByte(unsigned Addr);
/* Read a byte from a memory location */

std::vector<unsigned char> MemReadBytes(unsigned Addr, uint16_t Count);

unsigned MemReadWord(unsigned Addr);
/* Read a word from a memory location */

unsigned MemReadZPWord(unsigned char Addr);
/* Read a word from the zero page. This function differs from ReadMemW in that
** the read will always be in the zero page, even in case of an address
** overflow.
*/

void MemInit(void);
/* Initialize the memory subsystem */



/* End of memory.h */
