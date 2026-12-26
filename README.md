libcbmtest
==========

`libcbmtest` is a Commodore 64 debugging/unit-testing
simulator with a `gdb`-like style of commands based on
the modified version of the `sim65` program originally
developed by _Ullrich von Bassewitz_.

## Version

Version 1.0.0 (2026-12-26)

## Installation

The easiest way to install the latest version of [libcbmtest] is from a pre-packaged RPM file:

    $ sudo rpm --import https://github.com/pawelkrol/libcbmtest/raw/refs/heads/initial/RPM-GPG-KEY-libcbmtest
    $ sudo rpm -Uvh https://github.com/pawelkrol/libcbmtest/releases/download/libcbmtest-1.0.0/libcbmtest-1.0.0-1.fc45.x86_64.rpm
    $ sudo rpm -Uvh https://github.com/pawelkrol/libcbmtest/releases/download/libcbmtest-1.0.0/libcbmtest-devel-1.0.0-1.fc45.x86_64.rpm

Alternatively, you can clone the repository:

    $ git clone https://github.com/pawelkrol/libcbmtest.git

Install build, test and runtime libraries:

    $ sudo dnf install boost-devel cppcheck doctest-devel iwyu pipx
    $ pipx install cpplint

Compile and install the library:

    $ cd libcbmtest
    $ make
    $ make verify
    $ sudo make install

Uninstall files from the system:

    $ sudo make uninstall

Remove all compiled objects:

    $ make distclean

## API

Link the program against `libcbmtest.so` and execute it:

    $ g++ -lcbmtest -o test test.cpp
    $ ./test

Read the compiled 6510 program binary along with the associated label log:

    #include <cbmtest/cbmsim.h>

    cbmsim simulator = cbmsim("program.prg", "program.log");

Initialise the simulator (clear the memory, load program data into memory, reset the CPU):

    simulator.init();

Execute a single routine until it returns:

    #include <cbmtest/cbmtest.h>

    call(simulator, "my_routine");

Read 1 data byte from memory at the specified address:

    #include <cbmtest/memory.h>

    unsigned char value = MemReadByte(0x7f3f);

Write 1 data byte into memory at the specified address:

    #include <cbmtest/memory.h>

    MemWriteByte(0x7f3f, 0x00);

Read 1 data byte from memory at the specified label:

    #include <cbmtest/cbmprog.h>
    #include <cbmtest/memory.h>

    cbmprog& program = simulator.program();
    unsigned char value = MemReadByte(program.labels().at("my_label"));

Write 1 data byte into memory at the specified label:

    #include <cbmtest/cbmprog.h>
    #include <cbmtest/memory.h>

    cbmprog& program = simulator.program();
    MemWriteByte(program.labels().at("number"), 0x80);

Read sequence of 6 data bytes from memory at the specified address:

    #include <vector>

    #include <cbmtest/memory.h>

    std::vector<unsigned char> values = MemReadBytes(0x1000, 6);

Write sequence of 6 data bytes into memory at the specified address:

    #include <vector>

    #include <cbmtest/memory.h>

    std::vector<unsigned char> values = { 0x10, 0x4c, 0x8c, 0x10, 0x4c, 0x90 };
    MemWriteBytes(0x1000, values);

Read sequence of 6 data bytes from memory at the specified label:

    #include <vector>

    #include <cbmtest/cbmprog.h>
    #include <cbmtest/memory.h>

    cbmprog& program = simulator.program();
    std::vector<unsigned char> values = MemReadBytes(program.labels().at("my_label"), 6);

Write sequence of 6 data bytes into memory at the specified label:

    #include <vector>

    #include <cbmtest/cbmprog.h>
    #include <cbmtest/memory.h>

    cbmprog& program = simulator.program();
    std::vector<unsigned char> values = { 0x00, 0x40, 0x80, 0xc0, 0x00, 0x40 };
    MemWriteBytes(program.labels().at("my_label"), values);

