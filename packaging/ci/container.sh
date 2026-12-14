#!/usr/bin/env bash
set -euo pipefail

target=$1
phase=$2
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=offscreen
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
export DEBIAN_FRONTEND=noninteractive

case "$target" in
    debian13|ubuntu2604|appimage)
        if [[ -r /run/grc-ca.pem ]]; then
            sed -i 's|http://|https://|g' /etc/apt/sources.list.d/*.sources
            install -m 644 /run/grc-ca.pem /etc/grc-ca.pem
            export CURL_CA_BUNDLE=/etc/grc-ca.pem
            printf 'Acquire::https::CaInfo "/etc/grc-ca.pem";\n' > /etc/apt/apt.conf.d/99-grc-ca
        fi
        apt-get update
        ;;
    fedora44)
        if [[ -r /run/grc-ca.pem ]]; then
            cp /run/grc-ca.pem /etc/pki/ca-trust/source/anchors/grc-ca.crt
            update-ca-trust
        fi
        ;;
    opensuse160)
        if [[ -r /run/grc-ca.pem ]]; then
            cp /run/grc-ca.pem /etc/pki/trust/anchors/grc-ca.pem
            update-ca-certificates
        fi
        zypper --non-interactive --gpg-auto-import-keys refresh
        ;;
    arch)
        if [[ -r /run/grc-ca.pem ]]; then
            cp /run/grc-ca.pem /etc/ca-certificates/trust-source/anchors/grc-ca.crt
            update-ca-trust
        fi
        pacman -Syu --noconfirm
        ;;
    *) printf 'Unknown target %s\n' "$target" >&2; exit 1 ;;
esac

if [[ $phase == build ]]; then
    case "$target" in
        debian13|ubuntu2604|appimage)
            apt-get install -y --no-install-recommends \
                build-essential cmake ninja-build debhelper dpkg-dev locales ca-certificates \
                qt6-base-dev qt6-declarative-dev qt6-tools-dev qt6-l10n-tools \
                qml6-module-qtcore qml6-module-qtqml qml6-module-qtqml-models \
                qml6-module-qtqml-workerscript qml6-module-qtquick \
                qml6-module-qtquick-controls qml6-module-qtquick-dialogs \
                qml6-module-qtquick-layouts qml6-module-qtquick-templates qml6-module-qtquick-window
            if [[ $target == appimage ]]; then
                apt-get install -y --no-install-recommends curl file desktop-file-utils \
                    qt6-wayland libgl1 libxkbcommon-x11-0 librsvg2-bin
            fi
            ;;
        fedora44)
            dnf -y install rpm-build gcc-c++ cmake ninja-build glibc-locale-source \
                'cmake(Qt6Core)' 'cmake(Qt6Quick)' 'cmake(Qt6QuickControls2)' \
                'cmake(Qt6QuickLayouts)' 'cmake(Qt6DBus)' 'cmake(Qt6Test)' 'cmake(Qt6LinguistTools)'
            ;;
        opensuse160)
            zypper --non-interactive install rpm-build gcc-c++ cmake ninja glibc-i18ndata \
                'cmake(Qt6Core)' 'cmake(Qt6Quick)' 'cmake(Qt6QuickControls2)' \
                'cmake(Qt6QuickLayouts)' 'cmake(Qt6DBus)' 'cmake(Qt6Test)' 'cmake(Qt6LinguistTools)' \
                qt6-declarative-imports
            ;;
        arch)
            pacman -S --noconfirm --needed cmake ninja qt6-base qt6-declarative \
                qt6-tools qt6-wayland hicolor-icon-theme glibc-locales
            ;;
    esac

    for locale in en_US ru_RU zh_CN fr_FR; do
        if ! locale -a | grep -Fix "$locale.utf8" >/dev/null; then
            localedef -i "$locale" -f UTF-8 "$locale.UTF-8"
        fi
        locale -a | grep -Fix "$locale.utf8"
    done
    locale -a

    cd /tmp
    tar -xf /input/GigabyteRGBController-*.tar.gz
    src=$(find /tmp -maxdepth 1 -type d -name 'GigabyteRGBController-*')
    version=${src##*-}
    case "$target" in
        debian13|ubuntu2604)
            cp -a "$src/packaging/debian" "$src/debian"
            cd "$src"
            dpkg-buildpackage -us -uc -b -j"$CMAKE_BUILD_PARALLEL_LEVEL"
            deb=(/tmp/gigabytergbcontroller_"$version"_amd64.deb)
            dpkg-deb --contents "${deb[0]}"
            cp "${deb[0]}" "/output/gigabytergbcontroller_${version}_${target}_amd64.deb"
            ;;
        fedora44|opensuse160)
            rpm_flags=()
            if [[ $target == opensuse160 ]]; then
                rpm_flags=(--define 'dist .lp160')
            fi
            rpmbuild -bb "${rpm_flags[@]}" --define '_topdir /tmp/rpmbuild' --define '_sourcedir /input' \
                "$src/packaging/rpm/gigabytergbcontroller.spec"
            rpm=(/tmp/rpmbuild/RPMS/x86_64/gigabytergbcontroller-"$version"-*.rpm)
            rpm -qlp "${rpm[0]}"
            cp "${rpm[0]}" /output/
            ;;
        arch)
            useradd -m builder
            install -d -o builder -g builder /build
            cd /build
            install -o builder -g builder -m 644 "$src/packaging/arch/PKGBUILD" /input/*.tar.gz ./
            digest=$(sha256sum "GigabyteRGBController-$version.tar.gz" | cut -d' ' -f1)
            sed -i "s/sha256sums=('SKIP')/sha256sums=('$digest')/" PKGBUILD
            runuser -u builder -- makepkg --noconfirm
            runuser -u builder -- makepkg --printsrcinfo | sed -E "s/$digest/SKIP/" > /tmp/SRCINFO
            diff -u <(sort "$src/packaging/arch/.SRCINFO") <(sort /tmp/SRCINFO)
            pkg=(gigabytergbcontroller-"$version"-*-x86_64.pkg.tar.zst)
            pacman -Qlp "${pkg[0]}"
            cp "${pkg[0]}" /output/
            ;;
        appimage)
            "$src/packaging/appimage/build.sh" "$src" /output
            ;;
    esac
elif [[ $phase == verify ]]; then
    case "$target" in
        debian13|ubuntu2604) apt-get install -y /output/*.deb ;;
        fedora44) dnf -y install /output/*.rpm ;;
        opensuse160) zypper --non-interactive install --allow-unsigned-rpm findutils diffutils /output/*.rpm ;;
        arch) pacman -U --noconfirm /output/*.pkg.tar.zst ;;
        appimage)
            apt-get install -y --no-install-recommends libgl1 libegl1 libopengl0 libx11-6 libxkbcommon0 \
                libxcb1 libfontconfig1 libharfbuzz0b libdbus-1-3 libcom-err2 libsm6 fonts-dejavu-core
            ;;
    esac
    /input/smoke.sh "$target"
else
    printf 'Unknown phase %s\n' "$phase" >&2
    exit 1
fi
