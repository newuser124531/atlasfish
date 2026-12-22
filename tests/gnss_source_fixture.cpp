#include "sailfish/gnss_location_source.hpp"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusVirtualObject>
#include <QDateTime>
#include <QElapsedTimer>
#include <QThread>

#include <cassert>
#include <cmath>

namespace
{
QString const service = QStringLiteral("org.freedesktop.Geoclue.Providers.Hybris");
QString const path = QStringLiteral("/org/freedesktop/Geoclue/Providers/Hybris");
QString const position = QStringLiteral("org.freedesktop.Geoclue.Position");

void AppendFix(QDBusMessage & message, int fields)
{
  QDBusArgument accuracy;
  accuracy.beginStructure();
  accuracy << 6 << 9.0 << 12.0;
  accuracy.endStructure();
  message << fields << int(QDateTime::currentMSecsSinceEpoch() / 1000)
          << 1.25 << 2.5 << 3.75 << QVariant::fromValue(accuracy);
}

struct Provider final : QDBusVirtualObject
{
  int references = 0, reads = 0, interval = 0;
  QString introspect(QString const &) const override { return {}; }
  bool handleMessage(QDBusMessage const & msg, QDBusConnection const & bus) override
  {
    auto response = msg.createReply();
    if (msg.member() == "AddReference")
      ++references;
    else if (msg.member() == "RemoveReference")
      --references;
    else if (msg.member() == "SetOptions")
      interval = qdbus_cast<QVariantMap>(msg.arguments().first()).value("UpdateInterval").toInt();
    else if (msg.member() == "GetPosition")
    {
      assert(references == 1 && msg.interface() == position);
      // The reference succeeds but the receiver initially has no coordinates.
      AppendFix(response, ++reads == 1 ? 0 : 7);
    }
    else
      return false;
    return bus.send(response);
  }
};

template <typename Predicate> void WaitFor(Predicate ready)
{
  QElapsedTimer clock;
  clock.start();
  while (!ready() && clock.elapsed() < 5000)
  {
    QCoreApplication::processEvents();
    QThread::msleep(1);
  }
  assert(ready());
}
}  // namespace

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  auto bus = QDBusConnection::sessionBus();
  Provider provider;
  assert(bus.registerService(service));
  assert(bus.registerVirtualObject(path, &provider));
  int fixes = 0, fallbacks = 0;
  {
    sailfish::GnssLocationSource source;
    QObject::connect(&source, &sailfish::GnssLocationSource::positionUpdated, &app,
                     [&](location::GpsInfo const & info) {
      assert(info.m_source == location::EGeoClue2 && info.m_latitude == 1.25 && info.m_longitude == 2.5);
      assert(info.m_horizontalAccuracy == 9 && info.m_altitude == 3.75 && info.m_verticalAccuracy == 12);
      ++fixes;
    });
    QObject::connect(&source, &sailfish::GnssLocationSource::referenceUnavailable, &app, [&] { ++fallbacks; });
    assert(source.Start());
    WaitFor([&] { return provider.reads == 1; });
    assert(fixes == 0 && provider.interval == 1000);
    WaitFor([&] { return fixes == 1; });
    assert(fallbacks == 1 && provider.reads == 2 && provider.references == 1);
    auto signal = QDBusMessage::createSignal(path, position, "PositionChanged");
    AppendFix(signal, 7);
    assert(bus.send(signal));
    WaitFor([&] { return fixes == 2; });
    source.EnsureReference();
    source.EnsureReference();
    WaitFor([&] { return fixes == 3; });
    assert(provider.reads == 3 && provider.references == 1);
  }
  WaitFor([&] { return provider.references == 0; });
}
