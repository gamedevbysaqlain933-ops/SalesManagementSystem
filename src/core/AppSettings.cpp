#include "core/AppSettings.h"

#include "core/Money.h"

#include <QSettings>

void AppSettings::load(const QString& iniPath) {
    QSettings settings(iniPath, QSettings::IniFormat);
    Money::currencyIndex = settings.value(QStringLiteral("currency"), 0).toInt();
    darkMode = settings.value(QStringLiteral("darkMode"), false).toBool();
}

void AppSettings::save(const QString& iniPath) {
    QSettings settings(iniPath, QSettings::IniFormat);
    settings.setValue(QStringLiteral("currency"), Money::currencyIndex);
    settings.setValue(QStringLiteral("darkMode"), darkMode);
    settings.sync();
}
