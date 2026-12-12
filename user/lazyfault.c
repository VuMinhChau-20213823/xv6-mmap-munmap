#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG       4096
#define NPAGES   262144                 // 262144 trang
#define BIG      ((uint)NPAGES * PG)    // 1 GB, gap 8 lan RAM cua xv6 (128 MB)

static void
fail(char *msg)
{
  printf("LOI: %s\n", msg);
  exit(1);
}

// Truy cap addr trong mot tien trinh con. Tra ve 1 neu con bi kernel kill.
static int
access_is_killed(volatile char *addr, int write)  //kiểm tra xem khi truy cập một địa chỉ bộ nhớ thì tiến trình có bị kernel kill hay không
{                                                 //write=0 là đọc; write=1 là ghi
  int pid = fork();
  if (pid < 0)
    fail("fork failed");
  if (pid == 0) {
    if (write)
      *addr = 'X';
    else
      (void)*addr;
    exit(0);                            // toi duoc day nghia la KHONG bi chan
  }
  int status;
  wait(&status);
  return status != 0;
}

int
main(void)
{
  printf("=== Lazy faulting ===\n");
  printf("RAM cua xv6 = 128 MB. Se mmap %d trang = %d MB.\n",
         NPAGES, (int)(BIG / (1024 * 1024)));

  // [1] mmap vung lon hon ca RAM: chi tao VMA, chua cap trang nao.
  volatile char *p = mmap(0, BIG, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED)  //p là địa chỉ bắt đầu vùng nhớ ảo mà Kernel cấp cho tiến trình không phải địa chỉ vật lý
    fail("mmap 1 GB that bai");
  printf("\n[1] mmap 1 GB thanh cong tai %p\n", p);
  vmashow();    //VMA giống như một giấy đăng ký sử dụng vùng nhớ. Nó ghi nhận tiến trình được phép sử dụng vùng địa chỉ nào, với kích thước và quyền truy cập ra sao
                //lệnh này show ra thông tin VMA (tờ giấy đó)
  printf("    Neu kernel cap RAM ngay (eager) thi 1 GB > 128 MB se that bai.\n");

  // [2] Doc lan dau -> Load page fault -> cap 1 trang zero.
  printf("\n[2] Doc lan dau trang 0 va trang giua (load page fault)\n");
  char a = p[0];
  char b = p[(NPAGES / 2) * (uint64)PG];
  //xảy ra page fault, thông tin [PAGE FAULT] sẽ được in từ hàm usertrap() trong Kernel/trap.c
  //sau page fault, Kernel cấp phát ánh xạ đến RAM thật cho virtual page, thông tin [PAGE MAP] sẽ được in từ hàm vma_fault() trong Kernel/vma.c
  
  
  printf("    p[trang 0] = %d, p[trang %d] = %d (can = 0, 0)\n",
         a, NPAGES / 2, b);
  if (a != 0 || b != 0)
    fail("trang moi cap khong duoc zero-fill");
  vmashow();
  //bảng thông tin vma được in ra khi vmashow() systemcall tới hàm sys_vmashow() trong Kernel/sysmmap.c

  // [3] Ghi lan dau vao vai trang rai rac -> Store page fault.
  printf("\n[3] Ghi vao 4 trang rai rac (store page fault)\n");
  uint64 idx[4] = { 1, 1000, 100000, NPAGES - 1 };
  for (int i = 0; i < 4; i++)
    p[idx[i] * PG] = 'A' + i;
  for (int i = 0; i < 4; i++) {
    printf("    trang %d = %c\n", (int)idx[i], p[idx[i] * PG]);
    if (p[idx[i] * PG] != 'A' + i)
      fail("doc lai khong khop");
  }
  vmashow();

  // [4] munmap ca vung, gom ca trang da cap va chua cap.
  printf("\n[4] munmap ca 1 GB (trang da cap va chua cap)\n");
  if (munmap((void *)p, BIG) < 0)
    fail("munmap that bai");
  vmashow();
  if (!access_is_killed(p, 0))
    fail("truy cap vung da munmap khong bi chan");
  printf("    Truy cap vung da munmap -> con bi kill (dung)\n");
}
