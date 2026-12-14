# Contributing translations

English is the source language. Use `qsTr()` in QML and `tr()` in QObject
classes. For a free function that has no QObject context, use an explicit
translation context or a class with `Q_DECLARE_TR_FUNCTIONS`. Put whole
messages in the catalog and insert variable data with `%1`, `%2`, and so on.
Use numerus (`%n`) for grammatical plurals. Zone and profile names entered by
users, protocol identifiers, option names, effect keys in CLI and INI files,
and hardware identifiers are passed through as data.

After adding or editing source strings, regenerate the catalogs and open the
`.ts` files with Qt Linguist.

```sh
cmake --build build --target update_translations
linguist i18n/grc_ru_RU.ts i18n/grc_zh_CN.ts i18n/grc_en_US.ts
cmake --build build
ctest --test-dir build --output-on-failure
```

Some Qt 6 releases name the target `GigabyteRGBController_lupdate`. You can
also run `lupdate src qml -locations relative -ts i18n/grc_*.ts` directly
(on Arch, use `/usr/lib/qt6/bin/lupdate`). Finish and review every entry.
Keep placeholders intact. The English catalog supplies natural plurals as
well as the base strings.

For a new language, add its catalog to `qt_add_translations`, update the
supported preference and locale mapping in `src/Localization.cpp`, then add the
language's endonym to `qml/SettingsPage.qml`. Add locale and CLI cases in
`tests/tst_ui.cpp`.
Generate offscreen screenshots in both themes and check wrapped text and
labels at the minimum window size. Keep lighting behavior independent of
interface settings. [Screenshot commands](BUILD.md#hardware-free-screenshots)
