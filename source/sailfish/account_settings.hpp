// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include <QSettings>
#include <QStandardPaths>
#include <initializer_list>

namespace sailfish
{
inline QSettings AccountSettings()
{
  // Sailjail grants write access to the app's subdirectory of XDG_CONFIG_HOME.
  return QSettings(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
                       + QStringLiteral("/accounts.conf"), QSettings::IniFormat);
}

inline void MigrateAccountSettings()
{
  auto current = AccountSettings();
  auto const marker = QStringLiteral("migration/defaultSettingsImported");
  if (current.value(marker, false).toBool())
    return;

  QSettings legacy;
  legacy.setFallbacksEnabled(false);
  // Copy only account state. Credentials are stored by Sailfish Secrets.
  for (auto const * name : {"osm/secretSlot", "osm/signedOut", "reviews/secretSlot",
                            "reviews/session", "reviews/linked", "reviews/forget"})
  {
    auto const key = QString::fromLatin1(name);
    if (!current.contains(key) && legacy.contains(key))
      current.setValue(key, legacy.value(key).toBool());
  }
  current.setValue(marker, true);
  current.sync();
  if (current.status() != QSettings::NoError)
    current.remove(marker);
}
}  // namespace sailfish
