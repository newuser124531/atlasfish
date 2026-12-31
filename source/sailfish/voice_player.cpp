// Standalone PCM player. The child owns the audio resource for one prompt.
#include "voice_player_status.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <policy/audio-resource.h>
#include <policy/resource-set.h>
#include <pulse/simple.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

namespace {
char constexpr kStreamName[] = "Navigation instructions";
int constexpr kAudioUnavailable = static_cast<int>(VoicePlayerStatus::AudioUnavailable);
int constexpr kInvalidRecording = static_cast<int>(VoicePlayerStatus::InvalidRecording);

uint16_t U16(unsigned char const * p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
uint32_t U32(unsigned char const * p) { return uint32_t(U16(p)) | (uint32_t(U16(p + 2)) << 16); }

bool AcquireAudio(ResourcePolicy::ResourceSet & policy)
{
  // Match just this child's PulseAudio stream. The existing Sailjail Audio
  // permission grants access to the Sailfish resource manager.
  auto * audio = new ResourcePolicy::AudioResource(QStringLiteral("navigator"));
  audio->setProcessID(static_cast<quint32>(QCoreApplication::applicationPid()));
  audio->setStreamTag(QStringLiteral("media.name"), QString::fromLatin1(kStreamName));
  policy.addResourceObject(audio);

  QEventLoop wait;
  QTimer timeout;
  timeout.setSingleShot(true);
  bool completed = false;
  auto const finish = [&]
  {
    completed = true;
    wait.quit();
  };
  QObject::connect(&timeout, &QTimer::timeout, &wait, finish);
  QObject::connect(&policy, &ResourcePolicy::ResourceSet::resourcesGranted, &wait, finish);
  QObject::connect(&policy, &ResourcePolicy::ResourceSet::resourcesDenied, &wait, finish);
  QObject::connect(&policy, &ResourcePolicy::ResourceSet::errorCallback, &wait, finish);
  timeout.start(2000);
  if (!policy.acquire())
    return false;
  if (!completed)
    wait.exec();
  return audio->isGranted();
}
}
int main(int argc, char ** argv)
{
  int constexpr kInvalidArguments = static_cast<int>(VoicePlayerStatus::InvalidArguments);
  if (argc != 3) return kInvalidArguments;
  char * end = nullptr;
  long const volume = std::strtol(argv[2], &end, 10);
  if (!end || end == argv[2] || *end || volume < 0 || volume > 100) return kInvalidArguments;
  if (volume == 0) return 0;
  std::ifstream stream(argv[1], std::ios::binary | std::ios::ate);
  auto const size = stream.tellg();
  if (size < 44 || size > 4000000) return kInvalidRecording;
  std::vector<unsigned char> data(static_cast<size_t>(size));
  stream.seekg(0);
  if (!stream.read(reinterpret_cast<char *>(data.data()), size)) return kInvalidRecording;
  if (std::memcmp(data.data(), "RIFF", 4) || std::memcmp(data.data() + 8, "WAVE", 4))
    return kInvalidRecording;
  uint32_t rate = 0, length = 0;
  unsigned char * pcm = nullptr;
  for (size_t i = 12; i + 8 <= data.size();)
  {
    uint32_t const n = U32(data.data() + i + 4);
    if (n > data.size() - i - 8) return kInvalidRecording;
    auto * chunk = data.data() + i + 8;
    if (!std::memcmp(data.data() + i, "fmt ", 4))
    {
      if (n < 16 || U16(chunk) != 1 || U16(chunk + 2) != 1 || U16(chunk + 14) != 16)
        return kInvalidRecording;
      rate = U32(chunk + 4);
    }
    if (!std::memcmp(data.data() + i, "data", 4)) { pcm = chunk; length = n; }
    i += 8 + n + (n & 1);
  }
  if (!pcm || !length || (length & 1) || rate < 8000 || rate > 48000) return kInvalidRecording;
  for (uint32_t i = 0; i < length; i += 2)
  {
    int sample = U16(pcm + i);
    if (sample >= 32768) sample -= 65536;
    uint16_t const scaled = static_cast<uint16_t>(sample * volume / 100);
    pcm[i] = scaled & 255;
    pcm[i + 1] = scaled >> 8;
  }
  QCoreApplication app(argc, argv);
  ResourcePolicy::ResourceSet policy(QStringLiteral("navigator"), nullptr, true, true);
  if (!AcquireAudio(policy))
    return kAudioUnavailable;

  pa_sample_spec const spec{PA_SAMPLE_S16LE, rate, 1};
  int error = 0;
  pa_simple * player = pa_simple_new(nullptr, "Newuser Atlas", PA_STREAM_PLAYBACK, nullptr,
                                    kStreamName, &spec, nullptr, nullptr, &error);
  if (!player) return kAudioUnavailable;
  int result = pa_simple_write(player, pcm, length, &error);
  if (!result) result = pa_simple_drain(player, &error);
  pa_simple_free(player);
  policy.release();
  return result < 0 ? kAudioUnavailable : 0;
}
