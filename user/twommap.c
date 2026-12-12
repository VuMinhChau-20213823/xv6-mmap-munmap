#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define DEMO_FILE "twoproc.txt"
#define DEMO_LEN 100   // Kích thước dữ liệu muốn xét đến của file (và của vùng mmap)
#define WRITE_POS 4    // Vị trí child ghi chữ 'O'

static void
fail(const char *message)
{
  fprintf(2, "twommap: %s\n", message);
  exit(1);
}

static void
send_step(int fd)  //tín hiệu gửi đến tiến trình bên kia thông qua pipe
{
  if (write(fd, "x", 1) != 1)
    fail("pipe write failed");
}

static void
wait_step(int fd)  //chờ tín hiệu từ tiến trình bên kia gửi đến thông qua pipe
{
  char token;
  if (read(fd, &token, 1) != 1)
    fail("other process stopped");
}

static volatile char *
map_file(void)   //thực hiện ánh xạ bộ nhớ (mmap) cho file
{
  int fd = open(DEMO_FILE, O_RDWR);
  if (fd < 0)
    fail("cannot open twoproc.txt");
  char *p = mmap(0, DEMO_LEN, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  close(fd); // The mapping keeps its own reference to the file.
  if (p == MAP_FAILED)
    fail("mmap failed");
  return p;
}

// Đọc file vào buf (buf phải có DEMO_LEN + 1 byte).
// Bỏ các '\n' ở cuối, kết thúc bằng NUL, trả về độ dài chuỗi.
static int
read_file(char *data)   //đọc dữ liệu từ file trên ổ cứng bằng phương pháp read() truyền thống
{
  int fd = open(DEMO_FILE, O_RDONLY);
  if (fd < 0)
    fail("cannot reopen twoproc.txt");
  int n = read(fd, data, DEMO_LEN);
  close(fd);
  if (n < 0)
    fail("read failed");
  if (n >= DEMO_LEN)
    fail("DEMO_LEN is small, need expanding");
  while (n > 0 && data[n - 1] == '\n')
    n--;
  data[n] = 0;
  return n;
}

static void
check_file(const char *stage, const char *expected)
{
  char data[DEMO_LEN + 1];
  read_file(data);
  printf("File %s: %s\n", stage, data);
  if (strcmp(data, expected) != 0)
    fail("unexpected file contents");
}

int
main(void)
{
  int to_child[2], to_parent[2];  //Mỗi pipe có hai đầu: fd[0] để đọc và fd[1] để ghi.
  char original[DEMO_LEN + 1];
  char modified[DEMO_LEN + 1];

  // Lấy nội dung ban đầu của file trong disk bằng lệnh read() truyền thống
  int len = read_file(original);
  if (len <= WRITE_POS)
    fail("WRITE_POS is larger than file len");
  printf("File at start: %s\n", original);

  // Chuỗi mong đợi sau khi parent ghi p[0] = 'H' và child ghi p[4] = 'O'.
  memmove(modified, original, len + 1);
  modified[0] = 'H';
  modified[WRITE_POS] = 'O';

  if (pipe(to_child) < 0 || pipe(to_parent) < 0)
    fail("pipe failed");

  int child = fork();
  if (child < 0)
    fail("fork failed");

  if (child == 0) {
    close(to_child[1]);             //child không sử dụng đến hai đầu này của pipe
    close(to_parent[0]);
    volatile char *p = map_file();  //thực hiện memory map (mmap)
    wait_step(to_child[0]);         //đợi tín hiệu thông báo từ parent

    char first = p[0];
    printf("Child  PID %d reads p[0] = %c\n", getpid(), first); //thử nghiệm child đọc ký tự đầu tiên trong file thông qua con trỏ p đã được mmap
    if (first != 'H')
      fail("child did not see parent's write");
    p[WRITE_POS] = 'O';
    printf("Child  PID %d writes p[%d] = O\n", getpid(), WRITE_POS);   //thử nghiệm child đọc ký tự WRITE_POS khác trong file
    send_step(to_parent[1]);   //thông báo tới parent là đã đọc xong

    wait_step(to_child[0]); // Keep the mapping until the parent checks the file.
    if (munmap((void *)p, DEMO_LEN) < 0)    //munmap cho tiến trình child
      fail("child munmap failed");
    printf("Child  PID %d munmap OK\n", getpid());
    exit(0);
  }

  close(to_child[0]);
  close(to_parent[1]);
  volatile char *p = map_file();
  p[0] = 'H';                                                   //thử nghiệm cha đổi ký tự đầu tiên của file thành 'H' thông qua con trỏ p đã được mmap
  printf("Parent PID %d writes p[0] = H\n", getpid());
  send_step(to_child[1]);                                       //thông báo với child là đã viết xong
  wait_step(to_parent[0]);                                      //đợi child phản hồi

  char ch = p[WRITE_POS];                                        //thử nghiệm đọc ký tự WRIVE_POS ở một vị trí khác do child sửa
  printf("Parent PID %d reads p[%d] = %c\n", getpid(), WRITE_POS, ch); 
  if (ch != 'O')
    fail("parent did not see child's write");

  // Chưa munmap: file trên đĩa vẫn phải giữ nguyên nội dung gốc.
  check_file("before either munmap", original);                 //đọc file trên disk bằng lệnh read()

  if (munmap((void *)p, DEMO_LEN) < 0)
    fail("parent munmap failed");
  printf("Parent PID %d munmap OK\n", getpid());

  // Sau munmap, thay đổi được ghi ngược vào file.
  check_file("after parent munmap", modified);                  //đọc lại file trên disk bằng lệnh read()

  send_step(to_child[1]);
  close(to_child[1]);
  close(to_parent[0]);
  int status;
  if (wait(&status) != child || status != 0)
    fail("child failed");
  exit(0);
}
