#include "vmademo.h"

static void
run(int flags)
{
  volatile char *p = mmap(0, 3 * PAGE, PROT_READ | PROT_WRITE,
                          flags | MAP_ANONYMOUS, -1, 0);
  require(p != MAP_FAILED, "mmap");
  p[0] = 7;
  int pid = fork();
  require(pid >= 0, "fork");
  if(pid == 0){
    require(p[0] == 7, "gia tri ke thua");
    require(munmap((void *)(p + PAGE), PAGE) == 0, "tach VMA cua con");
    require(p[2 * PAGE] == 0, "trang lazy ban dau");
    p[0] = 9;
    p[2 * PAGE] = 11;
    printf("Con: trang 0 = %d, trang 2 = %d\n", p[0], p[2 * PAGE]);
    exit(0);
  }
  int status;
  require(wait(&status) == pid && status == 0, "cho con");
  int first = p[0];
  int lazy = p[2 * PAGE];
  int shared = flags == MAP_SHARED;
  printf("%s: cha doc %d, %d | ky vong %d, %d\n",
         shared ? "SHARED" : "PRIVATE", first, lazy,
         shared ? 9 : 7, shared ? 11 : 0);
  require(first == (shared ? 9 : 7) && lazy == (shared ? 11 : 0),
          "du lieu sau fork");
  p[PAGE] = 3;
  require(p[PAGE] == 3, "trang giua cua cha");
  require(munmap((void *)p, 3 * PAGE) == 0, "munmap");
}

int
main(void)
{
  run(MAP_SHARED);
  run(MAP_PRIVATE);
  printf("anonfork: PASS\n");
  exit(0);
}
