#!/usr/bin/env bash
set -euo pipefail

target=$1
command -v find >/dev/null
command -v cmp >/dev/null
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
test_root=$(mktemp -d)
trap 'rm -rf "$test_root"' EXIT
export XDG_CONFIG_HOME="$test_root/config" XDG_RUNTIME_DIR="$test_root/run"
mkdir -p -m 700 "$XDG_CONFIG_HOME/GigabyteRGBController" "$XDG_RUNTIME_DIR"

binary=/usr/bin/GigabyteRGBController
if [[ $target == appimage ]]; then
    images=(/output/*.AppImage)
    export APPIMAGE_EXTRACT_AND_RUN=1
    binary=${images[0]}
    cd "$test_root"
    "$binary" --appimage-extract >/dev/null
    test -f squashfs-root/usr/share/applications/GigabyteRGBController.desktop
    test -f squashfs-root/usr/share/icons/hicolor/scalable/apps/GigabyteRGBController.svg
    test -z "$(find squashfs-root -type f \( -name '*.rules' -o -name '*.service' \) -print -quit)"
    test -n "$(find squashfs-root -name 'libQt6Quick.so.6' -print -quit)"
    test -n "$(find squashfs-root -path '*/QtQuick/Controls/Basic/qmldir' -print -quit)"
    integration=(/output/*-system-integration.tar.gz)
    tar -tf "${integration[0]}" | grep '70-rgbfusion2.rules'
    for unit in user/GigabyteRGBController-restore.service system/GigabyteRGBController-resume@.service; do
        tar -xOf "${integration[0]}" "usr/local/lib/systemd/$unit" \
            | grep -F 'ExecStart="/usr/local/bin/GigabyteRGBController"'
    done
else
    test -x "$binary"
    test -f /usr/share/applications/GigabyteRGBController.desktop
    test -f /usr/share/icons/hicolor/scalable/apps/GigabyteRGBController.svg
    test -f /usr/lib/udev/rules.d/70-rgbfusion2.rules
    for unit in /usr/lib/systemd/{user/GigabyteRGBController-restore,system/GigabyteRGBController-resume@}.service; do
        grep -F 'ExecStart="/usr/bin/GigabyteRGBController"' "$unit"
    done
    test -z "$(find /etc/systemd -lname '*GigabyteRGBController*.service' -print -quit)"
fi

"$binary" --version | grep -E '^GigabyteRGBController [0-9]+\.[0-9]+\.[0-9]+'
for language in en_US ru_RU zh_CN; do
    case "$language" in
        en_US) help='Usage:' ;;
        ru_RU) help='Использование:' ;;
        zh_CN) help='用法:' ;;
    esac
    for theme in original macchiato; do
        printf '[General]\nlanguage=%s\ntheme=%s\n' "$language" "$theme" \
            > "$XDG_CONFIG_HOME/GigabyteRGBController/ui.ini"
        "$binary" --help > "$test_root/help"
        grep -F "$help" "$test_root/help"
        if ! "$binary" --screenshot "$test_root/$language-$theme.png" 3 -platform offscreen \
                2>"$test_root/stderr" || [[ -s $test_root/stderr ]]; then
            cat "$test_root/stderr" >&2
            exit 1
        fi
        test -s "$test_root/$language-$theme.png"
    done
done
printf '[General]\nlanguage=zh_CN\ntheme=macchiato\n' | cmp - "$XDG_CONFIG_HOME/GigabyteRGBController/ui.ini"
test ! -e "$XDG_CONFIG_HOME/GigabyteRGBController/zones.ini"

# The container has no hidraw passthrough. Check that the normal UI stays up.
test -z "$(find /dev -maxdepth 1 -name 'hidraw*' -print -quit)"
status=0
timeout 3 "$binary" -platform offscreen || status=$?
test "$status" -eq 124

case "$target" in
    debian13|ubuntu2604) apt-get purge -y gigabytergbcontroller ;;
    fedora44) dnf -y remove gigabytergbcontroller ;;
    opensuse160) zypper --non-interactive remove gigabytergbcontroller ;;
    arch) pacman -R --noconfirm gigabytergbcontroller ;;
    appimage) exit 0 ;;
esac
test ! -e "$binary"
test ! -e /usr/lib/udev/rules.d/70-rgbfusion2.rules
test ! -e /usr/lib/systemd/user/GigabyteRGBController-restore.service
test ! -e /usr/lib/systemd/system/GigabyteRGBController-resume@.service
