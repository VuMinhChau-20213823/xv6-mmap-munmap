#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG 4096
#define RW (PROT_READ | PROT_WRITE)

// Dung chung file voi mmap.c va twommap.c.
#define DEMO_FILE "twoproc.txt"
#define DEMO_LEN  100   // twoproc.txt goc phai nho hon gia tri nay (giong twommap.c)

static char buf[PG];
static char orig[DEMO_LEN + 1];   // noi dung goc cua twoproc.txt
static int orig_len;
static int prepared;              // 1 neu da mo rong file, can khoi phuc
static int fails;

// Khoi phuc twoproc.txt ve dung noi dung goc de mmap/twommap con chay duoc.
static void
restore_file(void)
{
  if(!prepared)
    return;

  int fd = open(DEMO_FILE, O_WRONLY | O_TRUNC);
  if(fd >= 0){
    write(fd, orig, orig_len);
    close(fd);
  }
  prepared = 0;
}

// In ket qua cua mot phep kiem tra.
static void
check(int ok, char *name)
{
  printf("%s: %s\n", ok ? "DAT" : "KHONG DAT", name);

  if(!ok)
    fails++;
}

// Dung chuong trinh khi khong the tiep tuc kiem thu.
static void
fatal(char *msg)
{
  printf("LOI: %s\n", msg);
  restore_file();
  exit(1);
}

// Doc mot byte tu file bang read(), doc lap voi mapping.
static int
file_byte(int offset)
{
  int fd = open(DEMO_FILE, O_RDONLY);
  if(fd < 0)
    return -1;

  // Bo qua cac trang nam truoc byte can doc.
  while(offset >= PG){
    if(read(fd, buf, PG) != PG){
      close(fd);
      return -1;
    }

    offset -= PG;
  }

  // Doc den byte can lay trong trang hien tai.
  int n = read(fd, buf, offset + 1);
  close(fd);

  if(n != offset + 1)
    return -1;

  return (unsigned char)buf[offset];
}

// In hai byte dau cua hai trang trong file.
static void
print_file(void)
{
  int first = file_byte(0);
  int second = file_byte(PG);

  if(first < 0 || second < 0)
    printf("file_bytes = LOI DOC FILE");
  else
    printf("file_bytes = %c,%c", first, second);
}

static void
print_step(int number, char *name)
{
  printf("\n[%d] %s\n", number, name);
}

