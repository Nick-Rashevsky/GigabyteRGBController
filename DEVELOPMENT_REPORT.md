# Отчёт о разработке GigabyteRGBController

## Исходное состояние и план

Работа началась с чистого `origin/main` на коммите
`cb7d9982d5946f3e3e04e60fa39324de0be31f5d`. Upstream использовал
CMake и один исполняемый target Qt Quick. Пользовательские строки на китайском
были распределены между QML, CLI, диагностикой и моделями C++. Каталогов
Qt Linguist и отдельного выбора языка не было. Настройки зон, палитры,
профилей и окна записывались в `zones.ini` через QSettings. В CTest были
наборы `protocol` и `config`. Исходный screenshot-режим вызывал
обычный конструктор контроллера с подключением к оборудованию, поэтому
базовые скриншоты в облаке не запускались.

До правок собрана исходная версия Release на Debian 13 x86-64 с
Qt 6.8.3, GCC 14.2 и Ninja. Для исходного CTest потребовался offscreen-плагин.
`protocol` прошёл, а исходный `config` получил 11 ошибок записи в
недоступный облачному процессу каталог `~/.qttest`. В итоговой версии
этот тест использует собственный QTemporaryDir и проходит с теми же
проверками профилей, зон и границ значений.

Порядок работы был таким: подключить Qt Linguist и описать все строки,
добавить настройки языка, централизовать оформление, добавить новую тему и
пресеты, затем проверить совместимость на изолированном приложении.

## Итог

- **Локали.** `en_US`, `ru_RU` и `zh_CN` имеют по 305 готовых сообщений.
  Английский используется в исходниках и как запасной язык. Файлы `.qm`
  генерируются при сборке и встраиваются в исполняемый файл. Сохранены
  имена профилей, ключи INI, аргументы CLI, идентификаторы оборудования и
  обозначения протокола.
- **Настройки.** `ui.ini` хранит два предпочтения независимо от `zones.ini`.
  Интерфейс сообщает, когда для смены языка требуется перезапуск. Текст
  диагностических событий и некоторые состояния C++ формируются заранее,
  поэтому приложение сохраняет один язык на весь запуск. CLI использует
  выбранную локаль при следующем вызове. Системный диалог, предоставленный
  порталом GNOME, использует локаль сеанса.
- **Темы и пресеты.** Original остаётся темой по умолчанию. Catppuccin Macchiato
  — Arch Edition применяется к открытому окну через общие токены QML.
  Двенадцать именованных образцов используют существующий сигнал выбора
  цвета. Нажатие на образец подчиняется текущему режиму автоприменения.
- **Совместимость установки.** Имя исполняемого файла, ID desktop-записи,
  параметры CLI, правила udev и службы systemd сохранены. Схема
  `zones.ini` и механика сохранения профилей прежние.
- **Работа с upstream.** Сводная ветка `feature/localization-catppuccin`
  содержит семь тематических коммитов. `upstream/localization` пригодна
  для отдельного PR с локализацией. `upstream/catppuccin` основана прямо
  на исходном коммите и добавляет темы и пресеты к прежнему китайскому
  интерфейсу без зависимости от LinguistTools. Обе ветки локальны.

## Проверки

| Проверка | Результат |
| --- | --- |
| Release-сборка | Собрана с Qt 6.8.3 / GCC 14.2 на Linux x86-64. |
| CTest основной ветки | 3 из 3 — `protocol`, `config`, `ui`. |
| Каталоги и CLI | Все три каталога загрузились. Проверены плейсхолдеры и заполнение переводов, явный выбор, системные локали русского и китайского, fallback на английский, исходные команды и режимы. |
| Старые настройки | Исходные тесты конфигурации прошли. Приложение прочитало активный профиль из файла версии 1 и сохранило его байты при изменении языка и темы. |
| Выбор языка и темы | В изолированном Qt Quick окне с реальными компонентами клавиатурой выбраны китайский и Catppuccin. Подтверждены смена цвета уже открытого окна, уведомление о перезапуске, восстановление настроек и отсутствие обращения к пути изменения RGB. |
| Пресеты | Щелчок по Arch Blue в реальном компоненте установил `#1793D1` в существующем редакторе и пометил изменение как ожидающее применения. Использовался отключённый контроллер. |
| Длинные русские строки и масштабирование | Проверены панели на снимках и окно настроек при минимальном размере 900×700 с коэффициентом Qt 1,5. Исправлены ширина заголовков LampArray и прокрутка панели эффектов. |
| Wayland | Нативный Qt Wayland-плагин отрисовал окно в headless Weston 14.0.2 через `wl_surface.commit`. Проверка GNOME/CachyOS с подключённой B650 остаётся за владельцем. |
| CMake install | Проверен в отдельном DESTDIR. Все шесть исходных путей установки сохранены. Установленный в DESTDIR бинарник выводит справку на русском и работает в режиме скриншота под Wayland. |
| Отдельные ветки | Обе собираются как Release от исходной истории. Результаты CTest приложены к комплекту. |

