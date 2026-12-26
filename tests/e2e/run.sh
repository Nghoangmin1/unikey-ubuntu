#!/bin/bash
# Chạy test trong một GNOME Shell headless tách biệt hoàn toàn với phiên đang dùng.
# Dùng: tests/e2e/run.sh <thư_mục_tạm> [app...]
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
W=$1; shift
rm -rf "$W"; mkdir -p "$W"/{run,config,cache,data,state,component,home}; chmod 700 "$W/run"
sed "s#@EXEC@#$ROOT/build/ibus-engine-unikeyvn#; s#@ICON@#$ROOT/data/unikey-vn.svg#" "$ROOT/data/unikey-vn.xml.in" > "$W/component/unikey-vn.xml"
[ -n "${MACRO:-}" ] && mkdir -p "$W/config/unikey-vn" && printf "%b" "$MACRO" > "$W/config/unikey-vn/macro.txt"
: "${CONF:=}"; [ -n "$CONF" ] && mkdir -p "$W/config/unikey-vn" && printf "[unikey]\n%b\n" "$CONF" > "$W/config/unikey-vn/config.ini"
unset DISPLAY WAYLAND_DISPLAY IBUS_ADDRESS DBUS_SESSION_BUS_ADDRESS GNOME_SETUP_DISPLAY XAUTHORITY SESSION_MANAGER INVOCATION_ID XDG_SESSION_ID
export XDG_RUNTIME_DIR=$W/run XDG_CONFIG_HOME=$W/config XDG_CACHE_HOME=$W/cache XDG_DATA_HOME=$W/data XDG_STATE_HOME=$W/state HOME=$W/home
export IBUS_COMPONENT_PATH=/usr/share/ibus/component:$W/component UNIKEY_DEBUG=$W/engine.log W HERE XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=GNOME GSETTINGS_BACKEND=keyfile
exec dbus-run-session -- bash "$HERE/inner.sh" "$@"
