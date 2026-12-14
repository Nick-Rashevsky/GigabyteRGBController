# Build, upgrade and rollback

## Native packages

Use the artifact matching your distribution, release, and architecture. The
DEB and RPM packages are built inside the named target distribution. See the
[verification matrix](MULTI_DISTRO_REPORT.md) for tested combinations.

| Build target | Format | Install a downloaded package |
| --- | --- | --- |
| Arch Linux x86_64 | Pacman | `sudo pacman -U ./gigabytergbcontroller-0.1.1-1-x86_64.pkg.tar.zst` |
| Debian 13 x86_64 | DEB | `sudo apt install ./gigabytergbcontroller_0.1.1_debian13_amd64.deb` |
| Ubuntu 26.04 x86_64 | DEB | `sudo apt install ./gigabytergbcontroller_0.1.1_ubuntu2604_amd64.deb` |
| Fedora 44 x86_64 | RPM | `sudo dnf install ./gigabytergbcontroller-0.1.1-1.fc44.x86_64.rpm` |
| openSUSE Leap 16.0 x86_64 | RPM | `sudo zypper install --allow-unsigned-rpm ./gigabytergbcontroller-0.1.1-1.lp160.x86_64.rpm` |

Remove these packages with `sudo pacman -R gigabytergbcontroller`,
`sudo apt remove gigabytergbcontroller` or
`sudo dnf remove gigabytergbcontroller`, or
`sudo zypper remove gigabytergbcontroller`, respectively. Your user configuration
remains in your home directory. If you previously installed the GUI under
`/usr/local/bin`, launch `/usr/bin/GigabyteRGBController` to select the
package-managed copy.

## AppImage and system integration

Run the downloaded AppImage as your regular user.

```sh
chmod +x GigabyteRGBController-0.1.1-x86_64.AppImage
./GigabyteRGBController-0.1.1-x86_64.AppImage
```

Without a working FUSE mount, use `APPIMAGE_EXTRACT_AND_RUN=1`. The AppImage
contains the application, Qt libraries and QML modules. It uses the host
kernel, glibc and graphics stack (including the host OpenGL loader and HarfBuzz). The [matrix](MULTI_DISTRO_REPORT.md) records
the tested host baseline.

If the host already has the udev rule from a native package, its existing
permissions also cover the AppImage. Otherwise, install the separate
`GigabyteRGBController-0.1.1-system-integration.tar.gz` artifact. The archive
places the rule and units under `/usr/local/lib`. The units use the stable
launcher path below.

```sh
tar -tzf GigabyteRGBController-0.1.1-system-integration.tar.gz
sudo install -Dm755 GigabyteRGBController-0.1.1-x86_64.AppImage /usr/local/bin/GigabyteRGBController
sudo tar --no-same-owner -xzf GigabyteRGBController-0.1.1-system-integration.tar.gz -C /
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=hidraw
```

Enable systemd units only if you want automatic restoration. Run
`systemctl --user daemon-reload` and `sudo systemctl daemon-reload` after
installing integration files manually. The opt-in commands are
`systemctl --user enable GigabyteRGBController-restore.service` and
`sudo systemctl enable "GigabyteRGBController-resume@$USER.service"`.

## Build from source

Use CMake, a C++17 compiler, Ninja and Qt 6.5.3 or later with Qt Quick, LinguistTools
and Qt Test. The distro-specific build and QML runtime dependencies are
listed in [the container script](packaging/ci/container.sh). For Arch, install
them with the following command.

```sh
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-tools qt6-translations qt6-wayland hicolor-icon-theme glibc-locales
```

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

The build produces `build/GigabyteRGBController`. CMake compiles the three
application translation catalogs into `.qm` files and embeds them in the binary.
Qt's packaged translations cover standard Qt controls and dialogs. A file chooser
provided by the desktop portal uses the language of the GNOME session.

For a new installation, run `sudo cmake --install build` after testing. The
default prefix is `/usr/local`. Native packages configure `/usr`.
Set `CMAKE_INSTALL_PREFIX` at configure time because the units contain the
configured absolute launcher path. Use `DESTDIR` for staging and
`GRC_INSTALL_SYSTEM_INTEGRATION=OFF` for an application-only image.
The desktop and icon paths come from GNUInstallDirs. On an existing installation, use the procedure below.

On GNOME/Wayland, launch the application as your regular user. In a Wayland
session, you can explicitly select the native Qt plugin with
`QT_QPA_PLATFORM=wayland GigabyteRGBController`. The udev rule grants the active
local seat the necessary device access. If the rule was just installed, reload
it and retrigger the relevant subsystem, then relaunch the GUI.

