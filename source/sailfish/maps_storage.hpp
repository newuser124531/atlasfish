// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include <functional>

class Framework;

namespace sailfish
{
// Apply a move on the next start, before the app opens any of the downloaded files.
class MapsStorage : public QObject
{
  Q_OBJECT
  // Locations as {path, name, details, current}.
  Q_PROPERTY(QVariantList locations READ locations NOTIFY changed)
  Q_PROPERTY(QString currentName READ currentName NOTIFY changed)
  Q_PROPERTY(QString currentFolder READ currentFolder NOTIFY changed)
  // A move waits for the app to start again.
  Q_PROPERTY(bool movePending READ movePending NOTIFY changed)
  // The move at this start failed and the previous storage locations are still selected.
  Q_PROPERTY(bool moveFailed READ moveFailed CONSTANT)
  Q_PROPERTY(QString downloadedSize READ downloadedSize NOTIFY changed)

public:
  explicit MapsStorage(Framework & framework, QObject * parent = nullptr);

  static bool HasPendingMove();
  // Report the copied fraction and return the map engine's writable directory before it starts.
  static QString ApplyPendingMove(std::function<void(double)> const & onProgress);

  QVariantList locations() const;
  QString currentName() const;
  QString currentFolder() const;
  bool movePending() const { return m_movePending; }
  bool moveFailed() const { return s_moveFailed; }
  QString downloadedSize() const;

  // The move happens on the next start. False if it can't be saved.
  Q_INVOKABLE bool moveTo(QString const & path);
  Q_INVOKABLE bool moveToFolder(QString const & folder);
  // E.g. after a memory card was inserted.
  Q_INVOKABLE void refresh() { emit changed(); }

signals:
  void changed();

private:
  bool Schedule(QString const & path);
  Framework & m_framework;
  bool m_movePending = false;
  static bool s_moveFailed;
};
}  // namespace sailfish
