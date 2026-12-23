#pragma once

#include "sailfish/install_paths.hpp"
#include "sailfish/voice_player_status.hpp"

#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include <memory>

namespace sailfish
{
// A separate process confines the neural runtime and prevents inference from blocking the UI.
// No network calls. A new utterance supersedes pending speech; a stop cancels both processes.
class NeuralVoice : public QObject
{
public:
  explicit NeuralVoice(QObject * parent) : QObject(parent) {}
  ~NeuralVoice() override { Stop(); }

  bool Available(QString const & code) const
  {
    return !code.isEmpty() && !m_failedCodes.contains(code) && QFileInfo(Engine()).isExecutable() && QFileInfo(Player()).isExecutable();
  }
  void Reset() { m_failedCodes.clear(); }
  void Stop()
  {
    ++m_generation;
    if (m_process)
    {
      auto * process = m_process;
      m_process = nullptr;
      // Cleanup is connected independently; do not block the map thread waiting for a child.
      process->kill();
      if (process->state() == QProcess::NotRunning) process->deleteLater();
    }
  }

  bool Speak(QStringList const & texts, int volume, QString const & code, QStringList const & modelArgs, std::function<void()> failed)
  {
    if (!Available(code) || texts.isEmpty() || modelArgs.isEmpty()) return false;
    if (volume == 0)
    {
      Stop();
      return true;
    }
    QString text = texts.join(QStringLiteral(". ")).simplified().left(480);
    if (text.isEmpty()) return true;
    // Treat text as one argument, never as options or a shell command.
    if (text.startsWith('-')) text.prepend(QStringLiteral(". "));
    Stop();
    auto const generation = m_generation;
    auto dir = std::make_shared<QTemporaryDir>();
    if (!dir->isValid()) { m_failedCodes.insert(code); return false; }
    QString const wav = dir->path() + QStringLiteral("/prompt.wav");
    auto * synth = NewProcess(dir);
    m_process = synth;
    auto const fail = [this, generation, failed, code]
    {
      if (generation != m_generation) return;
      m_failedCodes.insert(code);
      Stop();
      failed();
    };
    connect(synth, static_cast<void (QProcess::*)(QProcess::ProcessError)>(&QProcess::error), this,
            [fail](QProcess::ProcessError) { fail(); });
    connect(synth, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished), this,
            [this, generation, dir, wav, volume, fail](int code, QProcess::ExitStatus status)
    {
      if (generation != m_generation) return;
      m_process = nullptr;
      if (status != QProcess::NormalExit || code != 0 || QFileInfo(wav).size() < 44 || QFileInfo(wav).size() > 4000000)
      { fail(); return; }
      auto * audio = NewProcess(dir);
      m_process = audio;
      connect(audio, static_cast<void (QProcess::*)(QProcess::ProcessError)>(&QProcess::error), this,
              [fail](QProcess::ProcessError) { fail(); });
      connect(audio, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished), this,
              [this, generation, fail](int code, QProcess::ExitStatus status)
      {
        if (generation != m_generation) return;
        m_process = nullptr;
        // Audio focus can be unavailable during a call. Keep the voice selected
        // and try again on the next prompt.
        if (status == QProcess::NormalExit && code == static_cast<int>(VoicePlayerStatus::AudioUnavailable))
        {
          qWarning("AtlasFish navigation audio unavailable for this prompt");
          return;
        }
        if (code || status != QProcess::NormalExit) fail();
      });
      audio->start(Player(), QStringList{wav, QString::number(volume)});
      QTimer::singleShot(30000, this, [this, generation, audio]
      {
        if (generation == m_generation && m_process == audio)
        {
          qWarning("AtlasFish navigation audio timed out");
          Stop();
        }
      });
    });
    QStringList args{QStringLiteral("--num-threads=2")};
    args += modelArgs;
    args << QStringLiteral("--output-filename=") + wav << text;
    synth->start(Engine(), args);
    // Neural models differ in initialisation time on ARM64. Keep cancellation immediate.
    QTimer::singleShot(15000, this, [this, generation, synth, fail]
    { if (generation == m_generation && m_process == synth) fail(); });
    return true;
  }

private:
  static QString Engine() { return QStringLiteral(ATLASFISH_VOICE_EXEC_DIR "/atlasfish-neural-tts"); }
  static QString Player() { return QStringLiteral(ATLASFISH_VOICE_EXEC_DIR "/atlasfish-voice-player"); }
  QProcess * NewProcess(std::shared_ptr<QTemporaryDir> const & dir)
  {
    auto * process = new QProcess(this);
    process->setStandardOutputFile(QStringLiteral("/dev/null"));
    process->setStandardErrorFile(QStringLiteral("/dev/null"));
    // Keep the private WAV directory alive until both synthesis and playback have ended.
    connect(process, &QObject::destroyed, this, [dir] {});
    connect(process, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            process, &QObject::deleteLater);
    connect(process, static_cast<void (QProcess::*)(QProcess::ProcessError)>(&QProcess::error), process,
            [process](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) process->deleteLater(); });
    return process;
  }
  QProcess * m_process = nullptr;
  unsigned long long m_generation = 0;
  QSet<QString> m_failedCodes;
};
}  // namespace sailfish
