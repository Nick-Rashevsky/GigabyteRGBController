# Build, upgrade and rollback

## Arch Linux and CachyOS

Qt 6.12 or later is required. Install the build tools, Qt Quick, Linguist tools,
Qt's standard translations and the Wayland platform plugin.

```sh
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-tools qt6-translations qt6-wayland

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

The build produces `build/GigabyteRGBController`. CMake compiles the three
application translation catalogs into `.qm` files and embeds them in the binary.
Qt's packaged translations cover standard Qt controls and dialogs. A file chooser
provided by the desktop portal uses the language of the GNOME session.

For a new installation, run `sudo cmake --install build` after testing. The
default prefix is `/usr/local`, which matches the paths used by the supplied
systemd units. The desktop entry, icon, udev rule and systemd units are installed
under the same prefix. On an existing installation, use the procedure below.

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
   **Settings**. Close and reopen the app to apply a new language. Existing
   units, profile data and the udev rule require no migration. Use the existing
   login and resume units as configured on your machine. [Upstream systemd instructions](README.zh-CN.md#配置持久化与开机恢复)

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
upgrade. The prior version ignores that file. The desktop entry, udev rule and
systemd units use the same paths in both versions.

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

Tested with Qt 6.12.1 and GCC 16.2.1 on CachyOS.
