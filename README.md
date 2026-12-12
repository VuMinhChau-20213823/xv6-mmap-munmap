# xv6-riscv: Memory Mapping Subsystem

**Operating Systems Project | Group 3 | Week 8 — Final Integration**

## 1. Overview

This project extends the xv6 RISC-V teaching operating system with a memory mapping subsystem. It implements virtual memory areas (VMAs), demand paging, file-backed and anonymous mappings, partial unmapping, memory protection, and synchronisation of modified shared mappings with their backing files.

The goal is to provide a lightweight implementation of memory mapping and demonstrate its correctness through dedicated user-space tests.

## 2. Features

| Feature | Implementation |
| --- | --- |
| `mmap()` and `munmap()` | Create and remove virtual memory mappings. |
| Per-process VMA management | Maintain a sorted, non-overlapping VMA list with up to 16 slots per process. |
| First Fit / Best Fit | Select available virtual address ranges using configurable allocation policies. |
| Lazy page allocation | Allocate or obtain physical data pages on demand when a valid mapping is accessed. |
| File-backed mappings | Support `MAP_SHARED` and `MAP_PRIVATE` mappings. |
| Anonymous mappings | Provide zero-initialised memory without a backing file. |
| Memory protection | Validate mapping permissions and reject invalid accesses. |
| Partial unmapping | Remove mappings from the beginning, middle or end of a VMA. |
| VMA splitting and merging | Update VMA boundaries and merge compatible adjacent regions. |
| Dirty write-back | Track modified shared file-backed pages and write changes back to the file. |
| Fork inheritance | Preserve VMA metadata and private/shared mapping semantics across `fork()`. |
| Shared physical pages | Use shared file-page caching and shared anonymous objects. |
| `msync()` | Explicitly synchronise dirty shared file-backed pages using `MS_SYNC`. |
| Memory leak diagnostics | Count free physical pages and test 500 allocation/unmapping cycles. |

## 3. System Call Interface

```c
void *mmap(void *addr, uint length, int prot, int flags,
           int fd, int offset);
int munmap(void *addr, uint length);
int msync(void *addr, uint64 length, int flags);
int vmapolicy(int policy);
int vmashow(void);
int freepages(void);
```

| System call | Description | Return value |
| --- | --- | --- |
| `mmap()` | Create a mapping; `addr = 0` lets the kernel select its location. | Starting virtual address or `MAP_FAILED`. |
| `munmap()` | Remove a mapped range. | `0` on success, `-1` on failure. |
| `msync()` | Synchronise a mapped range with its backing file where applicable. | `0` on success, `-1` on failure. |
| `vmapolicy()` | Select First Fit (`0`) or Best Fit (`1`). | Previous policy or `-1` for an invalid policy. |
| `vmashow()` | Display the current process's VMAs and mapped-page counts. | Number of active VMAs. |
| `freepages()` | Count physical pages in the kernel allocator's free list. | Number of free physical pages. |

Mapping lengths are specified in bytes. The kernel rounds mapping lengths to page boundaries. Each page is 4096 bytes (4 KiB). File offsets must be page-aligned; a nonzero mapping address is a hint, not a fixed-address guarantee.

### Example: anonymous mapping

```c
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int main(void)
{
  volatile char *p = mmap(0, 4096, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if ((void *)p == MAP_FAILED)
    exit(1);

  p[0] = 'A';
  printf("Value: %c\n", p[0]);

  if (munmap((void *)p, 4096) != 0)
    exit(1);
  exit(0);
}
```

## 4. Implementation Architecture

```text
User program
     | mmap / munmap / msync / diagnostic calls
     v
System call interface (syscall.c, sysmmap.c)
     |
     +--> VMA management (vma.c, vma.h)
     |         |-- Address selection and VMA updates
     |         |-- File-backed and anonymous mappings
     |         |-- Sharing, protection and write-back
     |         +-- Fork inheritance
     |
     +--> Physical allocator (kalloc.c): free-page diagnostics

Memory access --> Page fault (trap.c) --> vma_fault()
                     --> Physical page / page-table mapping (vm.c)
```

