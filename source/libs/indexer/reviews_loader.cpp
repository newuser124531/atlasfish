// Modified by AtlasFish contributors (2026).
#include "indexer/reviews_loader.hpp"

#include "indexer/data_source.hpp"

#include "base/assert.hpp"

#include "defines.hpp"

namespace reviews
{
std::optional<FeatureReviews> Loader::GetReviews(FeatureID const & featureId)
{
  return Read(featureId, nullptr);
}

RatingStats Loader::GetRatingStats(FeatureID const & featureId)
{
  {
    std::lock_guard lock(m_mutex);
    if (auto const it = m_ratings.find(featureId); it != m_ratings.end())
      return it->second;
  }

  RatingStats stats;
  if (Read(featureId, &stats))
  {
    std::lock_guard lock(m_mutex);
    if (m_ratings.size() >= 8192) m_ratings.clear();
    m_ratings.emplace(featureId, stats);
  }
  return stats;
}

std::optional<FeatureReviews> Loader::Read(FeatureID const & featureId, RatingStats * stats)
{
  auto const handle = m_dataSource.GetMwmHandleById(featureId.m_mwmId);

  if (!handle.IsAlive())
    return {};

  auto const & value = *handle.GetValue();

  if (!value.m_cont.IsExist(REVIEWS_FILE_TAG))
    return {};

  EntryPtr entry;
  {
    std::lock_guard lock(m_mutex);
    if (auto const it = m_deserializers.find(featureId.m_mwmId); it != m_deserializers.end())
      entry = it->second;
    else
    {
      if (stats && m_deserializers.size() >= 16) m_deserializers.clear();
      entry = std::make_shared<Entry>();
      m_deserializers[featureId.m_mwmId] = entry;
    }
  }

  ASSERT(entry, ());

  auto const readerPtr = value.m_cont.GetReader(REVIEWS_FILE_TAG);

  std::lock_guard lock(entry->m_mutex);
  return entry->m_deserializer.Deserialize(*readerPtr.GetPtr(), featureId.m_index, stats);
}
}  // namespace reviews