int
main(void)
{
  int ret;

  // Doc noi dung goc cua twoproc.txt.
  int fd = open(DEMO_FILE, O_RDONLY);
  if(fd < 0)
    fatal("Chua co twoproc.txt. Tao truoc: echo hello > twoproc.txt");
  orig_len = read(fd, orig, DEMO_LEN);
  close(fd);
  if(orig_len <= 0)
    fatal("Khong doc duoc twoproc.txt");
  if(orig_len >= DEMO_LEN)
    fatal("twoproc.txt qua lon (co the do lan chay truoc loi). "
          "Tao lai: echo ... > twoproc.txt");
  orig[orig_len] = 0;
  printf("Noi dung goc cua %s: %s", DEMO_FILE, orig);
  if(orig[orig_len - 1] != '\n')
    printf("\n");

  // Mo rong tam thoi thanh 2 trang de test msync tung trang:
  //   trang 0 = noi dung goc + khoang trang cho du 4096 byte
  //   trang 1 = noi dung goc
  // Cuoi chuong trinh se khoi phuc lai file goc.
  fd = open(DEMO_FILE, O_RDWR | O_TRUNC);
  if(fd < 0)
    fatal("Khong mo duoc twoproc.txt de ghi");
  prepared = 1;

  memset(buf, ' ', PG);
  memmove(buf, orig, orig_len);
  if(write(fd, buf, PG) != PG)
    fatal("Khong ghi duoc trang 0");

  if(write(fd, orig, orig_len) != orig_len)
    fatal("Khong ghi duoc trang 1");

  char *p = mmap(0, 2 * PG, RW, MAP_SHARED, fd, 0);
  if(p == MAP_FAILED)
    fatal("Khong tao duoc mapping");

  printf("file_bytes: byte tai offset 0 va 4096 cua file.\n");

  print_step(1, "Sua mapping, chua dong bo");

  printf("Truoc: ");
  print_file();
  printf("; mapping = %c,%c\n", p[0], p[PG]);

  printf("Chay: p[0] = 'X'; p[PG] = 'Y';\n");
  int old0 = file_byte(0);
  int old1 = file_byte(PG);
  p[0] = 'X';
  p[PG] = 'Y';

  printf("Sau:   ");
  print_file();
  printf("; mapping = %c,%c\n", p[0], p[PG]);

  check(file_byte(0) == old0 && file_byte(PG) == old1,
        "File chua thay doi");

  print_step(2, "Dong bo trang dau");

  printf("Truoc: ");
  print_file();
  printf("; mapping = %c,%c\n", p[0], p[PG]);

  printf("Chay: msync(p, PG, MS_SYNC);\n");
  ret = msync(p, PG, MS_SYNC);

  printf("Sau:   return = %d; ", ret);
  print_file();
  printf("; mapping = %c,%c\n", p[0], p[PG]);

  check(ret == 0 && file_byte(0) == 'X'
        && file_byte(PG) == old1
        && p[0] == 'X' && p[PG] == 'Y',
        "Chi trang dau duoc dong bo; mapping van dung duoc");

  print_step(3, "Ghi lai va dong bo lan nua");

  printf("Truoc: ");
  print_file();
  printf("; p[0] = %c\n", p[0]);

  printf("Chay: p[0] = 'Z'; msync(p, PG, MS_SYNC);\n");
  p[0] = 'Z';
  ret = msync(p, PG, MS_SYNC);

  printf("Sau:   return = %d; ", ret);
  print_file();
  printf("; p[0] = %c\n", p[0]);

  check(ret == 0 && file_byte(0) == 'Z',
        "Lan ghi tiep theo van duoc dong bo");

  print_step(4, "Dong bo trang thu hai");

  printf("Truoc: ");
  print_file();
  printf("; p[PG] = %c\n", p[PG]);

  printf("Chay: msync(p + PG, PG, MS_SYNC);\n");
  ret = msync(p + PG, PG, MS_SYNC);

  printf("Sau:   return = %d; ", ret);
  print_file();
  printf("\n");

  check(ret == 0 && file_byte(0) == 'Z'
        && file_byte(PG) == 'Y',
        "File da nhan du ca hai thay doi");

  print_step(5, "Dong bo lai khi khong co thay doi moi");

  printf("Truoc: ");
  print_file();
  printf("\n");

  printf("Chay: msync(p, 2 * PG, MS_SYNC);\n");
  ret = msync(p, 2 * PG, MS_SYNC);

  printf("Sau:   return = %d; ", ret);
  print_file();
  printf("\n");

  check(ret == 0 && file_byte(0) == 'Z'
        && file_byte(PG) == 'Y',
        "Dong bo trang sach thanh cong");

  print_step(6, "Kiem tra tham so sai");

  printf("Truoc: mapping con ton tai; ");
  print_file();
  printf("\n");

  ret = msync(p + 1, PG, MS_SYNC);
  printf("msync(p + 1, PG, MS_SYNC) -> return = %d\n", ret);
  check(ret == -1, "Tu choi dia chi lech trang");

  ret = msync(p, 0, MS_SYNC);
  printf("msync(p, 0, MS_SYNC)      -> return = %d\n", ret);
  check(ret == -1, "Tu choi do dai 0");

  ret = msync(p, PG, 0);
  printf("msync(p, PG, 0)          -> return = %d\n", ret);
  check(ret == -1, "Tu choi co khong ho tro");

  printf("Sau:   ");
  print_file();
  printf("\n");

  print_step(7, "Dong bo sau khi go mapping");

  printf("Truoc: mapping con ton tai.\n");
  printf("Chay: munmap(p, 2 * PG);\n");

  ret = munmap(p, 2 * PG);
  printf("Ket qua munmap: return = %d\n", ret);
  check(ret == 0, "Go mapping thanh cong");

  printf("Chay: msync(p, PG, MS_SYNC);\n");
  ret = msync(p, PG, MS_SYNC);

  printf("Sau:   return = %d; ", ret);
  print_file();
  printf("\n");

  check(ret == -1, "Tu choi vung da go mapping");

  print_step(8, "Mapping rieng khong ghi ve file");

  char *q = mmap(0, PG, RW, MAP_PRIVATE, fd, 0);
  if(q == MAP_FAILED)
    fatal("Khong tao duoc mapping rieng");

  printf("Truoc: q[0] = %c; ", q[0]);
  print_file();
  printf("\n");

  printf("Chay: q[0] = 'P'; msync(q, PG, MS_SYNC);\n");
  q[0] = 'P';
  ret = msync(q, PG, MS_SYNC);

  printf("Sau:   return = %d; q[0] = %c; ", ret, q[0]);
  print_file();
  printf("\n");

  check(ret == 0 && q[0] == 'P' && file_byte(0) == 'Z',
        "Thay doi rieng khong ghi ve file");

  munmap(q, PG);
  close(fd);

  print_step(9, "Mapping an danh");

  char *a = mmap(0, PG, RW,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if(a == MAP_FAILED)
    fatal("Khong tao duoc mapping an danh");

  printf("Truoc: vung an danh chua truy cap, khong co file.\n");
  printf("Chay: msync(a, PG, MS_SYNC);\n");

  ret = msync(a, PG, MS_SYNC);
  printf("Sau:   return = %d\n", ret);
  check(ret == 0, "Chap nhan vung an danh chua truy cap");

  printf("Chay: a[0] = 'N'; msync(a, PG, MS_SYNC);\n");
  a[0] = 'N';
  ret = msync(a, PG, MS_SYNC);

  printf("Sau:   return = %d; a[0] = %c\n", ret, a[0]);
  check(ret == 0 && a[0] == 'N',
        "Du lieu an danh van nguyen ven");

  munmap(a, PG);

  printf("\nKET THUC: ");
  print_file();
  printf("\n");

  // Tra twoproc.txt ve noi dung goc cho mmap va twommap.
  restore_file();
  printf("Da khoi phuc %s ve noi dung goc.\n", DEMO_FILE);

  if(fails == 0)
    printf("TAT CA KIEM TRA DEU DAT\n");
  else
    printf("CO %d KIEM TRA KHONG DAT\n", fails);

  exit(fails != 0);
}
