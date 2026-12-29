# System bus giả, rỗng: shell test không được chạm tới GDM/logind của phiên thật.
exec 3< <(exec dbus-daemon --session --nofork --print-address 2>/dev/null); BUSPID=$!
read -r DBUS_SYSTEM_BUS_ADDRESS <&3; export DBUS_SYSTEM_BUS_ADDRESS
gsettings set org.gnome.desktop.input-sources sources "[('ibus','UnikeyVN'),('xkb','us')]"
gsettings set org.freedesktop.ibus.panel.emoji unicode-hotkey "${UNICODE_HOTKEY:-[]}"   # như install.sh
gsettings set org.gnome.shell welcome-dialog-last-shown-version '999'
gsettings set org.gnome.desktop.interface enable-animations false
gsettings set org.gnome.desktop.interface enable-hot-corners false
gnome-shell --headless --virtual-monitor 1280x800 --wayland-display wl-test --unsafe-mode > "$W/shell.log" 2>&1 & P2=$!
export WAYLAND_DISPLAY=wl-test
timeout 50 python3 "$HERE/drive.py" "$@"; rc=$?
kill $P2 2>/dev/null; sleep 0.5; kill -9 $P2 2>/dev/null; kill $BUSPID 2>/dev/null
exit $rc
