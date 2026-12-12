#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG 4096
#define RW (PROT_READ | PROT_WRITE)

static int
failed(void *p)
{
  return p == MAP_FAILED;
}

static void
check(int cond, char *msg)
{
  if(cond)
    printf("  ok:   %s\n", msg);
  else 
    printf("  FAIL: %s\n", msg);
}

static void
test_leak(void)
{
  printf("Test 500 chu ky mmap/touch/munmap\n");

  int ok = 1;

  // Warm up: tao cac page table can thiet truoc khi do.
  //lần truy cập đầu, hệ thống cần cấp phát page table để dùng đến khi kết thúc proces và không tính vào data leak
  volatile char *p = mmap(0, 100 * PG, RW,
                             MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  if(failed((void *)p)){
    check(0, "mmap failed");
    return;
  }

  for(int j = 0; j < 100; j++)   //phải ghi vào từng trang để kích hoạch page fault giúp cấp ram vật lý thực
    p[j * PG] = 1;

  if(munmap((void *)p, 100 * PG) != 0){
    check(0, "munmap failed");
    return;
  }

  // Duyệt danh sách liên kết, đếm số trang RAM trống trước khi test
  int before = freepages();
  //vmashow() chỉ hiển thị không còn vma nào được ánh xạ tới ram chưa chứng minh được ram đã được trả free() chưa nên phải dùng freepages()

  printf("Free pages before: %d\n", before);

  for(int i = 0; i < 500; i++){

    volatile char *p = mmap(0, 100 * PG, RW,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if(failed((void *)p)){
      ok = 0;
      break;
    }

    for(int j = 0; j < 100; j++)
      p[j * PG] = 1;

    if(munmap((void *)p, 100 * PG) != 0){
      ok = 0;
      break;
    }

    if((i + 1) % 100 == 0)
      printf("Cycle %d: free pages = %d\n",
             i + 1, freepages());
  }

  int after = freepages();

  printf("Free pages before: %d\n", before);
  printf("Free pages after : %d\n", after);
  printf("Net page loss    : %d\n", before - after);

  check(ok && before == after,
        "500 chu ky hoan tat, khong phat hien ro ri");
}

int
main(void)
{
  test_leak();
}
