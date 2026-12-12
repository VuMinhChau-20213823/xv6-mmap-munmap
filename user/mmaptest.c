// user/mmaptest.c
// Chuong trinh kiem thu mmap / munmap / VMA / First-Fit / Best-Fit tren xv6.
// Chay: $ mmaptest

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PG 4096
#define RW (PROT_READ | PROT_WRITE)
#define VMA_FIRST_FIT_ARG 0
#define VMA_BEST_FIT_ARG  1

static int fails = 0;

static void
check(int cond, char *msg)
{
  if(cond){
    printf("  ok:   %s\n", msg);
  } else {
    printf("  FAIL: %s\n", msg);
    fails++;
  }
}

static int
failed(void *p)
{
  return p == MAP_FAILED;
}

// --------------------------------------------------
// Ham ho tro: kiem tra truy cap sai co bi kernel kill
// mode = 0: doc
// mode = 1: ghi
// --------------------------------------------------
static void
expect_fault_killed(char *addr, int mode, char *msg)
{
  int pid = fork();

  if(pid < 0){
    check(0, msg);
    return;
  }

  if(pid == 0){
    if(mode == 0){
      volatile char value = *(volatile char *)addr;
      (void)value;
    } else {
      *(volatile char *)addr = 'X';
    }

    // Neu truy cap khong bi chan thi test that bai
    exit(0);
  }

  int st = 0;
  int w = wait(&st);

  check(w == pid && st != 0, msg);
}

// Tao file test 2 trang: trang 0 toan 'A', trang 1 toan 'B'.
static void
make_file(char *name)
{
  static char buf[PG];
  int fd = open(name, O_CREATE | O_RDWR | O_TRUNC);
  if(fd < 0){ printf("cannot create %s\n", name); exit(1); }
  memset(buf, 'A', PG);
  write(fd, buf, PG);
  memset(buf, 'B', PG);
  write(fd, buf, PG);
  close(fd);
}

