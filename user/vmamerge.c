#include "vmademo.h"

int
main(void)
{
  char *p = anonymous_pages(3);
  p[0] = 'L';
  p[2 * PAGE] = 'R';
  drop(p + PAGE, 1);
  show("Hai VMA cung thuoc tinh, cach nhau 1 trang", 2);
  char *middle = mmap(p + PAGE, PAGE, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  require(middle == p + PAGE, "map vao lo trong");
  middle[0] = 'M';
  show("Lap lo trong bang mapping cung thuoc tinh", 1);
  printf("Du lieu tu trai sang phai: %c | %c | %c\n", p[0], middle[0], p[2 * PAGE]);
  require(p[0] == 'L' && middle[0] == 'M' && p[2 * PAGE] == 'R', "du lieu sau gop");
  drop(p, 3);
  exit(0);
}