| File | Responsibility |
| --- | --- |
| `kernel/vma.c` | Core mapping, unmapping, fault handling, sharing and write-back logic. |
| `kernel/vma.h` | VMA structures, constants and allocation policies. |
| `kernel/proc.c`, `kernel/proc.h` | Per-process VMA state and process lifecycle integration. |
| `kernel/trap.c` | Dispatch user page faults to the mapping subsystem. |
| `kernel/vm.c` | Page-table operations. |
| `kernel/sysmmap.c` | System call handlers and VMA diagnostics. |
| `kernel/kalloc.c` | Physical page allocation, reclamation and free-page counting. |
| `kernel/syscall.c`, `kernel/syscall.h` | System call registration and dispatch. |
| `user/user.h`, `user/usys.pl` | User-space system call declarations and stubs. |
| `user/` | Demonstration and test programs. |
| `Makefile` | Build configuration and registration of user programs. |

## 5. Build and Run on Ubuntu

Requirements: GNU Make, a RISC-V GCC/binutils toolchain, QEMU 7.2 or later, and `bc`.

```bash
sudo apt update
sudo apt install build-essential git gcc-riscv64-linux-gnu \
  binutils-riscv64-linux-gnu qemu-system-misc bc

git clone https://github.com/VuMinhChau-20213823/xv6-mmap-munmap.git
cd xv6-mmap-munmap
make clean
make qemu CPUS=1
```

Check `qemu-system-riscv64 --version` if the build reports a QEMU version error. Older Ubuntu releases may need a newer QEMU installation.

Run the tests at the xv6 shell prompt (`$`), not the Ubuntu shell. To exit QEMU, press `Ctrl+A`, release, then press `X`.

## 6. Testing and Verification

| xv6 command | Verification objective |
| --- | --- |
| `mmaptest` | General mapping and protection regression tests. |
| `mmap` | Single-process shared file mapping and write-back. |
| `mmap private` | Private modifications do not update the backing file. |
| `twommap` | Shared file mapping across two processes and write-back. |
| `anonmmap` | Anonymous mapping, zero-fill and read/write access. |
| `partmunmap` | Partial unmapping and preservation of surviving data. |
| `lazyfault` | Demand paging, mapped-page counts and invalid access handling. |
| `anonfork` | Private/shared anonymous mapping inheritance and isolation. |
| `msynctest` | Explicit synchronisation, partial-range flushing and error cases. |
| `500cycle` | Repeated physical page allocation and reclamation. |

### Suggested demonstration sequence

Run these commands inside xv6:

```sh
mmaptest
anonmmap
partmunmap
lazyfault
anonfork
500cycle
```

For the file-backed demonstrations, reset the test file before each run because these programs may modify it:

```sh
echo hello > twoproc.txt
mmap
cat twoproc.txt

echo hello > twoproc.txt
mmap private
cat twoproc.txt

echo hello > twoproc.txt
twommap

echo hello > twoproc.txt
msynctest
```

### Lazy page faulting

The `lazyfault` test reserves a 1 GiB virtual range on an xv6 instance configured with 128 MiB of RAM. It accesses selected pages and uses `vmashow()` to distinguish reserved virtual pages from actual mapped data pages. Kernel page-fault and page-map logs provide additional diagnostics.

### 500-cycle memory leak test

The test performs a warm-up cycle to establish page-table structures, then repeats mapping, touching and unmapping anonymous private memory 500 times. `freepages()` measures the allocator's free list after cleanup. The supplied Week 8 test build checks this count after every cycle and reports progress every 100 cycles.

Expected success criterion: all 500 cycles complete and the free-page count remains equal to the post-warm-up baseline. A stable count is evidence of no detected net physical-page loss in this workload, not proof that all kernel paths are leak-free.

## 7. Scope and Limitations

- This is an educational xv6 implementation, not a complete Linux/POSIX `mmap` implementation.
- The allocation policy is system-wide, while VMA metadata is maintained per process.
- The VMA table has a fixed capacity of 16 entries per process.
- Only `MS_SYNC` is supported for `msync()`.
- `freepages()` counts global free physical pages, so unrelated allocation activity can affect measurements. Use an otherwise idle xv6 instance for reproducible tests.
- Warm-up excludes initial allocations from the measured baseline. Tests cover specific workloads; actual results should be verified on QEMU.

## 8. References and Acknowledgements

This project is based on the MIT xv6 RISC-V teaching operating system. The original xv6 source, acknowledgements and license are retained in this repository.

- [MIT xv6-riscv](https://github.com/mit-pdos/xv6-riscv)
- [MIT Operating System Engineering](https://pdos.csail.mit.edu/6.1810/)

See `LICENSE` for licensing information and `README` for the original xv6 documentation.
