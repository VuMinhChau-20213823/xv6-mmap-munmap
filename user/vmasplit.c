#include "vmademo.h"

int
main(void)
{
  char *p = anonymous_pages(5);
  show("Mot VMA gom 5 trang", 1);
  printf("Go khoang giua [%p, %p)\n", (void *)(p + 2 * PAGE), (void *)(p + 3 * PAGE));
  drop(p + 2 * PAGE, 1);
  show("Hai VMA, moi VMA 2 trang; khoang giua la lo trong", 2);
  drop(p, 5);
  exit(0);
}
