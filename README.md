# Unikey cho Ubuntu

Bộ gõ tiếng Việt kiểu UniKey cho GNOME/Wayland, chạy như một engine IBus. Gõ thẳng, không gạch chân.
Đây là mã viết mới theo cách gõ của UniKey, không phải mã nguồn UniKey gốc.

## Cài đặt
Đã thử trên Ubuntu 26.04, GNOME 50, Wayland.

```sh
sudo apt install g++ make pkg-config libibus-1.0-dev
sudo install -d -o "$USER" -g "$USER" /opt/unikey
git clone https://github.com/Nghoangmin1/unikey-ubuntu.git /opt/unikey
/opt/unikey/install.sh
```

Engine chạy ngay từ thư mục này, đừng xoá sau khi cài. Gỡ: `/opt/unikey/uninstall.sh`.

## Sử dụng
- **Ctrl+Shift**: đổi Việt/Anh (chữ V/E trên thanh trên cùng). Bấm vào chữ đó để mở menu tuỳ chọn.
  Chỉ có tác dụng khi con trỏ đang ở ô nhập chữ (giới hạn của GNOME trên Wayland); ở chỗ khác dùng **Super+Space**.
- **Ctrl+Shift+U** nhập mã Unicode của IBus bị tắt khi cài: nó nuốt phím gõ sau đó và trùng phím URL-decode của Burp. `uninstall.sh` bật lại.
- Gõ tắt: `~/.config/unikey-vn/macro.txt`, mỗi dòng `viết_tắt:nội dung`, lưu là dùng được ngay.
- Gõ lặp để huỷ dấu: `aaa` → `aa`, `ass` → `as`, `ww` → `w`.

## LinOffice (Word, Excel trong máy ảo Windows)
Bộ gõ này không với tới Word/Excel của LinOffice; ở đó cần UniKey chạy trong Windows.
Chế độ đang dùng nằm ở file `~/.config/unikey-vn/mode` (một chữ `V` hoặc `E`). Chương trình khác đọc file này để biết chế độ,
ghi vào thì bộ gõ và chữ trên thanh đổi theo.

## Sửa mã
Sửa xong chạy lại `./install.sh`.

- `src/vnword.*`: luật tiếng Việt (Telex, VNI, chính tả, đặt dấu) · test: `make test`
- `src/engine.cpp`: nối với IBus; đầu file giải thích cách sửa chữ cho từng loại ứng dụng
- `tests/e2e/all.sh <thư_mục_tạm> [app...]`: gõ thật vào ứng dụng trong GNOME Shell headless tách biệt

Dò lỗi: đặt `UNIKEY_DEBUG=/đường/dẫn/file` cho dịch vụ IBus. File này ghi lại nội dung gõ, xong thì xoá.
