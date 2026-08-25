#include <stdbool.h>
#include "modules/task.h"
#include "modules/uart.h"
#include "modules/pmm.h"
#include "modules/vmm.h"
#include "modules/kstring.h"


extern void switch_to_task(context_t *old_ctx, context_t *new_ctx);
extern void enter_user_mode(uint64_t entry_point, uint64_t user_sp, uint64_t kernel_sp, uint64_t satp);
extern char user_task[];
extern char user_task_end[];

static Task tasks[MAX_TASKS];
// -1 = "no task running yet, we're in kmain"
static int current_task = -1;

void tasks_init(void){
  for(int i=0; i < MAX_TASKS; i++){
    tasks[i].state = TASK_STATE_UNUSED;
    tasks[i].has_started = false;
  }
}



int task_create(void (*entry_point)(void), int stack_pages, uint64_t flags){
  if (stack_pages > MAX_TASK_PAGES) {
      uart_puts("Requested stack pages exceed limit. Clamping to MAX_TASK_PAGES.\n");
      stack_pages = MAX_TASK_PAGES;
  }

  for (int i = 0; i < MAX_TASKS; i++) {
    if (tasks[i].state == TASK_STATE_UNUSED) {
      uint64_t root_ppm_local = vmm_create_root_table();

      for (int p = 0; p < stack_pages; p++) {
          uint64_t va = TASK_STACK_VA + ((uint64_t)p * PAGE_SIZE);
          vmm_alloc_page(root_ppm_local, va, PTE_R | PTE_W | PTE_V | flags);
      }

      uint64_t stack_top = TASK_STACK_VA + ((uint64_t)stack_pages * PAGE_SIZE);
      uint64_t task_entry = (uint64_t)entry_point;
      
      tasks[i].kernel_sp = stack_top;

     if (flags & PTE_U) {
        // Allocating the .text section for the user task
        uint64_t code_pa = (uint64_t) pmm_alloc_zeroed_page();
        size_t code_size = (size_t)(user_task_end - user_task);
        memcpy((void *)code_pa, (const void *)user_task, code_size);
        vmm_map_page(root_ppm_local, TASK_TEXT_VA, code_pa, PTE_R | PTE_X | PTE_U | PTE_V);

        // Allocating the kernel stack
        vmm_alloc_page(root_ppm_local, TASK_KERNEL_STACK_VA, PTE_R | PTE_W | PTE_V);
        tasks[i].kernel_sp = TASK_KERNEL_STACK_VA + PAGE_SIZE; 

        task_entry = TASK_TEXT_VA;
      }

      tasks[i].pid = i;
      tasks[i].state = TASK_STATE_READY;
      tasks[i].context.ra = task_entry;
      tasks[i].context.sp = stack_top;
      tasks[i].context.satp = (8ULL << 60) | root_ppm_local;
      tasks[i].is_user_task = ((flags & PTE_U) != 0);
      tasks[i].has_started = false;
      return i;
    }
  }
  uart_puts("TASK LIST is full\n");
  return -1;
}



void yield(void){
  int old_task = current_task;

  if (old_task != -1) {
    tasks[old_task].state = TASK_STATE_READY;
  }

  int next_task = -1;
  for (int i = 1; i <= MAX_TASKS; i++) {
    int idx = (old_task + i) % MAX_TASKS;
    if (tasks[idx].state == TASK_STATE_READY) {
      next_task = idx;
      break;
    }
  }

  if (next_task == -1){
    return;
  }

  tasks[next_task].state = TASK_STATE_RUNNING;
  current_task = next_task;

  // Select appropriate source context (kmain vs. previous task)
  context_t *old_ctx = (old_task == -1) ? &kernel_ctx : &tasks[old_task].context;

  if (tasks[next_task].is_user_task && !tasks[next_task].has_started) {
    uart_puts("Entered user task for the first time\n");
    tasks[next_task].has_started = true;
    enter_user_mode(
      tasks[next_task].context.ra, 
      tasks[next_task].context.sp, 
      tasks[next_task].kernel_sp,
      tasks[next_task].context.satp 
    );
    return;
  }
  
  switch_to_task(old_ctx, &tasks[next_task].context); 
}



void task_exit(void) {
  int old_task = current_task;
  tasks[old_task].state = TASK_STATE_UNUSED;

  int next_task = -1;
  for (int i = 1; i <= MAX_TASKS; i++) {
    int idx = (old_task + i) % MAX_TASKS;
    if (tasks[idx].state == TASK_STATE_READY) {
      next_task = idx;
      break;
    }
  }

  if (next_task == -1) {
    uart_puts("No ready tasks left after exit!\n");
    while(1);
  }

  tasks[next_task].state = TASK_STATE_RUNNING;
  current_task = next_task;

  // Check if transitioning into a user task for the first time
  if (tasks[next_task].is_user_task && !tasks[next_task].has_started) {
    uart_puts("After task terminate\n");
    tasks[next_task].has_started = true;
    enter_user_mode(
      TASK_TEXT_VA, 
      tasks[next_task].context.sp, 
      tasks[next_task].kernel_sp,
      tasks[next_task].context.satp 
    );
    return;
  }
  
  switch_to_task(&tasks[old_task].context, &tasks[next_task].context);
}

trapframe_t* schedule_trapframe(trapframe_t *current_tf) {
    int old_task = current_task;

    if (old_task != -1 && tasks[old_task].state == TASK_STATE_RUNNING) {
        tasks[old_task].state = TASK_STATE_READY;
        tasks[old_task].tf = current_tf; 
    }

    int next_task = -1;
    for (int i = 0; i < MAX_TASKS; i++) {
        int idx = (old_task + 1 + i) % MAX_TASKS;
        if (tasks[idx].state == TASK_STATE_READY && tasks[idx].tf != NULL) {
            next_task = idx;
            break;
        }
    }

    // Safety check: Never return NULL!
    if (next_task == -1 || tasks[next_task].tf == NULL) {
        if (old_task != -1) tasks[old_task].state = TASK_STATE_RUNNING;
        return current_tf; 
    }

    tasks[next_task].state = TASK_STATE_RUNNING;
    current_task = next_task;

    return tasks[next_task].tf;
}
