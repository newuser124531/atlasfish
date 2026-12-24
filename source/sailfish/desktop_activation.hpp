#pragma once

#include <QDBusAbstractAdaptor>
#include <QStringList>
#include <QVariantMap>

namespace sailfish
{
class DBusInbox;

// Forward a browser return before constructing a second GUI application.
bool ForwardAccountCallback(int argc, char ** argv);

// Keep the D-Bus declarations in a Qt-only header for Sailfish's Qt 5.6 moc.
class DesktopActivation : public QDBusAbstractAdaptor
{
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Application")

public:
  explicit DesktopActivation(DBusInbox & inbox);

public slots:
  void Activate(QVariantMap const & platformData);
  void Open(QStringList const & uris, QVariantMap const & platformData);

private:
  DBusInbox & m_inbox;
};
}  // namespace sailfish
