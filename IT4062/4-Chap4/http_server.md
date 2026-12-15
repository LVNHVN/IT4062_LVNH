- Trong chương trình http_server.c, GET dùng để xem thư mục hoặc lấy tệp, còn POST dùng để tải tệp lên.

- Máy chủ truyền HTTP qua TCP, lắng nghe trên mọi giao diện IPv4 ở cổng 8888 và tạo một luồng riêng cho mỗi kết nối.

- Máy chủ gọi recv() cho đến khi gặp dòng trống đánh dấu hết phần đầu của yêu cầu. Sau đó, chương trình lấy phương thức và đường dẫn từ dòng đầu tiên.

- Khi nhận GET đến một thư mục, máy chủ trả về trang HTML liệt kê nội dung thư mục. Trang gốc có thêm biểu mẫu với hai ô chọn tệp để tải lên.

- Nếu đường dẫn GET kết thúc bằng dấu sao, máy chủ bỏ dấu này, mở tệp, xác định Content-Type theo phần mở rộng và gửi nội dung theo từng khối. Máy chủ trả 200 OK khi mở được tệp và 500 Internal Server Error nếu mở thất bại.

- Với POST, máy chủ đọc phần thân theo Content-Length và dùng chuỗi phân cách của multipart/form-data để tách các tệp. Chương trình ghi từng tệp theo tên nhận được rồi trả 200 OK với phần thân rỗng.

- Phản hồi ghi phiên bản HTTP/1.1 và máy chủ đóng kết nối sau mỗi yêu cầu. Nếu phần thân của POST đến cùng lúc với phần đầu, chương trình bỏ qua các byte phần thân đã đọc và có thể chờ dù trình duyệt đã gửi hết.
