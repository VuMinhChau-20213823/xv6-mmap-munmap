# Bảo vệ Task 1 trên xv6

Trong thư mục chứa Makefile, chạy `make qemu` với bộ công cụ RISC-V và QEMU như ở week6. Bản này đã bỏ các object, dependency và fs.img cũ. Khi shell xv6 hiện dấu $, nhập tên lệnh và nhấn Enter. Mỗi lệnh chạy trong một tiến trình mới. Có thể chạy lại từng lệnh theo yêu cầu của giảng viên.

| Lệnh | Thao tác và điểm cần chỉ trên màn hình |
|---|---|
| vmaanon | Map 2 trang anonymous với fd = -1. Đọc hai byte đầu được 0, ghi và đọc lại A, B, rồi gỡ vùng. |
| vmaproc | So sánh PID cha/con và địa chỉ cuối VMA. Con cắt một trang. Cha đợi con thoát rồi in bảng của mình và đọc B từ trang thứ hai. |
| vmafit | Hai lỗ trống nằm giữa các trang đang dùng. Xin 1 trang hai lần trên cùng bố cục. Đối chiếu địa chỉ dự kiến và địa chỉ mmap thực trả về. Chính sách trong week6 là toàn hệ thống, nên chạy riêng demo này. Lệnh phục hồi chính sách khi chạy xong. |
| vmasplit | Gỡ trang giữa của một VMA 5 trang. Hai dòng kết quả bao phủ 2 trang bên trái và 2 trang bên phải. |
| vmamerge | Lấp trang trống giữa hai VMA anonymous bằng một mapping cùng thuộc tính. Số dòng giảm từ 2 xuống 1 và đọc lại được L, M, R. |
| vmapart | Gỡ lần lượt đầu, cuối và giữa vùng A B C D E. Theo dõi start/end sau mỗi thao tác và đọc lại B, D. |

## Đọc bảng

Mỗi dòng là một VMA thật do kernel duyệt từ myproc()->vma_head. Khoảng [start, end) gồm start và kết thúc ngay trước end. Một trang là 4096 byte (0x1000). Cột pages là số trang địa chỉ ảo của vùng. Ví dụ 5 trang sau khi gỡ trang chính giữa sẽ thành hai vùng 2 trang cách nhau 0x1000 byte.

## Cách tự tích hợp vào nhánh của nhóm

1. Thêm các file user/vma*.c của sáu lệnh và user/vmademo.h. Mỗi file .c có main riêng. Header chứa các thao tác dùng chung như tạo mapping anonymous, munmap và kiểm tra số dòng.
2. Đối chiếu các thay đổi ở kernel/sysmmap.c (sys_vmashow), kernel/syscall.h (số syscall 28 trong bản week6), kernel/syscall.c (khai báo và bảng dispatch), user/user.h và user/usys.pl (giao diện user). Nếu nhánh của nhóm đã dùng số 28, chọn số còn trống. Syscall chỉ đọc bảng của tiến trình gọi và trả về số VMA. Các thao tác mmap, munmap và fork vẫn dùng code week6.
3. Thêm sáu mục vào UPROGS trong Makefile theo dạng $U/_vmasplit. mkfs đưa các chương trình vào fs.img. Ở shell xv6 gõ vmasplit, bỏ dấu gạch dưới.
4. Chạy từng lệnh và lưu transcript thực tế khi bảo vệ. Nếu một điều kiện sai, demo in LOI và thoát với mã 1. Các dòng hiển thị dữ liệu là giá trị đọc từ bộ nhớ hoặc kernel lúc chạy.
