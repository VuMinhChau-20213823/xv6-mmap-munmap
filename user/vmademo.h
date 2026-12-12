// Common setup for the six Task 1 user commands.
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PAGE 4096

static inline void
require(int ok, const char *operation)
{
  if(!ok){
    fprintf(2, "LOI: %s\n", operation);
    exit(1);
  }
}

static inline char *
anonymous_pages(int pages)
{
  char *p = mmap(0, pages * PAGE, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  require(p != MAP_FAILED, "mmap");
  return p;
}

static inline void
drop(char *p, int pages)
{
  require(munmap(p, pages * PAGE) == 0, "munmap");
}

static inline void
show(const char *step, int expected)
{
  printf("\n%s\n", step);
  require(vmashow() == expected, "so VMA khac du kien");
}
