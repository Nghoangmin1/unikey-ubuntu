#!/bin/bash
# Cài bộ gõ cho người dùng hiện tại, không cần sudo. Engine chạy ngay trong thư mục này (bin/).
set -euo pipefail
cd "$(dirname "$0")"
UNIT=org.freedesktop.IBus.session.GNOME.service
DEST=$PWD/bin
COMP=$HOME/.local/share/ibus/component
DROP=$HOME/.config/systemd/user/$UNIT.d
CONF=$HOME/.config/unikey-vn

if pkg-config --exists ibus-1.0; then make -s
elif [ ! -x build/ibus-engine-unikeyvn ]; then
    echo "Chưa có bản build. Chạy: sudo apt install g++ make pkg-config libibus-1.0-dev"; exit 1
fi

mkdir -p "$DEST" "$COMP" "$DROP" "$CONF"
install -m755 build/ibus-engine-unikeyvn "$DEST/ibus-engine-unikeyvn.new"
mv -f "$DEST/ibus-engine-unikeyvn.new" "$DEST/ibus-engine-unikeyvn"   # thay được cả khi đang chạy
install -m644 data/unikey-vn.svg "$DEST/"
sed "s#@EXEC@#$DEST/ibus-engine-unikeyvn#; s#@ICON@#$DEST/unikey-vn.svg#" data/unikey-vn.xml.in > "$COMP/unikey-vn.xml"
printf '[Service]\nEnvironment=IBUS_COMPONENT_PATH=/usr/share/ibus/component:%s\n' "$COMP" > "$DROP/unikey-vn.conf"

cat > "$HOME/.config/systemd/user/unikey-ibus-x11.service" <<EOF
[Unit]
Description=Giữ ibus-x11 luôn chạy để gõ được trong ứng dụng Java
After=org.freedesktop.IBus.session.GNOME.service gnome-session-initialized.target
PartOf=gnome-session-initialized.target
StartLimitIntervalSec=0

[Service]
ExecStart=$PWD/data/keep-ibus-x11.sh
Restart=always
RestartSec=1

[Install]
WantedBy=gnome-session.target
EOF

# Ctrl+Shift+U của IBus (nhập mã Unicode) nuốt các phím gõ sau đó và trùng phím URL-decode của Burp.
EMOJI="org.freedesktop.ibus.panel.emoji unicode-hotkey"
[ -f "$CONF/unicode-hotkey.bak" ] || gsettings get $EMOJI > "$CONF/unicode-hotkey.bak"
gsettings set $EMOJI "[]"

export IBUS_COMPONENT_PATH=/usr/share/ibus/component:$COMP
ibus write-cache
systemctl --user daemon-reload
systemctl --user restart "$UNIT"
for _ in $(seq 20); do ibus list-engine 2>/dev/null | grep -q UnikeyVN && break; sleep 0.25; done
ibus list-engine | grep -q UnikeyVN || { echo "IBus chưa nhận ra bộ gõ"; exit 1; }

# Unikey đứng đầu, giữ lại các nguồn khác trừ Bamboo.
SRC=$(gsettings get org.gnome.desktop.input-sources sources)
[ -f "$CONF/sources.bak" ] || echo "$SRC" > "$CONF/sources.bak"
NEW=$(python3 -c 'import ast,sys
old=ast.literal_eval(sys.argv[1].replace("@a(ss) ",""))
print([("ibus","UnikeyVN")]+[s for s in old if s[1]!="UnikeyVN" and not s[1].startswith("Bamboo")])' "$SRC")
# GNOME chỉ đổi nguồn đang dùng khi danh sách thay đổi, nên về "us" trước rồi mới đặt danh sách mới.
gsettings set org.gnome.desktop.input-sources sources "[('xkb','us')]"; sleep 1
gsettings set org.gnome.desktop.input-sources sources "$NEW"; sleep 0.5
gsettings set org.gnome.desktop.input-sources mru-sources "$NEW"
# Cầu nối cho ứng dụng Java (Burp...) tắt theo khi IBus khởi động lại; dịch vụ này bật nó lại.
systemctl --user enable --quiet unikey-ibus-x11.service
systemctl --user restart unikey-ibus-x11.service
sleep 1
[ "$(ibus engine 2>/dev/null)" = UnikeyVN ] || echo "Chưa tự chuyển sang Unikey: bấm Super+Space để chọn."
echo "Đã cài. Nguồn nhập: $NEW"
