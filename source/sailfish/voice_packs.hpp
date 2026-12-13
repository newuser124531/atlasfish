#pragma once
#include <QObject>
#include <QStringList>
#include <QByteArray>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QTemporaryDir>
#include <memory>

namespace sailfish {
// All downloaded data stays inside app-private persistent storage. One transaction at a time.
class VoicePacks : public QObject {
  Q_OBJECT
public:
  explicit VoicePacks(QObject * parent=nullptr);
  ~VoicePacks() override;
  QVariantList Rows() const;
  QVariantMap Row(QString const & code) const;
  bool Available(QString const & code) const;
  bool Road(QString const & code) const;
  QStringList Args(QString const & code) const;
  QStringList ArgsFor(QVariantMap const & row, QString const & directory) const;
  QString Name(QString const & code) const;
  QString Sample(QString const & code) const;
  QString Notices(QString const & code) const;
  bool Busy() const {return m_phase!=Idle;}
  QString ActiveCode() const {return m_code;}
  double Progress() const {return m_progress;}
  QString Status() const {return m_status;}
  QString Error() const {return m_error;}
  void Install(QString const & code,bool allowMissingDigest);
  void Cancel();
  void Remove(QString const & code);
signals:
  void changed();
  void catalogueChanged();
  void installed(QString const & code);
private:
  enum Phase {Idle,Downloading,Probing};
  QString Root() const;
  QString Directory(QVariantMap const & row) const;
  bool Check(QVariantMap const & row, QString const & dir, bool receipt) const;
  void ReadOutput();
  void Finished(int code,QProcess::ExitStatus status);
  void NextProbe();
  void Complete();
  void Reset(QString const & error);
  QVariantList m_rows;
  QProcess m_process;
  QTimer m_timer;
  Phase m_phase=Idle;
  bool m_cancelled=false;
  double m_progress=0;
  QString m_code,m_status,m_error,m_archiveHash;
  QByteArray m_buffer;
  QVariantMap m_current;
  QVariantList m_probes;
  int m_probe=0;
  std::unique_ptr<QTemporaryDir> m_stage;
};
}
