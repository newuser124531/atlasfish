// Standalone, cancellable PCM player, using the phone's default PulseAudio sink.
#include <pulse/simple.h>
#include <pulse/error.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
uint16_t U16(unsigned char const * p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
uint32_t U32(unsigned char const * p) { return uint32_t(U16(p)) | (uint32_t(U16(p + 2)) << 16); }
}
int main(int argc, char ** argv)
{
  if (argc != 3) return 1;
  char * end = nullptr;
  long const volume = std::strtol(argv[2], &end, 10);
  if (!end || end == argv[2] || *end || volume < 0 || volume > 100) return 1;
  std::ifstream stream(argv[1], std::ios::binary | std::ios::ate);
  auto const size = stream.tellg();
  if (size < 44 || size > 4000000) return 2;
  std::vector<unsigned char> data(static_cast<size_t>(size));
  stream.seekg(0);
  if (!stream.read(reinterpret_cast<char *>(data.data()), size)) return 2;
  if (std::memcmp(data.data(), "RIFF", 4) || std::memcmp(data.data() + 8, "WAVE", 4)) return 2;
  uint32_t rate = 0, length = 0;
  unsigned char * pcm = nullptr;
  for (size_t i = 12; i + 8 <= data.size();)
  {
    uint32_t const n = U32(data.data() + i + 4);
    if (n > data.size() - i - 8) return 2;
    auto * chunk = data.data() + i + 8;
    if (!std::memcmp(data.data() + i, "fmt ", 4))
    {
      if (n < 16 || U16(chunk) != 1 || U16(chunk + 2) != 1 || U16(chunk + 14) != 16) return 2;
      rate = U32(chunk + 4);
    }
    if (!std::memcmp(data.data() + i, "data", 4)) { pcm = chunk; length = n; }
    i += 8 + n + (n & 1);
  }
  if (!pcm || !length || (length & 1) || rate < 8000 || rate > 48000) return 2;
  for (uint32_t i = 0; i < length; i += 2)
  {
    int sample = U16(pcm + i);
    if (sample >= 32768) sample -= 65536;
    uint16_t const scaled = static_cast<uint16_t>(sample * volume / 100);
    pcm[i] = scaled & 255;
    pcm[i + 1] = scaled >> 8;
  }
  pa_sample_spec spec{PA_SAMPLE_S16LE, rate, 1};
  int error = 0;
  pa_simple * player = pa_simple_new(nullptr, "AtlasFish", PA_STREAM_PLAYBACK, nullptr,
                                    "Navigation instructions", &spec, nullptr, nullptr, &error);
  if (!player) return 3;
  int result = pa_simple_write(player, pcm, length, &error);
  if (!result) result = pa_simple_drain(player, &error);
  pa_simple_free(player);
  return result < 0 ? 3 : 0;
}
