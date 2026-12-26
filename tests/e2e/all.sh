#!/bin/bash
# Test nhiều ứng dụng song song: tests/e2e/all.sh <thư_mục_tạm> [app...]   (JOBS=4)
HERE=$(cd "$(dirname "$0")" && pwd); D=$1; shift; mkdir -p "$D"
[ $# -eq 0 ] && set -- features password shell-search omnibox docs xterm gtk4 gtk4-entry vte vte-raw chrome chrome-ce firefox gtk3-x11 chrome-x11 java
printf '%s\n' "$@" | xargs -P "${JOBS:-4}" -I{} sh -c 'bash "$0/run.sh" "$1/{}" {} > "$1/{}.out" 2>&1; grep -E "^(ĐẠT|HỎNG|   |Traceback|[A-Za-z.]*Error)" "$1/{}.out" || echo "HỎNG {} (không có kết quả, xem $1/{}.out)"' "$HERE" "$D"