## Аппаратное взаимодействие

Реализация HID-коммуникации, поиск устройств, протокол RGB Fusion 2.0,
LampArray, инициализация контроллера, поля команд, их порядок и заданные
интервалы сохранены. Правки в `HidRawDevice.cpp`, `RgbFusion2.cpp` и
`LampArray.cpp` касаются выводимых сообщений, названий и подписей журнала.
В `Config.cpp` переведены сообщения об ошибке. Проверки формирования
протокольных отчётов прошли. Правило udev и обе службы systemd побайтно
совпадают с исходными.

Для режима `--screenshot` конструктор проходит отдельную ветку с
отключённым состоянием. Он пропускает конфигурацию подсветки, обнаружение,
инициализацию, аппаратные таймеры и подписку на logind. Трассировка
`strace` всех вложенных снимков, проверки нативного Wayland и проверки
переключателей не нашла операций с `/sys/class/hidraw`, `/dev/hidraw*`,
HID ioctl или системной шиной. Автоматические аппаратные тесты, системная
установка, отправка в GitHub и создание PR не выполнялись.

## Материалы и обновление

Девять PNG в [docs/images/localization](docs/images/localization)
показывают основную страницу на трёх языках в обеих темах, а также
настройки, LampArray и журнал на русском. Журнал иллюстрирует
офлайн-режим и потому содержит только сообщение режима снимка.

Инструкции резервного копирования, установки и возврата предыдущего
исполняемого файла приведены в [BUILD.md](BUILD.md) и
[README.ru.md](README.ru.md). Исходный китайский README сохранён побайтно
как [README.zh-CN.md](README.zh-CN.md), лицензия и исходные уведомления
сохранены.

## Изменённые файлы

Пути приведены относительно исходного коммита. `A` означает добавленный
файл, `M` — изменённый.

```text
A	BUILD.md
A	CHANGELOG.md
M	CMakeLists.txt
A	CONTRIBUTING.md
A	DEVELOPMENT_REPORT.md
M	README.md
A	README.ru.md
A	README.zh-CN.md
M	desktop/GigabyteRGBController.desktop
A	docs/images/localization/en-macchiato.png
A	docs/images/localization/en-original.png
A	docs/images/localization/ru-lamparray.png
A	docs/images/localization/ru-log.png
A	docs/images/localization/ru-macchiato.png
A	docs/images/localization/ru-original.png
A	docs/images/localization/ru-settings.png
A	docs/images/localization/zh-macchiato.png
A	docs/images/localization/zh-original.png
A	i18n/grc_en_US.ts
A	i18n/grc_ru_RU.ts
A	i18n/grc_zh_CN.ts
M	qml/ColorFields.qml
M	qml/ColorWheel.qml
M	qml/EffectButton.qml
M	qml/EffectGlyph.qml
M	qml/EffectRail.qml
M	qml/EffectSettings.qml
M	qml/LabelledSlider.qml
M	qml/LampArrayPage.qml
M	qml/Main.qml
M	qml/ModalCard.qml
M	qml/PillButton.qml
M	qml/ProfileBar.qml
A	qml/SettingsPage.qml
M	qml/Swatches.qml
M	qml/Theme.qml
M	qml/TitleBar.qml
M	qml/ToggleSwitch.qml
M	qml/ToolTipBubble.qml
M	qml/WindowButton.qml
M	qml/ZoneBar.qml
M	src/Config.cpp
M	src/Controller.cpp
M	src/Controller.h
M	src/HidRawDevice.cpp
M	src/LampArray.cpp
A	src/Localization.cpp
A	src/Localization.h
M	src/RgbFusion2.cpp
A	src/UiPreferences.cpp
A	src/UiPreferences.h
M	src/main.cpp
M	tests/tst_config.cpp
M	tests/tst_protocol.cpp
A	tests/tst_ui.cpp
A	DEVELOPMENT_REPORT.md
```
