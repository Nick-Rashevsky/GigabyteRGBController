#include "Localization.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QSettings>
#include <QStandardPaths>

QString Localization::preferencesPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/GigabyteRGBController/ui.ini");
}

QString Localization::languagePreference()
{
    QSettings settings(preferencesPath(), QSettings::IniFormat);
    const QString value = settings.value(QStringLiteral("language")).toString();
    return isLanguagePreference(value) ? value : QStringLiteral("system");
}

bool Localization::isLanguagePreference(const QString &preference)
{
    return preference == u"system" || preference == u"en_US" || preference == u"ru_RU"
           || preference == u"zh_CN";
}

QString Localization::resolveLanguage(const QString &preference, const QLocale &systemLocale)
{
    if (isLanguagePreference(preference) && preference != u"system")
        return preference;
    if (systemLocale.language() == QLocale::Russian)
        return QStringLiteral("ru_RU");
    if (systemLocale.language() == QLocale::Chinese
        && systemLocale.script() == QLocale::SimplifiedHanScript)
        return QStringLiteral("zh_CN");
    return QStringLiteral("en_US");
}

ApplicationTranslations::ApplicationTranslations()
{
    const QString language =
        Localization::resolveLanguage(Localization::languagePreference(), QLocale::system());
    // Qt supplies the strings of its own dialogs and controls.
    const QString qtLanguage = language == u"zh_CN" ? language : language.left(2);
    const QString qtPath = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (m_qtBase.load(QStringLiteral("qtbase_") + qtLanguage, qtPath))
        QCoreApplication::installTranslator(&m_qtBase);
    if (m_qtQuick.load(QStringLiteral("qtdeclarative_") + qtLanguage, qtPath))
        QCoreApplication::installTranslator(&m_qtQuick);

    if (m_app.load(QStringLiteral(":/i18n/grc_") + language))
        QCoreApplication::installTranslator(&m_app);
}
