#include "vmademo.h"

int
main(void)
{
  char *p = anonymous_pages(5);
  for(int i = 0; i < 5; i++)
    p[i * PAGE] = 'A' + i;
  show("Ban dau: A B C D E", 1);
  drop(p, 1);
  show("Go dau A: start tang 1 trang, con B C D E", 1);
  drop(p + 4 * PAGE, 1);
  show("Go duoi E: end giam 1 trang, con B C D", 1);
  drop(p + 2 * PAGE, 1);
  show("Go giua C: con hai khoang rieng", 2);
  printf("Du lieu doc lai tu hai phia: %c | %c\n", p[PAGE], p[3 * PAGE]);
  require(p[PAGE] == 'B' && p[3 * PAGE] == 'D', "du lieu con lai");
  drop(p + PAGE, 1);
  drop(p + 3 * PAGE, 1);
  show("Da go hai phan con lai", 0);
  exit(0);
}
