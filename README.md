<!-- PROFILE-INTRO -->
# GigabyteRGBController

[English](README.md) | [Русский](README.ru.md) | [简体中文](README.zh-CN.md)

![Linux](https://img.shields.io/badge/Linux-24273a?style=for-the-badge&logo=linux)
![Arch](https://img.shields.io/badge/Arch_Linux-1793D1?style=for-the-badge&logo=archlinux&logoColor=white)
![CachyOS](https://img.shields.io/badge/CachyOS-24273a?style=for-the-badge)
![Qt](https://img.shields.io/badge/Qt_6-41CD52?style=for-the-badge&logo=qt&logoColor=white)
![License](https://img.shields.io/badge/GPL--3.0--or--later-c6a0f6?style=for-the-badge)

## About

A native Linux application for controlling Gigabyte motherboard RGB lighting through RGB Fusion 2.0 and HID LampArray.

This fork extends the original project with multilingual support, interface customization and Linux distribution packaging.

### Key features

- RGB color, brightness and lighting effect controls.
- Independent RGB zone configuration.
- English, Russian and Simplified Chinese localization.
- Automatic system language detection.
- Original and Catppuccin Macchiato — Arch Edition themes.
- Live theme switching.
- 12 additional color presets.
- Lighting profile management and restoration.
- Automatic lighting restoration at login and after system resume.
- Graphical and command-line interfaces.
- Native distribution packages and an AppImage build.

Built with C++, Qt 6 and QML. Free and open-source software distributed under GPL-3.0-or-later.

### Support development

If you find this application useful, consider supporting its further development.

[![Boosty](https://img.shields.io/badge/Boosty-Support-F15F2C?style=for-the-badge&logo=boosty&logoColor=white)](https://boosty.to/nick_rashevsky)
[![DonationAlerts](https://img.shields.io/badge/DonationAlerts-Donate-F59C07?style=for-the-badge)](https://www.donationalerts.com/r/nick_rashevsky)

Special thanks to [aynX-skii](https://github.com/aynX-skii).

---

GigabyteRGBController controls Gigabyte motherboard lighting on Linux through RGB Fusion 2.0 and the standard HID LampArray interface. The Qt 6/Qt Quick interface offers zone selection, onboard effects, color controls, profiles, and a filterable HID report log. The selected effects run on the controller. You can close the application after applying them.

[Русский](README.ru.md) · [简体中文 · original documentation](README.zh-CN.md) · [Build and install](BUILD.md)

## Install

Choose the package built for your distribution and version, then use
`pacman -U` for Arch, `apt install ./package.deb` for Debian or Ubuntu, or
`dnf install ./package.rpm` for Fedora, or `zypper install ./package.rpm` for
openSUSE Leap. The AppImage has a separate host integration archive. See the build guide for exact filenames and removal
commands, and check the report for the tested environments.
[Install guide](BUILD.md#native-packages) · [Verification matrix](MULTI_DISTRO_REPORT.md)

## Interface

Open **Settings** with the tab or **Ctrl+4**. **Language** offers System default, English, Русский, and 简体中文. The operating system locale is used on first launch, with English as the fallback. Close and reopen the application to apply a new interface language. CLI messages use the saved preference on their next invocation. Commands such as `--set static` and your profile names stay the same in every language.

**Theme** switches immediately between **Original** and **Catppuccin Macchiato — Arch Edition**. Original is the default. The theme changes the application UI colors. The separate Catppuccin preset swatches in the color picker are available with either theme. Selecting a swatch edits the current effect color. With Auto-apply off, use **Apply** to send the edit to the selected zones.

| Language | Original | Catppuccin Macchiato |
| --- | --- | --- |
| English | [Effects](docs/images/localization/en-original.png) | [Effects](docs/images/localization/en-macchiato.png) |
| Русский | [Эффекты](docs/images/localization/ru-original.png) | [Эффекты](docs/images/localization/ru-macchiato.png) |
| 简体中文 | [灯效](docs/images/localization/zh-original.png) | [灯效](docs/images/localization/zh-macchiato.png) |

[Settings](docs/images/localization/ru-settings.png) · [LampArray](docs/images/localization/ru-lamparray.png) · [Protocol log](docs/images/localization/ru-log.png)

## Hardware and permissions

The application accesses `/dev/hidraw*` through the kernel. The supplied udev rule grants access to the active local login for supported ITE controller IDs. Launch the GUI as your usual user. The upstream project documents its hardware support, two interface types, and the behavior of the LampArray fallback. [Original hardware documentation](README.zh-CN.md#支持的硬件)

The Hardware Effects page uses the RGB Fusion interface for eight zones and onboard animations. With the optional LampArray fallback enabled, the application uses the standard interface for a single color. The LampArray page can also inspect the lamps the controller exposes. Model and firmware identifiers appear as reported by the hardware.

## Profiles and command line

```sh
GigabyteRGBController --help
GigabyteRGBController --list-profiles
GigabyteRGBController --profile 'Evening'
```

Profiles, zone settings, custom swatches, and window geometry live at `${XDG_CONFIG_HOME:-$HOME/.config}/GigabyteRGBController/zones.ini`. Language and theme are stored in the separate `ui.ini` in the same directory. The supplied systemd units can restore saved lighting at login and after resume. See the build guide for installation, upgrade and rollback. [Build guide](BUILD.md)

License and authorship are preserved under the upstream GPL-3.0-or-later license. [License](LICENSE) · [Upstream acknowledgements](README.zh-CN.md#致谢与许可)
