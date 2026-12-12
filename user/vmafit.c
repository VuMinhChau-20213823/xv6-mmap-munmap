#include "vmademo.h"

int
main(void)
{
  // Use the same two holes for both requests. Pages 0, 4, 6 stay mapped.
  char *base = anonymous_pages(7);
  char *large = base + PAGE;
  char *small = base + 5 * PAGE;
  drop(large, 3);
  drop(small, 1);
  show("Hai lo trong: trang 1..3 va trang 5 (dem tu 0)", 3);
  printf("Lo 3 trang: %p | lo 1 trang: %p\n", (void *)large, (void *)small);

  int original = vmapolicy(0);
  require(original >= 0, "chon First-Fit");
  int ok = 1;
  for(int policy = 0; policy <= 1; policy++){
    if(vmapolicy(policy) < 0){
      ok = 0;
      break;
    }
    char *chosen = mmap(0, PAGE, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    char *expected = policy == 0 ? large : small;
    printf("%s xin 1 trang: du kien %p | thuc te %p\n",
           policy == 0 ? "First-Fit" : "Best-Fit", (void *)expected, (void *)chosen);
    if(chosen == MAP_FAILED || chosen != expected || munmap(chosen, PAGE) < 0){
      ok = 0;
      break;
    }
  }
  require(vmapolicy(original) >= 0, "khoi phuc chinh sach");
  require(ok, "vi tri cap phat");
  drop(base, 7);
  exit(0);
}
