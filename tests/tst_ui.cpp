#include "../src/Localization.h"
#include "../src/UiPreferences.h"

#include <QFile>
#include <QImage>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>

class UiTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_temp;

    void runApp(QProcess &app, const QStringList &arguments, int expectedExit = 0,
                const QString &systemLocale = QStringLiteral("C.UTF-8"))
    {
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("LC_ALL"), systemLocale);
        environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        environment.insert(QStringLiteral("XDG_CONFIG_HOME"), m_temp.path());
        environment.insert(QStringLiteral("XDG_CACHE_HOME"), m_temp.path());
        app.setProcessEnvironment(environment);
        app.start(QCoreApplication::applicationDirPath()
                      + QStringLiteral("/GigabyteRGBController"), arguments);
        QVERIFY2(app.waitForStarted(), qPrintable(app.errorString()));
        QVERIFY2(app.waitForFinished(15000), qPrintable(app.errorString()));
        const QByteArray diagnostics = app.readAllStandardError();
        QVERIFY2(diagnostics.isEmpty(), diagnostics.constData());
        QCOMPARE(app.exitStatus(), QProcess::NormalExit);
        QCOMPARE(app.exitCode(), expectedExit);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_temp.isValid());
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_temp.path()));
    }

    void init()
    {
        QFile::remove(Localization::preferencesPath());
    }

    void localeResolution()
    {
        using Localization::resolveLanguage;
        QCOMPARE(resolveLanguage("system", QLocale("en_GB")), "en_US");
        QCOMPARE(resolveLanguage("system", QLocale("ru_RU")), "ru_RU");
        QCOMPARE(resolveLanguage("system", QLocale("zh_CN")), "zh_CN");
        QCOMPARE(resolveLanguage("system", QLocale("zh_TW")), "en_US");
        QCOMPARE(resolveLanguage("system", QLocale("fr_FR")), "en_US");
        QCOMPARE(resolveLanguage("zh_CN", QLocale("ru_RU")), "zh_CN");
    }

    void preferencesSurviveReloading()
    {
        UiPreferences preferences;
        QCOMPARE(preferences.language(), "system");
        QCOMPARE(preferences.theme(), "original");
        QVERIFY(!preferences.selectLanguage("invalid"));
        QVERIFY(!preferences.selectTheme("invalid"));
        QVERIFY(preferences.selectLanguage("ru_RU"));
        QVERIFY(preferences.selectTheme("macchiato"));

        UiPreferences reloaded;
        QCOMPARE(reloaded.language(), "ru_RU");
        QVERIFY(!reloaded.languageRestartRequired());
        QCOMPARE(reloaded.theme(), "macchiato");
        QVERIFY(reloaded.selectLanguage("system"));
        QVERIFY(reloaded.selectTheme("original"));
        QCOMPARE(UiPreferences().language(), "system");
        QCOMPARE(UiPreferences().theme(), "original");
    }

    void cli_data()
    {
        QTest::addColumn<QString>("preference");
        QTest::addColumn<QString>("system");
        QTest::addColumn<QString>("usage");
        QTest::addColumn<QString>("invalidMode");
        QTest::newRow("english") << QString("en_US") << QString("ru_RU.UTF-8")
                                 << QString("Usage:") << QString("Unknown mode.");
        QTest::newRow("russian") << QString("ru_RU") << QString("C.UTF-8")
                                 << QString("Использование:") << QString("Неизвестный режим.");
        QTest::newRow("chinese") << QString("zh_CN") << QString("C.UTF-8")
                                 << QString("用法:") << QString("未知模式。");
        QTest::newRow("system-russian") << QString("system") << QString("ru_RU.UTF-8")
                                       << QString("Использование:") << QString("Неизвестный режим.");
        QTest::newRow("system-chinese") << QString("system") << QString("zh_CN.UTF-8")
                                       << QString("用法:") << QString("未知模式。");
        QTest::newRow("unsupported") << QString("system") << QString("fr_FR.UTF-8")
                                     << QString("Usage:") << QString("Unknown mode.");
    }

    void cli()
    {
        QFETCH(QString, preference);
        QFETCH(QString, system);
        QFETCH(QString, usage);
        QFETCH(QString, invalidMode);

        UiPreferences preferences;
        QVERIFY(preferences.selectLanguage(preference));
        QProcess help;
        runApp(help, {"--help"}, 0, system);
        const QString output = QString::fromUtf8(help.readAllStandardOutput());
        QVERIFY2(output.startsWith(usage), qPrintable(output));
        for (const QString &argument : QStringList{"--probe", "--set", "--restore", "--profile",
                                                  "--list-profiles", "--config", "--user", "--wait",
                                                  "--color", "--zone", "--brightness",
                                                  "--min-brightness", "--speed", "--version",
                                                  "--screenshot"})
            QVERIFY2(output.contains(argument), qPrintable(argument));
        QVERIFY(output.contains("off static breathing flash dflash cycle"));

        QProcess error;
        runApp(error, {"--set", "invalid-mode"}, 2, system);
        QVERIFY(QString::fromUtf8(error.readAllStandardOutput()).startsWith(invalidMode));
    }

    void readsLegacyProfiles()
    {
        const QByteArray data = QByteArrayLiteral(
            "version=1\nactiveProfile=Night\n\n"
            "[zone0]\nmode=breathing\ncolour=#1793d1\nmanaged=true\nname=IO\n\n"
            "[profile0]\nname=Night\n");
        QFile fixture(m_temp.filePath(QStringLiteral("legacy.ini")));
        QVERIFY(fixture.open(QIODevice::WriteOnly));
        QCOMPARE(fixture.write(data), data.size());
        fixture.close();

        UiPreferences preferences;
        QVERIFY(preferences.selectLanguage("ru_RU"));
        QVERIFY(preferences.selectTheme("macchiato"));

        QProcess profiles;
        runApp(profiles, {"--list-profiles", "--config", fixture.fileName()});
        QCOMPARE(profiles.readAllStandardOutput(), QByteArray("* Night\n"));
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        QCOMPARE(fixture.readAll(), data);
    }

    void screenshots()
    {
        UiPreferences preferences;
        for (const QString &language : QStringList{"en_US", "ru_RU", "zh_CN"}) {
            QVERIFY(preferences.selectLanguage(language));
            for (const QString &theme : QStringList{"original", "macchiato"}) {
                QVERIFY(preferences.selectTheme(theme));
                const QString path = m_temp.filePath(language + '-' + theme + ".png");
                QProcess capture;
                runApp(capture, {"--screenshot", path, "3"});
                const QImage image(path);
                QVERIFY(!image.isNull());
                const QColor expected(theme == "original" ? "#141619" : "#24273a");
                QCOMPARE(image.pixelColor(image.width() - 50, image.height() - 12), expected);
            }
        }
        QVERIFY(!QFile::exists(m_temp.filePath("GigabyteRGBController/zones.ini")));
    }

    void completedCatalogs()
    {
        QSet<QString> messages;
        const QRegularExpression placeholder(QStringLiteral("%(?:L?[1-9][0-9]?|n)"));
        auto placeholders = [&](const QString &text) {
            QStringList result;
            auto matches = placeholder.globalMatch(text);
            while (matches.hasNext())
                result << matches.next().captured();
            result.sort();
            return result;
        };

        for (const QString &language : QStringList{"en_US", "ru_RU", "zh_CN"}) {
            const QString path = QStringLiteral(GRC_CATALOG_DIR "/grc_") + language + ".ts";
            QFile file(path);
            QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(path));
            QXmlStreamReader xml(&file);
            QSet<QString> keys;
            QString context;
            QString source;
            while (!xml.atEnd()) {
                xml.readNext();
                if (!xml.isStartElement())
                    continue;

                if (xml.name() == u"name") {
                    context = xml.readElementText();
                } else if (xml.name() == u"source") {
                    source = xml.readElementText();
                    keys.insert(context + QLatin1Char('\n') + source);
                } else if (xml.name() == u"translation") {
                    QVERIFY2(!xml.attributes().hasAttribute(QStringLiteral("type")), qPrintable(source));
                    QStringList forms;
                    QString translation;
                    while (!xml.atEnd()) {
                        xml.readNext();
                        if (xml.isEndElement() && xml.name() == u"translation")
                            break;
                        if (xml.isStartElement() && xml.name() == u"numerusform")
                            forms << xml.readElementText();
                        else if (xml.isCharacters())
                            translation += xml.text();
                    }
                    if (forms.isEmpty())
                        forms << translation;
                    for (const QString &form : forms) {
                        QVERIFY2(!form.trimmed().isEmpty(), qPrintable(source));
                        QCOMPARE(placeholders(form), placeholders(source));
                    }
                }
            }
            QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
            QVERIFY(!keys.isEmpty());
            if (messages.isEmpty())
                messages = keys;
            else
                QCOMPARE(keys, messages);
        }
    }
};

QTEST_GUILESS_MAIN(UiTest)
#include "tst_ui.moc"
