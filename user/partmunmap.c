#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG 4096
#define N  5

static void
require(int ok, const char *msg)
{
  if (!ok) {
    printf("FAIL: %s\n", msg);
    exit(1);
  }
}

//không chỉ kiểm tra việc thay đổi cấu trúc VMA mà còn kiểm tra dữ liệu còn lại, quyền đọc/ghi và khả năng ngăn chặn truy cập vào vùng nhớ đã bị hủy ánh xạ.

// Test one forbidden access in a child so the parent survives.
static void
check_unmapped(volatile char *addr, int do_write)   //addr: địa chỉ ảo cần thử truy cập;   do_write=0/1 ứng với thử đọc/ghi dữ liệu
{
  int pid = fork();
  require(pid >= 0, "fork failed");
  if (pid == 0) {
    if (do_write)
      *addr = 'X';            //ghi thử ký tự 'X' vào địa chỉ cần kiểm tra nếu do_write==1
    else
      (void)*addr;            //thử đọc 
    exit(0);                  //nếu chạy được đến đây có nghĩa munmap không thành công
  }
  int status = 0;
  require(wait(&status) == pid, "wait failed");
  require(status == -1, "unmapped access was not killed");   //tiến trình con bị kill chứng tỏ ngăn chặn truy cập vào cùng nhớ đã unmap thành công
}

static void
show(int expected)    //kiểm tra số lượng vma xem có đúng như lý thuyết không
{
  require(vmashow() == expected, "wrong VMA count");
}

// Each case starts with a fresh mapping A B C D E.
static void
run_case(const char *name, int first, int count)        //thử nghiệm partial_munmap với first là chí số trang đầu tiền cần cắt và count là số lượng trang cần cắt (unmmap)
{
  printf("\n=== %s ===\n", name);
  volatile char *p = mmap(0, N * PG, PROT_READ | PROT_WRITE,            //mỗi bài kiểm thử sẽ tạo một vùng nhớ gồm 5 trang liên tiếp trong vma
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  require(p != MAP_FAILED, "mmap failed");
  for (int i = 0; i < N; i++) {
    p[i * PG] = 'A' + i;                                //ghi dữ liệu vào trang đầu tiên và cuối cùng ở mỗi trang
    p[(i + 1) * PG - 1] = 'a' + i;
  }

  printf("Before: A B C D E | base=%p\n", (void *)p);     //hiển thị vma trước khí partial munmap
  show(1);
  printf("munmap pages range: %d..%d\n", first, first + count - 1);
  require(munmap((void *)(p + first * PG), count * PG) == 0,    //thực hiện partial munmap
          "partial munmap failed");

  int expected = (first > 0) + (first + count < N);               //kiểm tra xem còn lại bao nhiêu vùng vma bằng cách cộng bên trái với bên phải expected ={0,1,2}
  printf("After munmap: expected %d VMA(s), %d mapped pages\n",
         expected, N - count);
  show(expected);                                            //so sánh số trang còn lại thử với lý thuyết

  printf("Surviving data: ");
  for (int i = 0; i < N; i++) {
    if (i >= first && i < first + count) {
      printf("- ");
      continue;
    }
    require(p[i * PG] == 'A' + i, "first byte corrupted");                  //kiểm tra dữ liệu ở các trang chưa bị mmap bằng cách đọc thông qua con trỏ mmap 
    require(p[(i + 1) * PG - 1] == 'a' + i, "last byte corrupted");         //nếu không được thì print ra các dòng chữ thông báo
    printf("%c ", p[i * PG]);
    p[i * PG] = 'K' + i;
    require(p[i * PG] == 'K' + i, "surviving page not writable");
  }
  printf("\n");

  for (int i = first; i < first + count; i++) {
    check_unmapped(p + i * PG, 0);                      //thử truy cập lại các trang munmap bằng child proc
    check_unmapped(p + (i + 1) * PG - 1, 1);
    printf("Page %d: read and write blocked [PASS]\n", i);
  }

  // Giải phóng các vùng nhớ còn lại để phục vụ các bài kiểm thử tiếp theo
  if (first > 0)  //nếu first>0 nghĩa là vẫn còn trang bên trái của first
    require(munmap((void *)p, first * PG) == 0, "left cleanup failed");
  if (first + count < N)  //nếu vẫn còn các trang bên phải
    require(munmap((void *)(p + (first + count) * PG),
                   (N - first - count) * PG) == 0, "right cleanup failed");
  show(0);
  printf("%s: PASS\n", name);
}

int
main(void)
{
  printf("=== PARTIAL MUNMAP TEST ===\n");
  run_case("1. CUT MIDDLE", 2, 1);
  run_case("2. CUT HEAD", 0, 2);
  run_case("3. CUT TAIL", 3, 2);
  printf("\npartial munmap: ALL TESTS PASSED\n");
  exit(0);
}
