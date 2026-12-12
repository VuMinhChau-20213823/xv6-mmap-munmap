// kernel/sysmmap.c
// Khung thuc thi system call: sys_mmap, sys_munmap, sys_vmapolicy.
// Logic that nam trong vma.c; o day chi lay tham so tu trapframe.

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "proc.h"

extern int vma_policy;

// void *mmap(void *addr, uint64 length, int prot, int flags, int fd, uint64 offset)
// Tra ve dia chi vung map, hoac (uint64)-1 neu loi.
uint64
sys_mmap(void)
{
  uint64 addr, length, offset;
  int prot, flags, fd;

  argaddr(0, &addr);
  argaddr(1, &length);
  argint(2, &prot);
  argint(3, &flags);
  argint(4, &fd);
  argaddr(5, &offset);

  return vma_mmap(myproc(), addr, length, prot, flags, fd, offset);
}

// int munmap(void *addr, uint64 length)
// Tra ve 0 neu thanh cong, -1 neu loi.
uint64
sys_munmap(void)
{
  uint64 addr, length;

  argaddr(0, &addr);
  argaddr(1, &length);

  return vma_munmap(myproc(), addr, length);
}

// int vmapolicy(int policy): 0 = First-Fit, 1 = Best-Fit. Tra ve chinh sach cu.
uint64
sys_vmapolicy(void)
{
  int policy, old;

  argint(0, &policy);
  if(policy != 0 && policy != 1)
    return -1;
  old = vma_policy;
  vma_policy = policy;
  return old;
}

uint64
sys_msync(void)
{
  uint64 addr, length;
  int flags;

  argaddr(0, &addr);
  argaddr(1, &length);
  argint(2, &flags);

  return vma_msync(myproc(), addr, length, flags);
}

// Inspect existing user leaf mappings without allocating page tables.
static int
count_mapped_pages(struct proc *p, uint64 start, uint64 end)
{
  int mapped = 0;
  for(uint64 va = start; va < end; va += PGSIZE){
    pte_t *pte = walk(p->pagetable, va, 0);
    if(pte && (*pte & PTE_V) && (*pte & PTE_U) &&
       (*pte & (PTE_R | PTE_W | PTE_X)))
      mapped++;
  }
  return mapped;
}

// Return VMA count, preserving the existing syscall interface.
uint64
sys_vmashow(void)
{
  struct proc *p = myproc();
  int count = 0, total_virtual = 0, total_mapped = 0;
  printk("\n========== VMA STATUS ==========\n");
  printk("PID: %d\n", p->pid);
  for(struct vm_area_struct *v = p->vma_head; v; v = v->vm_next){
    int pages = VMA_LEN(v) / PGSIZE;
    int mapped = count_mapped_pages(p, v->vm_start, v->vm_end);
    printk("VMA [%p, %p)\n", (void *)v->vm_start, (void *)v->vm_end);
    printk("  Virtual pages  : %d\n", pages);
    printk("  Mapped pages   : %d\n", mapped);
    printk("  Unmapped pages : %d\n", pages - mapped);
    printk("  Mapped data    : %d KiB\n", mapped * (PGSIZE / 1024));
    total_virtual += pages;
    total_mapped += mapped;
    count++;
  }
  printk("---------- SUMMARY ----------\n");
  printk("Total VMA          : %d\n", count);
  printk("Total virtual     : %d pages\n", total_virtual);
  printk("Total mapped      : %d pages\n", total_mapped);
  printk("Total unmapped    : %d pages\n", total_virtual - total_mapped);
  printk("Total mapped data : %d KiB\n", total_mapped * (PGSIZE / 1024));
  printk("===============================\n\n");
  return count;
}

uint64
sys_freepages(void)
{
  return kfreepages();
}