```sh
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=hidraw
```

## Upgrade an existing installation

Close the running GUI to flush pending settings. The steps below assume a
manual installation in `/usr/local/bin`. For a package-managed installation,
upgrade through that package and keep its previous build for rollback.

1. Back up the executable and the application's settings directory. Keep the
   directory printed by the command for rollback.

   ```sh
   grc_config="${XDG_CONFIG_HOME:-$HOME/.config}/GigabyteRGBController"
   grc_backup=$(mktemp -d "$HOME/GigabyteRGBController-backup.XXXXXX")
   cp -p /usr/local/bin/GigabyteRGBController "$grc_backup/"
   if [ -d "$grc_config" ]; then
       cp -a "$grc_config" "$grc_backup/config"
   fi
   printf '%s\n' "$grc_backup"
   ```

2. From the updated source checkout, run the Release build and CTest commands
   above. Install using the same prefix and mechanism as before.

   ```sh
   sudo cmake --install build
   GigabyteRGBController --version
   GigabyteRGBController --list-profiles
   ```

3. Open the GUI as your regular user. Select your language and theme in
   **Settings**. Close and reopen the app to apply a new language. Profiles and
   settings keep their existing format. If you copied older systemd units
   into `/etc` or `~/.config/systemd/user`, use `systemctl cat` or
   `systemctl --user cat` to check which launcher path they use. [Upstream systemd instructions](README.zh-CN.md#配置持久化与开机恢复)

## Rollback

Close the GUI. Restore the backed-up executable to the same path. The earlier
binary can read current `zones.ini` settings.

```sh
grc_backup=/path/to/GigabyteRGBController-backup.XXXXXX
sudo install -m 755 "$grc_backup/GigabyteRGBController" /usr/local/bin/GigabyteRGBController
GigabyteRGBController --version
```

To also revert your lighting and profile edits made since the upgrade, restore
the backed-up `zones.ini` from `"$grc_backup/config/"` to
`"${XDG_CONFIG_HOME:-$HOME/.config}/GigabyteRGBController/zones.ini"`.
Keep `ui.ini` if you intend to use the selected language and theme in a future
upgrade. The prior version ignores that file. The udev rule now sorts before the systemd seat rule. The package manager handles replacement of files it owns.

If the binary backup is unavailable, you can build the base revision
(`cb7d9982d5946f3e3e04e60fa39324de0be31f5d`) in a separate checkout and install
it over the updated binary. The earlier build's CTest requires a display or
`QT_QPA_PLATFORM=offscreen` and a writable Qt test configuration directory.

## Hardware-free screenshots

Screenshot mode renders a fresh window with disconnected controls. It skips
device discovery, initialization, watchdogs, system-bus sleep hooks, and
`zones.ini` access. It only reads the interface preferences. Use a temporary
XDG directory to choose a language and theme for the capture.

```sh
grc_preview=$(mktemp -d)
mkdir -p "$grc_preview/GigabyteRGBController"
printf '[General]\nlanguage=ru_RU\ntheme=macchiato\n' > "$grc_preview/GigabyteRGBController/ui.ini"
XDG_CONFIG_HOME="$grc_preview" build/GigabyteRGBController --screenshot effects.png 0 -platform offscreen
XDG_CONFIG_HOME="$grc_preview" build/GigabyteRGBController --screenshot settings.png 3 -platform offscreen
```

Pages 0 through 3 are Hardware Effects, LampArray, Protocol Log and Settings.
CTest exercises synthetic reports, isolated configurations, translations and
screenshots. Hardware verification is a separate manual step on the owner's
machine.

## Test environment

The UI test suite requires generated UTF-8 locales:

- en_US.UTF-8
- ru_RU.UTF-8
- zh_CN.UTF-8
- fr_FR.UTF-8

On Arch Linux, enable missing locales in `/etc/locale.gen` and run `sudo locale-gen`.

## CI and release

`packaging/ci/run.sh debian13 /absolute/output` builds an archived copy of
the current Git commit and verifies the package in a second, clean container.
Other targets use `arch`, `ubuntu2604`, `fedora44`, `opensuse160`, and `appimage`.
The Arch recipe consumes the local snapshot; the wrapper supplies and verifies
its SHA-256 before building.

CI runs the matrix on branch pushes and pull requests. The release workflow
builds the same matrix on `v*` tags and can be dispatched manually for
testing. It gathers the verified packages and generates `SHA256SUMS`.
The repository owner can select a matching tag and explicitly set
`publish=true` to create a new release after all jobs pass. A tag push alone
produces artifacts. Existing releases and `v0.1.0` are excluded from publishing.
