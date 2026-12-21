#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define FILE_NAME "twoproc.txt"

int
main(int argc, char *argv[])
{
  int flags = MAP_SHARED;
  char *mode = "MAP_SHARED";
  if (argc > 1 && strcmp(argv[1], "private") == 0) {
    flags = MAP_PRIVATE;
    mode = "MAP_PRIVATE";
  }
  printf("Che do: %s\n", mode);

  int fd = open(FILE_NAME, O_RDWR);
  if (fd < 0) {
    fprintf(2, "Chua tao file. Tao file truoc VD: echo hello > twoproc.txt\n");
    exit(1);
  }
  char buf[100];
  int n = read(fd, buf, sizeof(buf) - 1);
  if (n < 0) {
    fprintf(2, "read failed\n");
    exit(1);
  }
  buf[n] = 0;
  printf("Noi dung file ban dau (truoc khi sua): %s", buf);

  char *p = mmap(0, 1, PROT_READ | PROT_WRITE, flags, fd, 0);
  if (p == MAP_FAILED) {
    fprintf(2, "mmap failed\n");
    close(fd);
    exit(1);
  }
  close(fd);

  printf("Truoc khi sua: p[0] = %c\n", p[0]);
  p[0] = 'H';
  printf("Sau khi sua:   p[0] = %c\n", p[0]);

  int result = munmap(p, 1);
  if (result < 0) {
    fprintf(2, "munmap failed\n");
    exit(1);
  }
  printf("munmap OK\n");

  // Mo lai file va doc tu dia de xem munmap co ghi nguoc khong.
  fd = open(FILE_NAME, O_RDONLY);
  if (fd < 0) {
    fprintf(2, "cannot reopen file\n");
    exit(1);
  }
  //char buf[100];
  n = read(fd, buf, sizeof(buf) - 1);
  close(fd);
  if (n < 0) {
    fprintf(2, "read failed\n");
    exit(1);
  }
  buf[n] = 0;
  printf("Noi dung file tren dia sau munmap: %s", buf);

  exit(0);
}
