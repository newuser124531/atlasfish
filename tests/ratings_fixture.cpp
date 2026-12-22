// Exercise the production row decoder with V1 records and counted string reads.
#include <cassert>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

using Rating = uint8_t;
using StringIndex = uint32_t;
using EpochDays = uint16_t;
struct Source
{
  std::vector<uint8_t> data;
  size_t offset = 0;
  size_t Size() const { return data.size() - offset; }
  uint8_t next() { return data.at(offset++); }
};
template <typename T> T ReadPrimitiveFromSource(Source & source)
{
  T value = 0;
  for (size_t i = 0; i < sizeof(T); ++i) value |= T(source.next()) << (8 * i);
  return value;
}
template <typename T> T ReadVarUint(Source & source)
{
  T value = 0;
  for (unsigned i = 0; ; i += 7)
  {
    auto b = source.next();
    value |= T(b & 127) << i;
    if (!(b & 128)) return value;
  }
}
struct Strings
{
  int calls = 0;
  std::string ExtractString(int, uint32_t i) { ++calls; return std::to_string(i); }
};
namespace internal { int ToDate(EpochDays days) { return days; } }
struct Review { Rating rating; std::string opinion, author; int date; };
@RATING_STATS@
std::vector<Review> decode(Source source, RatingStats * stats, Strings & m_stringsReader)
{
  std::vector<Review> reviews;
  int storage = 0;
  auto stringsSubReader = &storage;
  @DECODE_ROWS@
  return reviews;
}

struct FeatureID
{
  int map, index;
  bool operator<(FeatureID const & rhs) const {
    return map == rhs.map ? index < rhs.index : map < rhs.map;
  }
};
struct Loader
{
  std::mutex m_mutex;
  std::map<FeatureID, RatingStats> m_ratings;
  int reads = 0;
  bool Read(FeatureID const &, RatingStats * stats)
  {
    ++reads;
    *stats = {100, 1};
    return true;
  }
  RatingStats GetRatingStats(FeatureID const & featureId);
};
@GET_RATING_STATS@

int main()
{
  Source rows{{75, 129, 1, 2, 1, 0, 74, 3, 128, 1, 2, 1}};
  Strings strings;
  RatingStats stats;
  assert(decode(rows, &stats, strings).empty());
  assert(!strings.calls && stats.sum == 149 && stats.count == 2);
  assert(stats.Stars() < 4.0 && stats.Stars() > 3.97);
  auto full = decode(rows, nullptr, strings);
  assert(strings.calls == 4 && full.size() == 2);
  assert(full[0].opinion == "129" && full[1].author == "128" && full[1].date == 258);
  assert(RatingStats().Stars() == 0);
  assert((RatingStats{0, 1}.Stars() == 1));
  Loader loader;
  for (int i = 0; i < 100; ++i) assert(loader.GetRatingStats({1, 5}).Stars() == 5);
  assert(loader.reads == 1);
  loader.GetRatingStats({2, 5});
  assert(loader.reads == 2);
  for (int i = 0; i < 9000; ++i) loader.GetRatingStats({2, i});
  assert(loader.m_ratings.size() <= 8192);
}
