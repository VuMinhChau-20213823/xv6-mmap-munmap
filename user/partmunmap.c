#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG 4096
#define N  5

static void
require(int ok, const char *msg)
{
  if (!ok) {
    printf("FAIL: %s\n", msg);
    exit(1);
  }
}

// Test one forbidden access in a child so the parent survives.
static void
check_unmapped(volatile char *addr, int do_write)
{
  int pid = fork();
  require(pid >= 0, "fork failed");
  if (pid == 0) {
    if (do_write)
      *addr = 'X';
    else
      (void)*addr;
    exit(0);
  }
  int status = 0;
  require(wait(&status) == pid, "wait failed");
  require(status == -1, "unmapped access was not killed");
}

static void
show(int expected)
{
  require(vmashow() == expected, "wrong VMA count");
}

// Each case starts with a fresh mapping A B C D E.
static void
run_case(const char *name, int first, int count)
{
  printf("\n=== %s ===\n", name);
  volatile char *p = mmap(0, N * PG, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  require(p != MAP_FAILED, "mmap failed");
  for (int i = 0; i < N; i++) {
    p[i * PG] = 'A' + i;
    p[(i + 1) * PG - 1] = 'a' + i;
  }

  printf("Before: A B C D E | base=%p\n", (void *)p);
  show(1);
  printf("munmap pages %d..%d\n", first, first + count - 1);
  require(munmap((void *)(p + first * PG), count * PG) == 0,
          "partial munmap failed");

  int expected = (first > 0) + (first + count < N);
  printf("After munmap: expected %d VMA(s), %d mapped pages\n",
         expected, N - count);
  show(expected);

  printf("Surviving data: ");
  for (int i = 0; i < N; i++) {
    if (i >= first && i < first + count) {
      printf("- ");
      continue;
    }
    require(p[i * PG] == 'A' + i, "first byte corrupted");
    require(p[(i + 1) * PG - 1] == 'a' + i, "last byte corrupted");
    printf("%c ", p[i * PG]);
    p[i * PG] = 'K' + i;
    require(p[i * PG] == 'K' + i, "surviving page not writable");
  }
  printf("\n");

  for (int i = first; i < first + count; i++) {
    check_unmapped(p + i * PG, 0);
    check_unmapped(p + (i + 1) * PG - 1, 1);
    printf("Page %d: read and write blocked [PASS]\n", i);
  }

  // Remove only the remaining ranges, not the already unmapped hole.
  if (first > 0)
    require(munmap((void *)p, first * PG) == 0, "left cleanup failed");
  if (first + count < N)
    require(munmap((void *)(p + (first + count) * PG),
                   (N - first - count) * PG) == 0, "right cleanup failed");
  show(0);
  printf("%s: PASS\n", name);
}

int
main(void)
{
  printf("=== PARTIAL MUNMAP TEST ===\n");
  run_case("1. CUT MIDDLE", 2, 1);
  run_case("2. CUT HEAD", 0, 2);
  run_case("3. CUT TAIL", 3, 2);
  printf("\npartial munmap: ALL TESTS PASSED\n");
  exit(0);
}
