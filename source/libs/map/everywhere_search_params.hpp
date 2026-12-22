// Modified by AtlasFish contributors (2026).
#pragma once

#include "map/search_product_info.hpp"

#include "search/result.hpp"

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace search
{
struct EverywhereSearchParams
{
  using OnResults = std::function<void(Results results, std::vector<ProductInfo> productInfo)>;

  std::string m_query;
  std::string m_inputLocale;
  std::optional<std::chrono::steady_clock::duration> m_timeout;
  bool m_isCategory = false;

  OnResults m_onResults;
  // Set only for a minimum rating. A cached score may exist without map ratings.
  std::function<bool(m2::PointD const &)> m_hasCachedRating = {};
  std::function<bool(Result &)> m_acceptResult = {};
};
}  // namespace search
