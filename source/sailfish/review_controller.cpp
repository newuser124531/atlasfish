#include "sailfish/review_controller.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>
#include <QVector>
#include <cmath>

namespace sailfish
{
using namespace review;
namespace
{
qint64 now() { return QDateTime::currentMSecsSinceEpoch() / 1000; }
QByteArray json(QVariantMap const & fields)
{
  return QJsonDocument(QJsonObject::fromVariantMap(fields)).toJson(QJsonDocument::Compact);
}
QString const kSaved = "reviews/session";
QString const kAuto = "reviews/automatic";
QVariantMap findOwn(QVariantList const & rows, QString const & did, QString const & sub)
{
  if (!did.isEmpty())
    for (auto const & row : rows)
    {
      auto r = row.toMap();
      if (r.value("did") == did && matches(parse(sub), parse(r.value("subject").toString()))) return r;
    }
  return {};
}
}
struct ReviewController::Fetch
{
  QString sub, did;
  QVariantMap versions, draft;
  bool deleting = false;
  int offset = 0, limit = 50;
  quint64 generation = 0;
};

ReviewController::ReviewController(Services * services, QString const & dir)
  : m_services(services), m_store(dir), m_index(m_store.ratings())
{
  services->setParent(this);
  setObjectName("atlasfishReviews");
  m_clock.start();
  m_auto = QSettings().value(kAuto, true).toBool();
  m_saved = QSettings().value(kSaved, false).toBool();
  m_online = services->online();
  services->networkChanged = [this] { updateNetwork(); };
  m_networkCheck.setInterval(15000);
  connect(&m_networkCheck, &QTimer::timeout, this, &ReviewController::updateNetwork);
  m_refreshTimer.setSingleShot(true);
  connect(&m_refreshTimer, &QTimer::timeout, this, [this] {
    if (m_clock.elapsed() >= m_nextAuto && !m_loading) refresh();
  });
  m_loginDeadline.setSingleShot(true);
  connect(&m_loginDeadline, &QTimer::timeout, this, &ReviewController::cancel);
}
ReviewController * ReviewController::instance()
{
  return QCoreApplication::instance()->findChild<ReviewController *>("atlasfishReviews");
}
void ReviewController::status(QString const & key)
{
  m_message = key;
  emit changed();
}
void ReviewController::fail(QString const & key)
{
  m_busy = m_loading = false;
  status(key);
}
// Invalidate the job before aborting. Qt can emit finished() synchronously.
// User-initiated writes and account actions are never replayed on reconnection.
void ReviewController::cancelRead()
{
  ++m_generation;
  m_refreshTimer.stop();
  if (!m_loading) return;
  m_loading = false;
  m_services->cancelRead();
}
void ReviewController::updateNetwork()
{
  bool const online = m_services->online();
  if (online == m_online) return;
  m_online = online;
  if (!online)
  {
    cancelRead();
    m_live = false;
  }
  scheduleRefresh();
  emit changed();
}
void ReviewController::scheduleRefresh()
{
  m_refreshTimer.stop();
  m_networkCheck.stop();
  if (!m_auto || m_subject.isEmpty()) return;
  if (!m_online)
  {
    // Local checks only, also covering devices with no connectivity change signals.
    m_networkCheck.start();
    return;
  }
  if (!Store::fresh(m_store.snapshot(m_subject), now()))
    m_refreshTimer.start(static_cast<int>(qMax<qint64>(350, m_nextAuto - m_clock.elapsed())));
}
void ReviewController::setAutomatic(bool enabled)
{
  if (m_busy) return;
  QSettings().setValue(kAuto, enabled);
  if (enabled == m_auto) return;
  cancelRead();
  m_auto = enabled;
  m_live = false;
  if (!enabled) cancel();
  m_online = m_services->online();
  scheduleRefresh();
  status({});
}
void ReviewController::present()
{
  auto cache = m_store.snapshot(m_subject);
  m_updated = cache.value("time").toDouble();
  m_rows = cache.isEmpty() ? m_offline : cache.value("rows").toList();
  m_stars = summary(m_rows).stars;
}
void ReviewController::select(QString const & sub, QString const & name, QVariantList const & offline)
{
  bool different = sub != m_subject;
  if (different)
  {
    cancelRead();
    m_live = false;
    m_online = m_services->online();
    if (!m_busy) m_message.clear();
  }
  m_subject = sub;
  m_title = name;
  m_offline = offline;
  present();
  emit changed();
  if (different) scheduleRefresh();
}
void ReviewController::indexChanged()
{
  auto const ratings = m_store.ratings();
  if (ratings == m_index) return;
  m_index = ratings;
  emit ratingsChanged();
}
void ReviewController::clearCache()
{
  if (m_busy) return;
  cancelRead();
  m_live = false;
  if (!m_store.clear()) return status("disk_error");
  m_published.clear();
  present();
  indexChanged();
  status("rv_cleared");
}

void ReviewController::login()
{
  if (m_busy || waiting() || !m_did.isEmpty()) return;
  if (!m_auto) return status("rv_enable");
  if (!m_online) return;
  // A late background refresh must not clear the busy flag during sign-in.
  cancelRead();
  if (m_saved)
  {
    m_busy = true;
    status({});
    m_services->secret(SecretOp::Read, {}, [this](bool ok, QByteArray const & data) {
      auto const saved = QJsonDocument::fromJson(data).object();
      if (!ok || !identity(saved.value("did").toString())) return fail("rv_unlock");
      authenticate(saved.value("token").toString(), saved.value("did").toString(), true);
    });
    return;
  }
  QFile file("/dev/urandom");
  if (!file.open(QIODevice::ReadOnly)) return status("rv_failed");
  auto bytes = file.read(32);
  if (bytes.size() != 32) return status("rv_failed");
  m_state = QString::fromLatin1(bytes.toHex());
  if (!m_services->launch(m_state))
  {
    m_state.clear();
    return status("rv_registration");
  }
  m_loginDeadline.start(300000);
  status({});
}
void ReviewController::cancel()
{
  m_state.clear();
  m_loginDeadline.stop();
  emit changed();
}
void ReviewController::callback(QString const & link)
{
  QUrl url(link, QUrl::StrictMode);
  if (!waiting() || link.size() > 8192 || !url.isValid() || url.scheme() != "atlasfish" ||
      url.authority() != "oauth2" || url.path() != "/mangrove/callback" || url.hasQuery()) return;
  QUrlQuery q(url.fragment(QUrl::FullyEncoded));
  auto single = [&q](QString const & name) {
    auto const values = q.allQueryItemValues(name, QUrl::FullyDecoded);
    return values.size() == 1 ? values.first() : QString();
  };
  if (single("state") != m_state) return;
  m_state.clear();
  m_loginDeadline.stop();
  if (q.hasQueryItem("error")) return fail("rv_failed");
  authenticate(single("session_token"), single("did"), false);
}
void ReviewController::authenticate(QString const & token, QString const & expected, bool restoring)
{
  if (!m_online) return fail("rv_failed");
  if (token.isEmpty() || token.size() > 4096 || !identity(expected)) return fail("rv_failed");
  m_busy = true;
  status({});
  m_services->request(Call::Account, json({{"session_token",token}}),
    [this, token, expected, restoring](int code, QByteArray const & data) {
      if (code == 401) { m_reauthenticate = true; return expire(); }
      auto account = QJsonDocument::fromJson(data).object();
      if (code != 200 || account.value("did").toString() != expected) return fail("rv_failed");
      auto name = account.value("account_name").toString();
      auto ready = [this, token, expected, name](bool ok, QByteArray const &) {
        if (!ok) return fail("rv_unlock");
        m_saved = true;
        QSettings().setValue(kSaved, true);
        m_token = token;
        m_did = expected;
        m_account = name.isEmpty() ? expected : name;
        m_busy = false;
        status({});
      };
      if (restoring) ready(true, {});
      else m_services->secret(SecretOp::Store, json({{"token",token},{"did",expected}}), ready);
    });
}
void ReviewController::expire()
{
  m_busy = true;
  m_token.clear();
  m_account.clear();
  m_did.clear();
  m_published.clear();
  emit changed();
  bool const expired = m_reauthenticate;
  m_reauthenticate = false;
  m_services->secret(SecretOp::Remove, {}, [this, expired](bool ok, QByteArray const &) {
    m_saved = !ok;
    QSettings().setValue(kSaved, m_saved);
    fail(!ok ? "rv_unlock" : expired ? "rv_login" : "");
  });
}
void ReviewController::logout()
{
  if (m_busy) return;
  cancelRead();
  cancel();
  if (m_auto && m_online && !m_token.isEmpty())
    m_services->request(Call::Revoke, json({{"session_token",m_token}}), [](int, QByteArray const &){});
  expire();
}

QVariantMap ReviewController::own(QString const & sub) const
{
  auto row = findOwn(m_store.snapshot(sub).value("rows").toList(), m_did, sub);
  if (row.isEmpty()) row = findOwn(m_published, m_did, sub);
  return row;
}
bool ReviewController::known(QString const & sub) const
{
  if (!parse(sub).valid()) return false;
  if (sub == m_subject || !m_store.draft(sub).isEmpty()) return true;
  for (auto const & row : m_published)
    if (row.toMap().value("subject") == sub) return true;
  return false;
}
QVariantMap ReviewController::editor(QString const & sub) const
{
  if (!known(sub)) return {};
  auto result = m_store.draft(sub);
  if (result.isEmpty()) result = own(sub);
  result["subject"] = sub;
  result["name"] = parse(sub).name;
  return result;
}
bool ReviewController::save(QString const & sub, double stars, QString const & text, QString const & name)
{
  if (!known(sub) || !std::isfinite(stars) || stars < 0 || stars > 5 ||
      name.toUcs4().size() > 50 || text.toUcs4().size() > 1000) return false;
  auto row = editor(sub);
  if (!row.value("did").toString().isEmpty() && !m_did.isEmpty() && row.value("did") != m_did)
  {
    status("rv_other");
    return false;
  }
  if (row.value("did").toString().isEmpty()) row["did"] = m_did;
  row["time"] = now();
  row["stars"] = stars;
  row["opinion"] = text;
  row["author"] = name;
  if (!m_store.save(row)) { status("disk_error"); return false; }
  emit changed();
  return true;
}
void ReviewController::discard(QString const & sub)
{
  if (!m_busy) status(m_store.discard(sub) ? QString() : QString("disk_error"));
}
void ReviewController::locate(QString const & sub)
{
  Place p = parse(sub);
  if (known(sub) && std::abs(p.lat) < 85.1) emit mapRequested(p.lat, p.lon);
}
void ReviewController::publish(QString const & sub)
{
  if (m_busy || waiting()) return;
  auto draft = m_store.draft(sub);
  if (draft.isEmpty() || draft.value("stars").toDouble() < 1) return status("rv_stars");
  if (!m_auto) return status("rv_enable");
  if (!m_online) return;
  if (m_did.isEmpty()) return login(); // Never publish as a side effect of a callback.
  if (!draft.value("did").toString().isEmpty() && draft.value("did") != m_did) return status("rv_other");
  if (draft.value("did").toString().isEmpty())
  {
    draft["did"] = m_did;
    if (!m_store.save(draft)) return status("disk_error");
  }
  beginRead(sub, {}, draft);
}
void ReviewController::remove(QString const & sub, QString const & root)
{
  auto row = own(sub);
  if (m_busy || waiting() || !known(sub) || !signature(root) || row.value("root") != root) return;
  beginRead(sub, {}, row, true);
}
void ReviewController::refresh()
{
  if (m_auto && m_online && !m_loading && !m_busy && !waiting() && !m_subject.isEmpty()) beginRead(m_subject, {});
}
void ReviewController::refreshMine()
{
  if (m_auto && !m_busy && !waiting() && !m_did.isEmpty()) beginRead({}, m_did);
}

void ReviewController::beginRead(QString const & sub, QString const & did, QVariantMap const & draft, bool deleting)
{
  if (!m_auto) return status("rv_enable");
  if (!m_online) return;
  if (m_clock.elapsed() < m_nextAuto) return status("rv_failed");
  cancelRead();
  auto job = std::make_shared<Fetch>();
  job->sub = sub;
  job->did = did;
  job->draft = draft;
  job->deleting = deleting;
  job->generation = ++m_generation;
  m_busy = !draft.isEmpty() || !did.isEmpty();
  m_loading = !m_busy;
  status({});
  page(job);
}
void ReviewController::page(std::shared_ptr<Fetch> const & job)
{
  bool const passive = job->did.isEmpty() && job->draft.isEmpty();
  if (passive && job->generation != m_generation) return;
  if (!m_online) return fail(passive ? "" : "rv_failed");
  auto delay = m_nextRequest - m_clock.elapsed();
  if (delay > 0)
  {
    QTimer::singleShot(static_cast<int>(delay), this, [this, job] { page(job); });
    return;
  }
  m_nextRequest = m_clock.elapsed() + 350;
  auto data = job->did.isEmpty() ? "sub=" + QUrl::toPercentEncoding(job->sub)
                                : "scheme=geo&did=" + QUrl::toPercentEncoding(job->did);
  data += "&latest_edits_only=true&limit=" + QByteArray::number(job->limit) +
          "&offset=" + QByteArray::number(job->offset);
  m_services->request(Call::Reviews, data, [this, job, passive](int code, QByteArray const & bytes) {
    if (passive && job->generation != m_generation) return;
    if (passive && !code)
    {
      // A link may have no Internet access. Retain local data and back off.
      m_live = false;
      m_loading = false;
      updateNetwork();
      if (m_online) m_refreshTimer.start(60000);
      return status({});
    }
    if (code == 429) m_nextAuto = m_clock.elapsed() + 60000;
    if (code == 413 && job->limit > 5) { job->limit /= 2; return page(job); }
    int count = 0;
    if (code != 200 || !appendPage(bytes, job->sub, job->did, job->versions, count)
        || count > job->limit || job->offset + count > 5000) return fail("rv_failed");
    job->offset += count;
    if (count == job->limit) return page(job);
    auto rows = newest(job->versions);
    if (!job->sub.isEmpty() && m_store.awaiting(job->sub, rows, now()))
      return fail("rv_failed"); // Retain acknowledged data until the read endpoint catches up.
    if (!job->draft.isEmpty()) return write(job, rows);
    if (!job->did.isEmpty()) m_published = m_store.reconcile(job->did, rows, now());
    else
    {
      if (!m_store.replace(job->sub, rows, now())) return fail("disk_error");
      m_live = m_online;
      present();
      indexChanged();
    }
    fail({});
  });
}

// Always check the complete server snapshot first. This also covers a lost POST response.
void ReviewController::write(std::shared_ptr<Fetch> const & job, QVariantList const & rows)
{
  if (!m_online) return fail("rv_failed");
  auto const existing = findOwn(rows, m_did, job->sub);
  auto const root = existing.value("root").toString();
  auto const previous = job->draft.value("root").toString();
  if (job->draft.value("did") != m_did || m_did.isEmpty()) return fail("rv_other");
  if (previous != root || (!root.isEmpty() && existing.value("signature") != job->draft.value("signature")))
  {
    // No implicit replacement. Let the user inspect the existing review before retrying.
    if (!m_store.replace(job->sub, rows, now())) return fail("disk_error");
    if (job->sub == m_subject) present();
    indexChanged();
    if (!job->deleting && m_store.draft(job->sub) == job->draft)
    {
      auto copy = job->draft;
      copy["root"] = root;
      copy["signature"] = existing.value("signature").toString();
      if (!m_store.save(copy)) return fail("disk_error");
    }
    return fail("rv_existing");
  }
  QVariantMap payload;
  payload["sub"] = root.isEmpty() ? job->sub : "urn:maresi:" + root;
  if (!root.isEmpty()) payload["action"] = job->deleting ? "delete" : "edit";
  if (!job->deleting)
  {
    if (m_store.draft(job->sub) != job->draft) return fail("rv_existing");
    payload["rating"] = qRound((job->draft.value("stars").toDouble() - 1) * 25);
    auto text = job->draft.value("opinion").toString();
    if (!text.isEmpty()) payload["opinion"] = text;
    QVariantMap meta;
    auto name = job->draft.value("author").toString();
    if (!name.isEmpty()) meta["nickname"] = name;
    auto license = existing.value("license").toString();
    if (!license.isEmpty()) meta["license"] = license;
    if (!meta.isEmpty()) payload["metadata"] = meta;
  }
  m_services->request(Call::Sign, json({{"session_token",m_token},{"review",payload}}),
    [this, job, rows, root](int code, QByteArray const & data) {
      if (code == 401) { m_reauthenticate = true; return expire(); }
      auto result = QJsonDocument::fromJson(data).object();
      auto jwt = result.value("jwt").toString().toLatin1();
      auto sig = result.value("signature").toString();
      if (code != 200 || result.value("did").toString() != m_did || !signature(sig) ||
          jwt.count('.') != 2 || !jwt.endsWith("." + sig.toLatin1())) return fail("rv_failed");
      if (!m_online) return fail("rv_failed");
      m_services->request(Call::Submit, jwt, [this, job, rows, root, sig](int statusCode, QByteArray const &) {
        if (statusCode != 200) return fail("rv_failed");
        auto row = job->draft;
        row["time"] = now();
        row["signature"] = sig;
        row["root"] = root.isEmpty() ? sig : root;
        if (row.value("license").toString().isEmpty()) row["license"] = "CC-BY-4.0";
        finish(job, rows, row);
      });
    });
}

void ReviewController::finish(std::shared_ptr<Fetch> const & job, QVariantList const & rows, QVariantMap const & row)
{
  auto update = [&](QVariantList list) {
    for (auto it = list.begin(); it != list.end();)
      if (it->toMap().value("root") == row.value("root")) it = list.erase(it);
      else ++it;
    if (!job->deleting) list.prepend(row);
    return list;
  };
  auto fresh = update(rows);
  auto confirmation = row;
  confirmation["removed"] = job->deleting;
  auto const saved = m_store.replace(job->sub, fresh, now(), confirmation);
  m_published = update(m_published);
  bool cleared = true;
  if (!job->deleting && m_store.draft(job->sub) == job->draft)
    cleared = saved && m_store.discard(job->sub);
  if (job->sub == m_subject)
  {
    m_live = m_online && saved;
    m_rows = fresh;
    m_updated = now();
    m_stars = summary(fresh).stars;
  }
  indexChanged();
  fail(!saved || !cleared ? "disk_error" : job->deleting ? "rv_deleted" : "rv_published");
  if (!job->deleting && cleared && m_store.draft(job->sub).isEmpty()) emit submitted(job->sub);
}
}
