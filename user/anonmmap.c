#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG 4096

// Cach dung:
//   anonmmap          -> MAP_PRIVATE | MAP_ANONYMOUS (khong co file)
//   anonmmap shared   -> MAP_SHARED  | MAP_ANONYMOUS (cha/con dung chung qua fork)

int
main(int argc, char *argv[])
{
  int shared = (argc > 1 && strcmp(argv[1], "shared") == 0);
  int flags = MAP_ANONYMOUS | (shared ? MAP_SHARED : MAP_PRIVATE);

  printf("Che do: %s | MAP_ANONYMOUS (fd = -1, khong co file)\n",
         shared ? "MAP_SHARED" : "MAP_PRIVATE");

  char *p = mmap(0, 2 * PG, PROT_READ | PROT_WRITE, flags, -1, 0); // Kernel tu chon cho
  if (p == MAP_FAILED) {
    fprintf(2, "mmap anonymous failed\n");
    exit(1);
  }
  printf("mmap 2 trang an danh tai %p\n", p);

  // Lazy + zero-fill: lan doc dau tien phai ra 0.
  printf("Doc lan dau: p[0] = %d, p[%d] = %d (can = 0, 0)\n",
         p[0], PG, p[PG]);
  if (p[0] != 0 || p[PG] != 0) {
    fprintf(2, "vung anonymous khong duoc zero-fill\n");
    exit(1);
  }

  p[0] = 'A';
  p[PG] = 'B';
  printf("Sau khi ghi:  p[0] = %c, p[%d] = %c\n", p[0], PG, p[PG]);
  if (p[0] != 'A' || p[PG] != 'B') {
    fprintf(2, "doc lai khong khop\n");
    exit(1);
  }

  if (shared) {
    // MAP_SHARED | MAP_ANONYMOUS: con ghi thi cha phai thay.
    int pid = fork();
    if (pid < 0) {
      fprintf(2, "fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      printf("Con  PID %d doc p[0] = %c (can A)\n", getpid(), p[0]);
      p[0] = 'C';
      printf("Con  PID %d ghi p[0] = C\n", getpid());
      exit(0);
    }
    int status;
    wait(&status);
    printf("Cha  PID %d doc p[0] = %c (MAP_SHARED can C)\n", getpid(), p[0]);
    if (p[0] != 'C') {
      fprintf(2, "cha khong thay thay doi cua con\n");
      exit(1);
    }
  }

  if (munmap(p, 2 * PG) < 0) {
    fprintf(2, "munmap failed\n");
    exit(1);
  }
  printf("munmap OK (vung anonymous khong ghi xuong file nao)\n");
  exit(0);
}
