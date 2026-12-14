#pragma once

#include <QObject>
#include <QString>

class UiPreferences : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)
    Q_PROPERTY(bool languageRestartRequired READ languageRestartRequired NOTIFY languageChanged)
    Q_PROPERTY(QString theme READ theme NOTIFY themeChanged)
    Q_PROPERTY(QString saveError READ saveError NOTIFY saveErrorChanged)

public:
    explicit UiPreferences(QObject *parent = nullptr);

    QString language() const { return m_language; }
    bool languageRestartRequired() const;
    QString theme() const { return m_theme; }
    QString saveError() const { return m_saveError; }

    Q_INVOKABLE bool selectLanguage(const QString &language);
    Q_INVOKABLE bool selectTheme(const QString &theme);

signals:
    void languageChanged();
    void themeChanged();
    void saveErrorChanged();

private:
    bool save(const QString &key, const QString &value);

    QString m_language;
    const QString m_startupLanguage;
    QString m_theme = QStringLiteral("original");
    QString m_saveError;
};
