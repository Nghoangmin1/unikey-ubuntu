#!/bin/bash
# Gỡ bộ gõ và trả lại nguồn nhập trước khi cài. Giữ lại ~/.config/unikey-vn (cấu hình, gõ tắt).
set -uo pipefail
UNIT=org.freedesktop.IBus.session.GNOME.service
BAK=$HOME/.config/unikey-vn/sources.bak
[ -f "$BAK" ] && gsettings set org.gnome.desktop.input-sources sources "$(cat "$BAK")" && rm "$BAK"
HOTKEY=$HOME/.config/unikey-vn/unicode-hotkey.bak
[ -f "$HOTKEY" ] && gsettings set org.freedesktop.ibus.panel.emoji unicode-hotkey "$(cat "$HOTKEY")" && rm "$HOTKEY"
systemctl --user disable --now --quiet unikey-ibus-x11.service
rm -f "$HOME/.config/systemd/user/unikey-ibus-x11.service"
rm -f "$HOME/.config/systemd/user/$UNIT.d/unikey-vn.conf" "$HOME/.local/share/ibus/component/unikey-vn.xml"
rmdir "$HOME/.config/systemd/user/$UNIT.d" 2>/dev/null
ibus write-cache; systemctl --user daemon-reload; systemctl --user restart "$UNIT"
[ -n "${DISPLAY:-}" ] && sleep 1 && systemd-run --user --quiet --collect /usr/libexec/ibus-x11
echo "Đã gỡ. Xoá nốt chương trình: sudo rm -r $(cd "$(dirname "$0")" && pwd)"
