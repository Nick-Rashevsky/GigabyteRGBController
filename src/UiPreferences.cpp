#include "UiPreferences.h"

#include "Localization.h"

#include <QSettings>

UiPreferences::UiPreferences(QObject *parent)
    : QObject(parent)
    , m_language(Localization::languagePreference())
    , m_startupLanguage(Localization::resolveLanguage(m_language, QLocale::system()))
{
    const QSettings settings(Localization::preferencesPath(), QSettings::IniFormat);
    if (settings.value(QStringLiteral("theme")).toString() == u"macchiato")
        m_theme = QStringLiteral("macchiato");
}

bool UiPreferences::languageRestartRequired() const
{
    return Localization::resolveLanguage(m_language, QLocale::system()) != m_startupLanguage;
}

bool UiPreferences::selectLanguage(const QString &language)
{
    if (!Localization::isLanguagePreference(language))
        return false;
    if (m_language == language)
        return true;
    if (!save(QStringLiteral("language"), language))
        return false;

    m_language = language;
    emit languageChanged();
    return true;
}

bool UiPreferences::selectTheme(const QString &theme)
{
    if (theme != u"original" && theme != u"macchiato")
        return false;
    if (m_theme == theme)
        return true;
    if (!save(QStringLiteral("theme"), theme))
        return false;

    m_theme = theme;
    emit themeChanged();
    return true;
}

bool UiPreferences::save(const QString &key, const QString &value)
{
    QSettings settings(Localization::preferencesPath(), QSettings::IniFormat);
    settings.setValue(key, value);
    settings.sync();

    const bool saved = settings.status() == QSettings::NoError;
    const QString error = saved ? QString() : tr("Could not save interface preferences.");
    if (m_saveError != error) {
        m_saveError = error;
        emit saveErrorChanged();
    }
    return saved;
}