Read current register value:

    #include <cbmtest/6502.h>

    CPURegs& Regs = GetRegs();

    unsigned AC = Regs.AC; // accumulator
    unsigned XR = Regs.XR; // X register
    unsigned YR = Regs.YR; // Y register
    unsigned PC = Regs.PC; // program counter
    unsigned SP = Regs.SP; // stack pointer

Write new register value:

    #include <cbmtest/6502.h>

    CPURegs& Regs = GetRegs();

    Regs.AC = 0xd5;   // accumulator
    Regs.XR = 0x40;   // X register
    Regs.YR = 0x00;   // Y register
    Regs.PC = 0x0900; // program counter
    Regs.SP = 0xff;   // stack pointer

Get label at a specified address:

    #include <optional>
    #include <string_view>

    #include <cbmtest/6502.h>
    #include <cbmtest/cbmprog.h>

    cbmprog& program = simulator.program();
    CPURegs& Regs = GetRegs();
    std::optional<std::string_view> label = program.has_label(Regs.PC);

Place a breakpoint at the start of the given function:

    #include <cassert>

    #include <cbmtest/cbmtest.h>

    bool success = breakpoint(simulator, "my_subroutine");
    assert(success);

Place a breakpoint at the given memory address:

    #include <cassert>

    #include <cbmtest/cbmtest.h>

    bool success = breakpoint(simulator, 0x10f6);
    assert(success);

Evaluate a custom breakpoint callback at every step:

    #include <cassert>
    #include <optional>
    #include <string_view>

    #include <cbmtest/6502.h>
    #include <cbmtest/cbmtest.h>
    #include <cbmtest/watchpoint.h>

    CustomBreakpoint callback = [&program](CPURegs& Regs) -> bool {
        std::optional<std::string_view> label = program.has_label(Regs.PC);
        if (label.has_value() && label.value() == "my_label" && Regs.XR == 0x01 && Regs.YR == 0x04) {
            return true;
        } else {
            return false;
        }
    };

    bool success = breakpoint(simulator, callback);
    assert(success);

Remove the breakpoint on the given function:

    #include <cbmtest/cbmtest.h>

    clear(simulator, "my_subroutine");

Remove the breakpoint on the given memory address:

    #include <cbmtest/cbmtest.h>

    clear(simulator, 0x1418);

Continue the program after being stopped by a breakpoint:

    #include <cbmtest/cbmtest.h>

    cont(simulator);

Execute the rest of the current function:

    #include <cbmtest/cbmtest.h>

    finish(simulator);

Execute the current source line and move it to the next one (skip over any function calls):

    #include <cbmtest/cbmtest.h>

    next(simulator);

Execute the current source line and move it to the next one (step into any function calls):

    #include <cbmtest/cbmtest.h>

    step(simulator);

Show the function call stack:

    #include <string>

    #include <cbmtest/cbmtest.h>

    std::string trace = backtrace(simulator);

Run the program from the specified address:

    #include <cbmtest/cbmtest.h>

    run(simulator, 0x0900);

Run the program from the specified label for a given maximum number of cycles:

    #include <cstdint>

    #include <cbmtest/cbmprog.h>
    #include <cbmtest/cbmtest.h>

    cbmprog& program = simulator.program();
    uint16_t start = program.has_label("my_program").value()->second;
    uint64_t max_cycles = 10;
    run(simulator, start, nullptr, max_cycles);

Collect detailed execution log at every instruction:

    #include <sstream>

    #include <cbmtest/cbmtest.h>

    std::ostringstream oss;

    call(simulator, "my_program", &oss);
    cont(simulator, &oss);
    finish(simulator, &oss);
    next(simulator, &oss);
    step(simulator, &oss);
    run(simulator, 0x0900, &oss);

Configure memory via I/O register:

    #include <cbmtest/memory.h>

    MemWriteByte(0x0001, 0x37);
    MemWriteByte(0x0001, 0x34);

## Copyright and Licence

Copyright © 2026 by Pawel Krol.

This software is distributed under the terms of the MIT
license. See [LICENSE] for more information.


[LICENSE]: https://github.com/pawelkrol/libcbmtest/blob/master/LICENSE.md
