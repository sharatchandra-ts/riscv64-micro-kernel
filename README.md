# RISC-V 64-bit Micro Kernel

A small operating-system kernel for the 64-bit RISC-V architecture, written in C and assembly. The kernel is designed to run under QEMU using the `virt` machine and OpenSBI firmware.

The implementation currently provides:

- RV64 S-mode kernel execution
- A BSS-zeroing boot stub
- 4 KB physical page allocation
- Sv39 three-level page tables
- Identity-mapped kernel memory
- UART16550 output
- SBI timer support
- Supervisor trap handling
- Cooperative task switching
- Separate supervisor and user address spaces
- A simple round-robin task scheduler

## Requirements

Building and running the kernel requires:

- GNU Make
- A RISC-V 64-bit cross compiler
- QEMU for RISC-V 64
- OpenSBI

The Makefile expects the compiler binary to be available as:

```sh
riscv64-elf-gcc
```

An OpenSBI firmware file is also required when starting QEMU:

```text
opensbi/bin/platform/generic/firmware/fw_dynamic.bin
```

## Building

Compile the kernel with:

```sh
make
```

This produces:

```text
build/kernel.elf
```

Clean build artifacts with:

```sh
make clean
```

Enable verbose command output with:

```sh
make V=1
```

The compiler uses freestanding RISC-V settings:

```text
-mcmodel=medany
-msmall-data-limit=0
-nostdlib
-fno-builtin
-ffreestanding
```

## Running

Start the kernel under QEMU with:

```sh
qemu-system-riscv64 \
    -machine virt \
    -smp 1 \
    -m 128M \
    -nographic \
    -bios opensbi/bin/platform/generic/firmware/fw_dynamic.bin \
    -kernel build/kernel.elf
```

The kernel writes output through the NS16550-compatible UART at `0x10000000`.

Example startup output:

```text
Hello World!
Paging enabled successfully!
task: A
task: B
```

Exit QEMU with `Ctrl-a`, followed by `x`.

## Configuration

Hardware addresses and memory layout are defined in `config.mk`:

```text
UART_ADDR       0x10000000
UART_END_ADDR   0x10000fff
CLINT_ADDR      0x2000000
RAM_START_ADDR  0x80200000
RAM_SIZE        0x7E00000
```

The kernel reserves a 64 KB stack at the top of the configured RAM region. The remainder of memory between `_page_alloc_start` and `_page_alloc_end` is available to the physical memory allocator.

## Source Layout

```text
src/
    kernel.c             Kernel initialization and startup
    start.s              RISC-V boot entry point
    trap.s               Trap entry and register save/restore
    trap_handler.c       S-mode trap dispatch
    switch_context.s     Task context switching
    user_entry.s         User task entry trampoline
    user_task.s          Embedded user task code
    modules/
        pmm.c            Physical page bump allocator
        vmm.c            Sv39 virtual memory manager
        task.c           Task creation and scheduling
        uart.c           UART output routines
        time.c           RISC-V time CSR and SBI timer support
        kstring.c        Kernel string and memory functions

include/
    modules/             Public headers for kernel modules

linker.ld                Kernel memory layout
config.mk                Hardware and memory configuration
Makefile                 Build configuration
compile_flags.txt        Editor and clangd RISC-V flags
```

## Memory Management

The physical memory manager allocates 4 KB pages from the page pool established by `linker.ld`.

```text
Physical page size: 4 KB
Allocator:          bump allocator
Reset:              pmm_free_page()
```

The virtual memory manager implements Sv39 paging:

- 39-bit virtual address space
- 512-entry page tables
- 4 KB leaf pages
- 9-bit virtual page numbers at each level
- `PTE_V`, `PTE_R`, `PTE_W`, `PTE_X`, and `PTE_U` permissions

The kernel creates an Sv39 root page table and identity maps:

- `.text`
- `.rodata`
- `.data`
- `.bss`
- Kernel stack
- UART registers

## Tasks

Tasks are managed in `src/modules/task.c`.

The task table supports:

```text
Maximum tasks: 16
Maximum stack: 3 pages
Stack size:    4 KB per page
```

Tasks may execute with supervisor or user permissions. User tasks receive:

- A private Sv39 address space
- One or more user stack pages
- A mapped executable text page
- A 4 KB supervisor stack
- A PTE user permission flag

Context switching saves and restores the callee-saved RISC-V registers, changes `satp`, flushes the TLB, and resumes at the saved return address.

The timer trap invokes `yield()` and advances to the next ready task.

## Traps

`trap_entry` is installed into `stvec` by `trap_init()`.

On entry:

1. Swap the supervisor stack pointer using `sscratch`.
2. Save general registers.
3. Read `scause`, `sepc`, and `stval`.
4. Call `trap_handler()`.
5. Restore registers.
6. Return with `sret`.

The C trap handler supports:

- Supervisor timer interrupts
- Illegal instructions
- Environment calls from U-mode

Unknown exceptions and supervisor ecalls halt execution.

## Current Limitations

- The physical allocator does not reclaim individual pages.
- Virtual memory does not support superpages.
- The scheduler is round-robin and timer-driven.
- Task state is not persistent across address spaces.
- Illegal instruction handling advances the faulting instruction by 2 or 4 bytes.
- Exception and interrupt handling is incomplete.
- No filesystem or persistent storage is implemented.
- No virtual console or shell is implemented.

## License

Licensed under the Apache License 2.0.
