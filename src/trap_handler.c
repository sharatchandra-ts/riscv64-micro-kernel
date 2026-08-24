#include <stdint.h>
#include "modules/uart.h"
#include "modules/time.h"
#include "modules/task.h"

#define SCAUSE_INTERRUPT_BIT (1ULL << 63)
#define INTERRUPT_S_TIMER 5LL
#define EXCEPTION_ILLEGAL_INST 2LL
#define EXCEPTION_ECALL_U 8LL
// Define how many timer ticks to wait for the next interrupt
#define TIMER_INTERVAL  100000ULL

uint64_t trap_handler(uint64_t scause, uint64_t sepc, uint64_t stval){

  // Top bit (63 in RV64) indicates an Interrupt vs Exception
  if (scause & SCAUSE_INTERRUPT_BIT){
    uint64_t interrupt_id = scause & ~SCAUSE_INTERRUPT_BIT;
    // uart_putf("An interrupt occured with ID: %d\n", interrupt_id);

    switch (interrupt_id) {
      case INTERRUPT_S_TIMER:
        // Set the next interrupt intervel
        sbi_set_timer(get_time() + TIMER_INTERVAL);

        tick_handler();
        yield();
        break;
      default:
        uart_putf("An unknown interrupt occurred with ID: %d\n", interrupt_id);
        break;
    }


    // For interrupts, return original sepc to resume where interrupted
    return sepc;

  } else {
    uint64_t exception_id = scause & ~SCAUSE_INTERRUPT_BIT;
    uart_putf("Exception %d at PC 0x%lx (Trap Value / Fault Address: 0x%lx)\n", exception_id, sepc, stval);

    switch(exception_id){
      case EXCEPTION_ILLEGAL_INST:
        uart_putf("Illegal instruction: %d. ", stval);
        uart_puts("Skipping instruction.\n");
        // Normal 4 byte instructions
        if((*(uint16_t *)sepc & 0x3) == 0x3)
          sepc += 4;
        // Special 2 Byte instructions
        else
          sepc += 2;
        break;

      case EXCEPTION_ECALL_U:
        uart_puts("Environment call from U-mode\n");
        //while(1);
        break;

      default:
        uart_puts("Unknown Exception\n");
        while (1);
    }
  }
  return sepc;
}
// TODO: Implement handling of more exceptions and interrupts
