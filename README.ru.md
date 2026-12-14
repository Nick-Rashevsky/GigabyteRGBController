<!-- PROFILE-INTRO -->
# GigabyteRGBController

[English](README.md) | [Русский](README.ru.md) | [简体中文](README.zh-CN.md)

![Linux](https://img.shields.io/badge/Linux-24273a?style=for-the-badge&logo=linux)
![Arch](https://img.shields.io/badge/Arch_Linux-1793D1?style=for-the-badge&logo=archlinux&logoColor=white)
![CachyOS](https://img.shields.io/badge/CachyOS-24273a?style=for-the-badge)
![Qt](https://img.shields.io/badge/Qt_6-41CD52?style=for-the-badge&logo=qt&logoColor=white)
![License](https://img.shields.io/badge/GPL--3.0--or--later-c6a0f6?style=for-the-badge)

## О проекте

Нативное приложение для управления RGB-подсветкой материнских плат Gigabyte под Linux, использующее RGB Fusion 2.0 и HID LampArray.

Данный форк расширяет возможности оригинального проекта, добавляя полноценную локализацию, дополнительные настройки интерфейса и поддержку пакетной установки в Arch Linux и CachyOS.

### Основные возможности

- Управление цветом, яркостью и эффектами подсветки.
- Независимая настройка зон RGB.
- Русская, английская и китайская локализации.
- Автоматическое определение языка системы.
- Оригинальная тема и Catppuccin Macchiato — Arch Edition.
- Переключение тем без перезапуска приложения.
- 12 дополнительных цветовых пресетов.
- Сохранение и восстановление профилей подсветки.
- Автоматическое восстановление подсветки при входе в систему и выходе из спящего режима.
- Графический интерфейс и управление через командную строку.
- Нативная пакетная установка в Arch Linux и CachyOS.

Приложение написано на C++ с использованием Qt 6 и QML. Распространяется бесплатно под лицензией GPL-3.0-or-later.

### Поддержать разработку

Если приложение оказалось полезным для вас, вы можете добровольно поддержать дальнейшее развитие проекта.

[![Boosty](https://img.shields.io/badge/Boosty-Support-F15F2C?style=for-the-badge&logo=boosty&logoColor=white)](https://boosty.to/nick_rashevsky)
[![DonationAlerts](https://img.shields.io/badge/DonationAlerts-Donate-F59C07?style=for-the-badge)](https://www.donationalerts.com/r/nick_rashevsky)

Особая благодарность [aynX-skii](https://github.com/aynX-skii).

---

GigabyteRGBController управляет подсветкой материнских плат Gigabyte в Linux через RGB Fusion 2.0 и стандартный интерфейс HID LampArray. В приложении на Qt 6 и Qt Quick можно выбирать зоны и эффекты, настраивать цвета, сохранять профили и фильтровать журнал HID. После применения настроек аппаратные эффекты выполняет контроллер, поэтому окно приложения можно закрыть.

[English](README.md) · [简体中文 · исходная документация](README.zh-CN.md) · [Сборка и установка](BUILD.md)

## Язык, тема и цвета

Откройте вкладку **Настройки** или нажмите **Ctrl+4**. В разделе **Язык** доступны язык системы, английский, русский и упрощённый китайский. При первом запуске используется системная локаль. Для неподдерживаемой локали приложение использует английский. Чтобы применить новый язык интерфейса, закройте и снова запустите приложение. Команды CLI используют сохранённый язык при следующем запуске. Названия аргументов, режимов командной строки и пользовательских профилей сохраняются.

В разделе **Тема** можно сразу переключиться между оригинальным оформлением и **Catppuccin Macchiato — Arch Edition**. По умолчанию используется оригинальная тема. Тема меняет только цвета интерфейса. Цвета Catppuccin в палитре доступны при любом оформлении и меняют цвет выбранного эффекта. При выключенном автоприменении нажмите **Применить**, чтобы отправить изменение в выбранные зоны.

[Оригинальная тема](docs/images/localization/ru-original.png) · [Catppuccin Macchiato](docs/images/localization/ru-macchiato.png) · [Настройки](docs/images/localization/ru-settings.png) · [LampArray](docs/images/localization/ru-lamparray.png) · [Журнал протокола](docs/images/localization/ru-log.png)

## Сборка для Arch Linux и CachyOS

Установите инструменты сборки, Qt 6, языковые ресурсы Qt и плагин Wayland.

```sh
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-tools qt6-translations qt6-wayland
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

Для установки после проверки выполните `sudo cmake --install build`. Для уже установленной версии сначала сохраните резервную копию. Подробные процедуры обновления, отката и безопасного снятия скриншотов приведены в руководстве по сборке. [Обновление и откат](BUILD.md#upgrade-an-existing-installation)

## Обновление и откат

При ручной установке в `/usr/local` закройте приложение и сохраните копию
`/usr/local/bin/GigabyteRGBController` вместе с каталогом конфигурации. Затем
соберите и протестируйте обновление, выполните `sudo cmake --install build`
и проверьте список профилей через `GigabyteRGBController --list-profiles`.
При установке из пакета используйте тот же способ обновления.

Для отката закройте приложение и верните резервную копию исполняемого файла
в `/usr/local/bin/GigabyteRGBController`. Старый выпуск читает текущий
`zones.ini`. Восстановите резервный `zones.ini` только если нужно отменить и
изменения самой подсветки или профилей. [Команды обновления и отката](BUILD.md#upgrade-an-existing-installation)

## Доступ к устройству и конфигурация

Графический интерфейс запускается от обычного пользователя. Правило udev выдаёт доступ активному локальному сеансу для поддерживаемых идентификаторов ITE. Сведения о платах и режимах работы обоих интерфейсов приведены в исходной документации. [Поддерживаемое оборудование](README.zh-CN.md#支持的硬件)

Профили, зоны, пользовательская палитра и геометрия окна хранятся в `${XDG_CONFIG_HOME:-$HOME/.config}/GigabyteRGBController/zones.ini`. Язык и тема хранятся в соседнем файле `ui.ini`. Восстановление подсветки при входе и пробуждении по-прежнему поддерживают существующие службы systemd.

```sh
GigabyteRGBController --help
GigabyteRGBController --list-profiles
```

Лицензия GPL-3.0-or-later, авторство и благодарности исходного проекта сохранены. [Лицензия](LICENSE) · [Благодарности](README.zh-CN.md#致谢与许可)
