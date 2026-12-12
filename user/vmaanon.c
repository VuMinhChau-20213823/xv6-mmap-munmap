#include "vmademo.h"

int
main(void)
{
  char *p = anonymous_pages(2);
  show("mmap 2 trang an danh, fd = -1", 1);
  printf("Byte dau moi trang: %d | %d\n", p[0], p[PAGE]);
  require(p[0] == 0 && p[PAGE] == 0, "gia tri ban dau");
  p[0] = 'A';
  p[PAGE] = 'B';
  printf("Sau khi ghi: %c | %c\n", p[0], p[PAGE]);
  require(p[0] == 'A' && p[PAGE] == 'B', "doc lai du lieu");
  drop(p, 2);
  show("Sau munmap", 0);
  exit(0);
}
