#pragma once

#include <QString>

// User preferences stored in settings.ini next to the database.
namespace AppSettings {
inline bool darkMode = false;

void load(const QString& iniPath);
void save(const QString& iniPath);
}  // namespace AppSettings