static void
test_anonymous(void)
{
  printf("[1] anonymous mapping (lazy, zero-filled)\n");
  char *p = mmap(0, 3 * PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(!failed(p), "mmap anonymous thanh cong");
  if(failed(p)) return;
  check(p[0] == 0 && p[PG + 5] == 0 && p[3 * PG - 1] == 0, "noi dung ban dau = 0");
  p[0] = 'x'; p[2 * PG] = 'y';
  check(p[0] == 'x' && p[2 * PG] == 'y', "ghi roi doc lai dung");
  check(munmap(p, 3 * PG) == 0, "munmap thanh cong");
}

static void
test_shared_file(void)
{
  printf("[2] MAP_SHARED: ghi qua mapping, du lieu xuong dia sau munmap\n");
  //char buf[8];
  make_file("mm.txt");
  int fd = open("mm.txt", O_RDWR);
  char *p = mmap(0, 2 * PG, RW, MAP_SHARED, fd, 0);
  check(!failed(p), "mmap file shared");
  if(failed(p)) return;
  check(p[0] == 'A' && p[PG] == 'B', "doc dung noi dung file");
  p[10] = 'Z';
  p[PG + 20] = 'Q';
  munmap(p, 2 * PG);
  close(fd);

  static char data[2 * PG];

  fd = open("mm.txt", O_RDONLY);
  if(fd < 0){
    check(0, "mo lai file");
    return;
  }

  int n = read(fd, data, sizeof(data));
  check(n == sizeof(data), "doc du 2 trang");

  if(n == sizeof(data)){
    check(data[0] == 'A', "byte 0 van la A");
    check(data[10] == 'Z', "byte 10 da luu Z");
    check(data[PG + 20] == 'Q', "byte PG+20 da luu Q");

    printf("byte 10 = %c, byte %d = %c\n",
           data[10], PG + 20, data[PG + 20]);
  }

  close(fd);
}

static void
test_private_file(void)
{
  printf("[3] MAP_PRIVATE: ghi KHONG xuong file\n");
  make_file("mm.tmp");
  int fd = open("mm.tmp", O_RDWR);
  char *p = mmap(0, PG, RW, MAP_PRIVATE, fd, 0);
  check(!failed(p), "mmap file private");
  if(failed(p)) return;
  p[0] = 'X';
  check(p[0] == 'X', "thay doi nhin thay trong tien trinh");
  munmap(p, PG);
  close(fd);

  fd = open("mm.tmp", O_RDONLY);
  p = mmap(0, PG, PROT_READ, MAP_PRIVATE, fd, 0);
  check(!failed(p) && p[0] == 'A', "file tren dia van la 'A'");
  if(!failed(p)) munmap(p, PG);
  close(fd);
}

static void
test_partial_unmap(void)
{
  printf("[4] munmap tung phan: tach doi / cat dau / cat duoi\n");
  char *p = mmap(0, 4 * PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(!failed(p), "mmap 4 trang");
  if(failed(p)) return;
  for(int i = 0; i < 4; i++) p[i * PG] = '0' + i;

  check(munmap(p + PG, PG) == 0, "munmap trang giua (tach doi VMA)");
  check(p[0] == '0' && p[2 * PG] == '2' && p[3 * PG] == '3', "3 trang con lai nguyen ven");

  int pid = fork();
  if(pid == 0){
    p[PG] = 1;                      // vung vua go -> phai bi kill
    printf("  FAIL: truy cap vung da munmap khong bi chan\n");
    exit(0);
  }
  int st = 0;
  wait(&st);
  check(st != 0, "truy cap vao lo trong bi kernel kill");

  check(munmap(p, PG) == 0, "munmap trang dau (cat dau)");
  check(munmap(p + 3 * PG, PG) == 0, "munmap trang cuoi (cat duoi)");
  check(p[2 * PG] == '2', "trang 2 con nguyen");
  check(munmap(p + 2 * PG, PG) == 0, "munmap not trang con lai (xoa VMA)");
  check(munmap(p + 2 * PG, PG) == 0, "munmap vung da trong khong loi");
}

static void
test_protection(void)
{
  printf("[5] bao ve: ghi vao vung PROT_READ bi kill\n");
  char *p = mmap(0, PG, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(!failed(p), "mmap read-only");
  if(failed(p)) return;
  check(p[0] == 0, "doc duoc");
  int pid = fork();
  if(pid == 0){
    p[0] = 1;
    printf("  FAIL: ghi vao vung read-only khong bi chan\n");
    exit(0);
  }
  int st = 0;
  wait(&st);
  check(st != 0, "ghi vao vung read-only bi kill");
  munmap(p, PG);
}

static void
test_fork(void)
{
  printf("[6] fork: VMA duoc sao chep (private -> doc lap)\n");
  char *p = mmap(0, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if(failed(p)){ check(0, "mmap"); return; }
  p[0] = 7;
  int pid = fork();
  if(pid == 0){
    if(p[0] != 7) exit(1);
    p[0] = 9;
    if(p[0] != 9) exit(2);
    exit(0);
  }
  int st = -1;
  wait(&st);
  check(st == 0, "con thay du lieu cua cha va tu ghi duoc");
  check(p[0] == 7, "cha khong bi anh huong boi con");
  munmap(p, PG);
}

static void
test_two_processes_share_file(void)
{
  printf("[7] hai tien trinh cung sua mot file qua mmap\n");
  make_file("mm.tmp");
  int pid = fork();
  if(pid == 0){
    int fd = open("mm.tmp", O_RDWR);
    char *p = mmap(0, PG, RW, MAP_SHARED, fd, 0);
    if(failed(p)) exit(1);
    p[100] = 'C';
    munmap(p, PG);
    close(fd);
    exit(0);
  }
  int st = -1;
  wait(&st);
  int fd = open("mm.tmp", O_RDWR);
  char *p = mmap(0, PG, RW, MAP_SHARED, fd, 0);
  check(!failed(p) && p[100] == 'C', "tien trinh cha thay thay doi cua con");
  if(!failed(p)){
    p[200] = 'P';
    munmap(p, PG);
  }
  close(fd);
  fd = open("mm.tmp", O_RDONLY);
  p = mmap(0, PG, PROT_READ, MAP_SHARED, fd, 0);
  check(!failed(p) && p[100] == 'C' && p[200] == 'P', "ca hai thay doi nam tren file");
  if(!failed(p)) munmap(p, PG);
  close(fd);
}

static void
test_fit_policy(void)
{
  printf("[8] First-Fit vs Best-Fit\n");
  char *r[5];
  for(int i = 0; i < 5; i++){
    int len = (i == 1) ? 3 * PG : PG;       // r1 dai 3 trang
    r[i] = mmap(0, len, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if(failed(r[i])){ check(0, "mmap r[i]"); return; }
  }
  munmap(r[1], 3 * PG);                     // lo trong 3 trang
  munmap(r[3], PG);                         // lo trong 1 trang

  vmapolicy(VMA_FIRST_FIT_ARG);
  char *x = mmap(0, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(x == r[1], "First-Fit chon lo trong DAU TIEN (3 trang)");
  munmap(x, PG);

  vmapolicy(VMA_BEST_FIT_ARG);
  char *y = mmap(0, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(y == r[3], "Best-Fit chon lo trong VUA KHIT NHAT (1 trang)");
  munmap(y, PG);

  munmap(r[0], PG);
  munmap(r[2], PG);
  munmap(r[4], PG);
}


static void
test_merge(void)
{
  printf("[10] gop VMA: 40 mapping 1 trang lien tiep (vuot NVMA=16)\n");
  char *r[40];
  int ok = 1, contiguous = 1;
  for(int i = 0; i < 40; i++){
    r[i] = mmap(0, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if(failed(r[i])){ ok = 0; break; }
    if(i > 0 && r[i] != r[0] + i * PG) contiguous = 0;
  }
  check(ok, "40 lan mmap deu thanh cong (neu khong gop VMA se het 16 slot)");
  check(ok && contiguous, "cac vung nam lien tiep nhau");
  if(ok){
    for(int i = 0; i < 40; i++) r[i][0] = i + 1;
    int good = 1;
    for(int i = 0; i < 40; i++) if(r[i][0] != i + 1) good = 0;
    check(good, "ghi/doc dung tren ca 40 trang");
    check(munmap(r[0] + 10 * PG, 5 * PG) == 0, "munmap 5 trang giua vung da gop (tach doi)");
    check(r[0][0] == 1 && r[9][0] == 10 && r[15][0] == 16 && r[39][0] == 40,
          "cac trang con lai nguyen ven");
    munmap(r[0], 10 * PG);
    munmap(r[0] + 15 * PG, 25 * PG);
  }
}

static void
test_hint(void)
{
  printf("[11] goi y dia chi addr\n");
  char *b = mmap(0, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if(failed(b)){ check(0, "mmap"); return; }
  char *want = b + 20 * PG;
  char *h = mmap(want, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(h == want, "vung trong -> kernel dung dung dia chi goi y");
  char *h2 = mmap(want, PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  check(!failed(h2) && h2 != want, "vung da bi chiem -> kernel chon cho khac (khong loi)");
  if(!failed(h)) munmap(h, PG);
  if(!failed(h2)) munmap(h2, PG);
  munmap(b, PG);
}

static void
test_leak(void)
{
  printf("[9] 500 chu ky mmap/touch/munmap (kiem tra ro ri bo nho)\n");
  int ok = 1;
  for(int i = 0; i < 500; i++){
    char *p = mmap(0, 100 * PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if(failed(p)){ ok = 0; break; }
    for(int j = 0; j < 100; j++) p[j * PG] = 1;
    if(munmap(p, 100 * PG) != 0){ ok = 0; break; }
  }
  check(ok, "500 chu ky hoan tat, khong het bo nho");
}


// --------------------------------------------------
// TEST 13: LAZY ALLOCATION
// Kiem tra zero-fill va truy cap tung trang
// --------------------------------------------------
static void
test_lazy_allocation(void)
{
  printf("[13] Lazy Allocation va Zero-fill\n");

  char *p = mmap(0, 4 * PG, RW,
                 MAP_PRIVATE | MAP_ANONYMOUS,
                 -1, 0);

  check(!failed(p), "mmap 4 trang thanh cong");

  if(failed(p))
    return;

  // Trang 0: Doc lan dau -> Load Page Fault
  volatile char a = p[0];

  check(a == 0, "trang 0 duoc khoi tao bang 0");

  // Trang 2: Doc lan dau -> Load Page Fault
  volatile char b = p[2 * PG];

  check(b == 0, "trang 2 duoc khoi tao bang 0");

  // Trang 1: Ghi lan dau -> Store Page Fault
  p[PG] = 'B';

  check(p[PG] == 'B',
        "trang 1 duoc cap phat khi ghi");

  // Trang 3: Ghi lan dau -> Store Page Fault
  p[3 * PG] = 'D';

  check(p[3 * PG] == 'D',
        "trang 3 duoc cap phat khi ghi");

  // Kiem tra lai cac trang da truy cap
  check(p[0] == 0 &&
        p[PG] == 'B' &&
        p[2 * PG] == 0 &&
        p[3 * PG] == 'D',
        "du lieu cac trang duoc bao toan");

  // Giai phong ca trang da map va chua map
  check(munmap(p, 4 * PG) == 0,
        "munmap ca VMA co trang da va chua cap phat");
}

// --------------------------------------------------
// TEST 12: PAGE FAULT
// Kiem tra Load va Store Page Fault
// --------------------------------------------------
static void
test_page_fault(void)
{
  printf("[12] Page Fault: Load va Store\n");

  char *p = mmap(0, 2 * PG, RW,
                 MAP_PRIVATE | MAP_ANONYMOUS,
                 -1, 0);

  check(!failed(p), "tao VMA thanh cong");

  if(failed(p))
    return;

  // 1. Load Page Fault (scause = 13)
  // Doc trang 0 khi chua co RAM vat ly
  volatile char a = p[0];

  check(a == 0, "Load Page Fault xu ly thanh cong");

  // 2. Store Page Fault (scause = 15)
  // Ghi vao trang 1 chua duoc cap phat
  p[PG] = 'B';

  check(p[PG] == 'B',
        "Store Page Fault xu ly thanh cong");

  // 3. Truy cap lai trang da duoc cap phat
  p[0] = 'A';

  check(p[0] == 'A' && p[PG] == 'B',
        "truy cap lai trang da map thanh cong");

  check(munmap(p, 2 * PG) == 0,
        "giai phong VMA sau kiem tra page fault");
}


// --------------------------------------------------
// TEST 14: BOUNDARY CHECKING
// Kiem tra dia chi dau, cuoi va ngoai VMA
// --------------------------------------------------
static void
test_boundary(void)
{
  printf("[14] Boundary Checking\n");

  char *p = mmap(0, 2 * PG, RW,
                 MAP_PRIVATE | MAP_ANONYMOUS,
                 -1, 0);

  check(!failed(p), "mmap 2 trang thanh cong");

  if(failed(p))
    return;

  // 1. Dia chi dau VMA
  p[0] = 'A';

  check(p[0] == 'A',
        "truy cap dia chi dau VMA thanh cong");

  // 2. Dia chi cuoi VMA
  p[2 * PG - 1] = 'Z';

  check(p[2 * PG - 1] == 'Z',
        "truy cap byte cuoi VMA thanh cong");

  // 3. Dia chi ngay truoc vm_start
  expect_fault_killed(
      p - 1,
      0,
      "truy cap truoc vm_start bi chan"
  );

  // 4. Dia chi dung tai vm_end
  expect_fault_killed(
      p + 2 * PG,
      0,
      "truy cap tai vm_end bi chan"
  );

  // 5. Munmap voi dia chi khong can trang
  check(munmap(p + 1, PG) == -1,
        "tu choi munmap dia chi khong aligned");

  // 6. Munmap voi length = 0
  check(munmap(p, 0) == -1,
        "tu choi munmap length bang 0");

  // 7. Munmap hop le
  check(munmap(p, 2 * PG) == 0,
        "munmap VMA thanh cong");

  // 8. Truy cap lai vung da munmap
  expect_fault_killed(
      p,
      0,
      "truy cap vung da munmap bi chan"
  );
}

static void
test_shared_same_page(void)
{
  char *name = "mmshare.tmp";
  int to_child[2], to_parent[2];
  int fd, pid, status = -1;
  int parent_unmapped = 0;
  char signal;
  char result[201];
  volatile char *p;

  printf("\n[MAP_SHARED] Hai tien trinh sua cung mot trang\n");
  make_file(name);  // Trang dau gom toan ky tu 'A'.

  if(pipe(to_child) < 0){
    check(0, "tao pipe cha -> con");
    unlink(name);
    return;
  }
  if(pipe(to_parent) < 0){
    check(0, "tao pipe con -> cha");
    close(to_child[0]);
    close(to_child[1]);
    unlink(name);
    return;
  }

  pid = fork();
  if(pid < 0){
    check(0, "fork");
    close(to_child[0]);
    close(to_child[1]);
    close(to_parent[0]);
    close(to_parent[1]);
    unlink(name);
    return;
  }

  if(pid == 0){
    close(to_child[1]);
    close(to_parent[0]);

    fd = open(name, O_RDWR);
    if(fd < 0)
      exit(1);
    p = mmap(0, PG, RW, MAP_SHARED, fd, 0);
    close(fd);
    if(failed((void *)p))
      exit(2);

    // Buoc 1: Doc that su de nap trang truoc khi cha ghi.
    char initial = p[100];
    printf("  Buoc 1 - Con nap trang: byte 100 = %c\n", initial);
    if(initial != 'A' || write(to_parent[1], "R", 1) != 1)
      exit(3);

    // Buoc 2: Cho cha ghi byte 100, sau do doc mapping cu.
    if(read(to_child[0], &signal, 1) != 1 || signal != 'W')
      exit(4);
    char seen = p[100];
    p[200] = 'C';
    if(write(to_parent[1], &seen, 1) != 1)
      exit(5);

    // Buoc 3: Chi unmap sau khi cha da unmap.
    if(read(to_child[0], &signal, 1) != 1 || signal != 'U')
      exit(6);
    if(munmap((void *)p, PG) != 0)
      exit(7);

    printf("  Buoc 3 - Con munmap xong\n");
    exit(0);
  }

  close(to_child[0]);
  close(to_parent[1]);

  fd = open(name, O_RDWR);
  if(fd < 0){
    check(0, "cha mo file");
    goto finish;
  }
  p = mmap(0, PG, RW, MAP_SHARED, fd, 0);
  close(fd);
  if(failed((void *)p)){
    check(0, "cha mmap file");
    goto finish;
  }

  char initial = p[100];
  printf("  Buoc 1 - Cha nap trang: byte 100 = %c\n", initial);
  if(initial != 'A' ||
     read(to_parent[0], &signal, 1) != 1 || signal != 'R'){
    check(0, "ca hai tien trinh da nap trang ban dau");
    goto unmap_parent;
  }

  p[100] = 'P';
  if(write(to_child[1], "W", 1) != 1 ||
     read(to_parent[0], &signal, 1) != 1){
    check(0, "dong bo buoc ghi");
    goto unmap_parent;
  }

  printf("  Buoc 2 - Con doc mapping cu: byte 100 = %c (can P)\n",
         signal);
  check(signal == 'P', "mapping cua con thay thay doi cua cha");

  int rc = munmap((void *)p, PG);
  printf("  Buoc 3 - Cha munmap: rc = %d\n", rc);
  check(rc == 0, "cha munmap truoc");
  if(rc == 0){
    parent_unmapped = write(to_child[1], "U", 1) == 1;
    check(parent_unmapped, "bao con munmap sau");
  }
  goto finish;

unmap_parent:
  munmap((void *)p, PG);

finish:
  close(to_child[1]);
  close(to_parent[0]);
  int waited = wait(&status);
  check(waited == pid && status == 0, "con hoan thanh test");

  if(parent_unmapped && waited == pid && status == 0){
    fd = open(name, O_RDONLY);
    int n = -1;
    if(fd >= 0){
      n = read(fd, result, sizeof(result));
      close(fd);
    }
    if(n == sizeof(result)){
      printf("  Buoc 4 - File: byte 100 = %c, byte 200 = %c\n",
             result[100], result[200]);
      check(result[100] == 'P' && result[200] == 'C',
            "file giu ca hai thay doi sau munmap");
    } else {
      check(0, "doc lai file sau munmap");
    }
  }

  unlink(name);
}
// Tao mapping den trang dau cua file, sau do dong fd.
// Mapping van giu tham chieu den file.
static volatile char *
map_shared_test_page(char *name)
{
  int fd = open(name, O_RDWR);
  if(fd < 0)
    return MAP_FAILED;

  char *p = mmap(0, PG, RW, MAP_SHARED, fd, 0);
  close(fd);
  return p;
}

// parent_first = 1: cha unmap truoc.
// parent_first = 0: con unmap truoc.
// inherited = 1: cha mmap va doc trang truoc fork.
static void
run_shared_unmap_case(int parent_first, int inherited)
{
  char *name = "sharetest.tmp";
  int to_child[2], to_parent[2];
  volatile char *p = MAP_FAILED;
  char msg;
  int status = -1;

  // make_file() tao trang dau toan ky tu 'A'.
  make_file(name);

  if(pipe(to_child) < 0){
    check(0, "tao pipe cha -> con");
    unlink(name);
    return;
  }
  if(pipe(to_parent) < 0){
    check(0, "tao pipe con -> cha");
    close(to_child[0]);
    close(to_child[1]);
    unlink(name);
    return;
  }

  if(inherited){
    p = map_shared_test_page(name);
    if(failed((void *)p) || p[100] != 'A'){
      check(0, "cha mmap va nap trang truoc fork");
      goto setup_failed;
    }
    printf("  Buoc 1 - Cha da nap trang truoc fork: byte 100 = A\n");
  }

  int pid = fork();
  if(pid < 0){
    check(0, "fork");
    goto setup_failed;
  }

  int child = (pid == 0);
  int first = child ? !parent_first : parent_first;
  int in, out;

  if(child){
    close(to_child[1]);
    close(to_parent[0]);
    in = to_child[0];
    out = to_parent[1];
  } else {
    close(to_child[0]);
    close(to_parent[1]);
    in = to_parent[0];
    out = to_child[1];
  }

  int ok = 0;
  char *who = child ? "Con" : "Cha";

  // O test ke thua, ca cha va con deu dung p da tao truoc fork.
  if(!inherited)
    p = map_shared_test_page(name);

  if(failed((void *)p) || p[100] != 'A')
    goto done;

  // Ben thu nhat luon ghi byte 100, ben con lai ghi byte 200.
  // Pipe bao dam ca hai da nap trang truoc lan ghi dau tien.
  if(first){
    if(read(in, &msg, 1) != 1 || msg != 'R')
      goto done;

    p[100] = 'P';
    if(write(out, "W", 1) != 1)
      goto done;

    // Ben kia da doc byte 100 va ghi byte 200.
    if(read(in, &msg, 1) != 1 || msg != 'D')
      goto done;

    char seen = p[200];
    printf("  Buoc 3 - %s doc byte 200 = %c (can C)\n", who, seen);
    if(seen != 'C')
      goto done;

    if(munmap((void *)p, PG) != 0)
      goto done;
    p = MAP_FAILED;
    printf("  Buoc 4 - %s da munmap truoc\n", who);

    // Chi sau khi munmap thanh cong moi cho ben kia ghi byte 300.
    if(write(out, "U", 1) != 1)
      goto done;
  } else {
    if(write(out, "R", 1) != 1)
      goto done;
    if(read(in, &msg, 1) != 1 || msg != 'W')
      goto done;

    char seen = p[100];
    printf("  Buoc 2 - %s doc byte 100 = %c (can P)\n", who, seen);
    if(seen != 'P')
      goto done;

    p[200] = 'C';
    if(write(out, "D", 1) != 1)
      goto done;
    if(read(in, &msg, 1) != 1 || msg != 'U')
      goto done;

    // Muc 2: truy cap mapping SAU KHI ben kia da unmap.
    char a = p[100];
    char b = p[200];
    p[300] = 'X';
    char x = p[300];
    printf("  Buoc 5 - %s con dung mapping: %c %c %c (can P C X)\n",
           who, a, b, x);
    if(a != 'P' || b != 'C' || x != 'X')
      goto done;

    if(munmap((void *)p, PG) != 0)
      goto done;
    p = MAP_FAILED;
  }

  ok = 1;

done:
  // Dong pipe truoc khi wait de ben kia thoat neu mot buoc bi loi.
  close(in);
  close(out);
  if(!failed((void *)p))
    munmap((void *)p, PG);

  if(child)
    exit(ok ? 0 : 1);

  int waited = wait(&status);
  check(ok && waited == pid && status == 0,
        "hai tien trinh hoan thanh dung thu tu");

  if(ok && waited == pid && status == 0){
    char buf[301];
    int fd = open(name, O_RDONLY);
    int n = -1;
    if(fd >= 0){
      n = read(fd, buf, sizeof(buf));
      close(fd);
    }

    if(n == (int)sizeof(buf)){
      printf("  Buoc 6 - File: [100]=%c [200]=%c [300]=%c\n",
             buf[100], buf[200], buf[300]);
      check(buf[100] == 'P' && buf[200] == 'C' && buf[300] == 'X',
            "file giu du P, C, X sau hai lan munmap");
    } else {
      check(0, "doc lai 301 byte tu file");
    }
  }

  unlink(name);
  return;

setup_failed:
  if(!failed((void *)p))
    munmap((void *)p, PG);
  close(to_child[0]);
  close(to_child[1]);
  close(to_parent[0]);
  close(to_parent[1]);
  unlink(name);
}

// Muc 2
static void
test_shared_unmap_lifetime(void)
{
  printf("\n[Muc 2a] Cha unmap truoc, con tiep tuc doc va ghi\n");
  run_shared_unmap_case(1, 0);

  printf("\n[Muc 2b] Con unmap truoc, cha tiep tuc doc va ghi\n");
  run_shared_unmap_case(0, 0);
}

// Muc 3
static void
test_shared_fork_inheritance(void)
{
  printf("\n[Muc 3] Cha mmap truoc fork, con dung mapping ke thua\n");
  run_shared_unmap_case(1, 1);
}
static void
test_shared_anon_fork(void)
{
  printf("\n[TEST] MAP_SHARED | MAP_ANONYMOUS sau fork\n");

  volatile char *p = mmap(0, PG, RW,
                          MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED) {
    check(0, "mmap shared anonymous");
    return;
  }

  // Ghi truoc fork de trang cua cha da duoc cap phat.
  p[0] = 7;
  printf("1. Cha (pid %d) ghi p[0] = %d truoc fork\n",
         getpid(), p[0]);

  int pid = fork();
  if (pid < 0) {
    check(0, "fork");
    munmap((void *)p, PG);
    return;
  }

  if (pid == 0) {
    int before = p[0];
    p[0] = 9;
    printf("2. Con (pid %d) doc %d, sau do ghi va doc lai %d\n",
           getpid(), before, p[0]);
    exit(before == 7 && p[0] == 9 ? 0 : 1);
  }

  // Cha cho con ghi xong roi moi doc, tranh phu thuoc lich chay.
  int status = -1;
  int waited = wait(&status);
  if (waited != pid || status != 0) {
    check(0, "con ke thua gia tri 7 va ghi duoc 9");
    munmap((void *)p, PG);
    return;
  }

  int observed = p[0];
  printf("3. Cha doc lai p[0] = %d | ky vong MAP_SHARED = 9\n",
         observed);
  check(observed == 9, "cha thay thay doi cua con qua shared anonymous");
  check(munmap((void *)p, PG) == 0, "munmap");
}
int
main(void)
{
  //test_anonymous();
  //test_shared_file();
  //test_private_file();
  //test_partial_unmap();
  //test_protection();
  /*test_fork();
  test_two_processes_share_file();
  test_fit_policy();
  test_merge();
  test_hint();
  test_leak();
  // Ba test moi
  test_page_fault();
  test_lazy_allocation();
  test_boundary();*/
  //test_shared_same_page();
  //test_shared_unmap_lifetime();
  //test_shared_fork_inheritance();
  test_shared_anon_fork();

  //unlink("mm.tmp");
  if(fails == 0)
    printf("\nmmaptest: TAT CA DEU PASS\n");
  else
    printf("\nmmaptest: %d kiem tra THAT BAI\n", fails);
  exit(fails != 0);
}
