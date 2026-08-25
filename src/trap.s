# trap.s
.section .text


.global trap_entry

.align 2
trap_entry:
  # 1. Swap user SP with kernel SP stored in sscratch
  csrrw sp, sscratch, sp

  # 2. Allocate stack space for trapframe (280 bytes)
  addi sp, sp, -280

  # Save general registers (x1 - x31)
  sd x1,   0(sp)
  # x2 (sp) saved below
  sd x3,   16(sp)
  sd x4,   24(sp)
  sd x5,   32(sp)
  sd x6,   40(sp)
  sd x7,   48(sp)
  sd x8,   56(sp)
  sd x9,   64(sp)
  sd x10,  72(sp)
  sd x11,  80(sp)
  sd x12,  88(sp)
  sd x13,  96(sp)
  sd x14, 104(sp)
  sd x15, 112(sp)
  sd x16, 120(sp)
  sd x17, 128(sp)
  sd x18, 136(sp)
  sd x19, 144(sp)
  sd x20, 152(sp)
  sd x21, 160(sp)
  sd x22, 168(sp)
  sd x23, 176(sp)
  sd x24, 184(sp)
  sd x25, 192(sp)
  sd x26, 200(sp)
  sd x27, 208(sp)
  sd x28, 216(sp)
  sd x29, 224(sp)
  sd x30, 232(sp)
  sd x31, 240(sp)

  # Save original user SP from sscratch
  csrr t0, sscratch
  sd   t0, 8(sp)

  # Save sstatus and sepc
  csrr t0, sstatus
  csrr t1, sepc
  sd   t0, 256(sp)
  sd   t1, 264(sp)

  # Call C trap handler: a0 = trapframe pointer, a1 = scause, a2 = stval
  mv   a0, sp
  csrr a1, scause
  csrr a2, stval
  call trap_handler

  # trap_handler returns the NEXT task's trapframe pointer in a0!
  mv sp, a0

  # Load target task's satp and switch address spaces
  ld   t0, 272(sp)
  csrw satp, t0
  sfence.vma

  # Restore CSRs for target task
  ld   t0, 256(sp)
  ld   t1, 264(sp)
  csrw sstatus, t0
  csrw sepc, t1

  # Save target task's kernel stack back into sscratch for next trap
  addi t0, sp, 280
  csrw sscratch, t0

  # Restore general registers
  ld x1,   0(sp)
  ld x3,   16(sp)
  ld x4,   24(sp)
  ld x5,   32(sp)
  ld x6,   40(sp)
  ld x7,   48(sp)
  ld x8,   56(sp)
  ld x9,   64(sp)
  ld x10,  72(sp)
  ld x11,  80(sp)
  ld x12,  88(sp)
  ld x13,  96(sp)
  ld x14,  104(sp)
  ld x15,  112(sp)
  ld x16,  120(sp)
  ld x17,  128(sp)
  ld x18,  136(sp)
  ld x19,  144(sp)
  ld x20,  152(sp)
  ld x21,  160(sp)
  ld x22,  168(sp)
  ld x23,  176(sp)
  ld x24,  184(sp)
  ld x25,  192(sp)
  ld x26,  200(sp)
  ld x27,  208(sp)
  ld x28,  216(sp)
  ld x29,  224(sp)
  ld x30,  232(sp)
  ld x31,  240(sp)

  # Restore target task's User SP directly
  ld sp, 8(sp)

  # sret flips privilege level back to U-Mode (or S-Mode depending on sstatus.SPP)
  sret
