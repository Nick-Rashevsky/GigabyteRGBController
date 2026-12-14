#pragma once

#include <QLocale>
#include <QString>
#include <QTranslator>

namespace Localization {
QString preferencesPath();
QString languagePreference();
bool isLanguagePreference(const QString &preference);
QString resolveLanguage(const QString &preference, const QLocale &systemLocale);
}

class ApplicationTranslations
{
public:
    ApplicationTranslations();

private:
    QTranslator m_qtBase;
    QTranslator m_qtQuick;
    QTranslator m_app;
};
