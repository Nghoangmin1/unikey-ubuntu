#!/bin/bash
# GNOME chỉ bật ibus-x11 một lần lúc đăng nhập. Chờ bản đang chạy (nếu có) tắt rồi chạy bản thay thế;
# bản thay thế tắt thì systemd gọi lại script này.
sleep 2
while p=$(pgrep -o -u "$(id -u)" -x ibus-x11); do tail --pid="$p" -f /dev/null; done
exec /usr/libexec/ibus-x11
