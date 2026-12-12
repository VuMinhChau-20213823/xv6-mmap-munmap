#include "vmademo.h"

int
main(void)
{
  char *p = anonymous_pages(2);
  p[PAGE] = 'B';
  show("Cha truoc fork", 1);
  int pid = fork();
  require(pid >= 0, "fork");
  if(pid == 0){
    show("Con ke thua vung 2 trang", 1);
    drop(p + PAGE, 1);
    show("Con go trang thu hai; xem dia chi end moi", 1);
    exit(0);
  }
  int status;
  require(wait(&status) == pid && status == 0, "tien trinh con");
  show("Cha sau khi con thoat; so sanh end voi ban dau", 1);
  printf("Cha doc trang thu hai: %c\n", p[PAGE]);
  require(p[PAGE] == 'B', "du lieu cua cha");
  drop(p, 2);
  exit(0);
}
