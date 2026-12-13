// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "platform/localization.hpp"
#include "platform/atlasfish_language.hpp"

#include <array>

#include "platform/platform.hpp"
#include "platform/settings.hpp"
#include "platform/preferred_languages.hpp"

#include "base/logging.hpp"
#include "base/string_utils.hpp"

#include <algorithm>
#include <ctime>
#include <fstream>
#include <string>
#include <unordered_map>

namespace platform
{
namespace
{
using Strings = std::unordered_map<std::string, std::string>;

// Stops a ref cycle.
int constexpr kMaxRefDepth = 8;

// Translations in decreasing priority: selected locale, optional equivalent upstream locale, British English.
struct Entry
{
  std::array<std::string, 4> m_values;
  std::string m_ref;
};

// Twine values keep line breaks escaped as "\n".
std::string Unescape(std::string_view value)
{
  std::string result;
  result.reserve(value.size());
  for (size_t i = 0; i < value.size(); ++i)
  {
    if (value[i] == '\\' && i + 1 < value.size() && value[i + 1] == 'n')
    {
      result += '\n';
      ++i;
    }
    else
    {
      result += value[i];
    }
  }
  return result;
}

// Plural forms (lang:other) are skipped, they are not used through this API.
void ParseTwineFile(std::istream & in, std::vector<std::string> const & order,
                    std::unordered_map<std::string, Entry> & entries, bool appOwned)
{
  Entry * entry = nullptr;
  std::string line;
  while (std::getline(in, line))
  {
    std::string_view trimmed = line;
    strings::Trim(trimmed);
    if (trimmed.size() > 2 && trimmed.front() == '[' && trimmed.back() == ']')
    {
      // [[Section]] headers are not keys.
      entry = trimmed[1] == '[' ? nullptr : &entries[std::string(trimmed.substr(1, trimmed.size() - 2))];
      continue;
    }

    auto const eq = trimmed.find(" = ");
    if (!entry || eq == std::string_view::npos)
      continue;
    std::string_view const code = trimmed.substr(0, eq);
    std::string_view const value = trimmed.substr(eq + 3);
    if (code == "ref")
      entry->m_ref = value;
    else
      for (size_t i = 0; i < order.size(); ++i)
        if (code == order[i] || (appOwned && code == "en" && order[i] == "en-GB"))
        { entry->m_values[i] = value; break; }
  }
}

Strings LoadStrings(std::string const & lang)
{
  auto const order = cmf_locale::CatalogueOrder(lang);

  std::unordered_map<std::string, Entry> entries;
  for (char const * file : {"strings/types_strings.txt", "strings/strings.txt", "strings/atlasfish_strings.txt", "strings/voice_only_strings.txt"})
  {
    std::ifstream in(GetPlatform().ResourcesDir() + file);
    if (in)
      ParseTwineFile(in, order, entries, std::string_view(file) == "strings/atlasfish_strings.txt");
    else
      LOG(LWARNING, ("Can't open", file));
  }

  // A ref supplies the translations an entry lacks, so look for each priority along the ref chain
  // before falling back to the next one.
  Strings strings;
  for (auto const & [key, entry] : entries)
  {
    for (size_t value = 0; value < order.size(); ++value)
    {
      Entry const * e = &entry;
      for (int depth = 0; e && e->m_values[value].empty() && !e->m_ref.empty() && depth < kMaxRefDepth; ++depth)
      {
        auto const it = entries.find(e->m_ref);
        e = it != entries.end() ? &it->second : nullptr;
      }
      if (e && !e->m_values[value].empty())
      {
        strings.emplace(key, Unescape(e->m_values[value]));
        break;
      }
    }
  }
  LOG(LINFO, ("Loaded", strings.size(), "strings for", lang));
  return strings;
}

std::string GetString(std::string const & key)
{
  static Strings const strings = [] {
    std::string selected;
    settings::Get("AtlasFishInterfaceLanguage", selected);
    return LoadStrings(cmf_locale::Resolve(selected, languages::GetCurrentOrig(), languages::GetCurrentTwine()));
  }();
  auto const it = strings.find(key);
  return it != strings.end() ? it->second : key;
}
}  // namespace

std::string GetVoiceLocalizedString(std::string const & language, std::string const & key)
{
  auto const code = cmf_locale::Normalise(language);
  if (code.empty()) return {};
  static thread_local std::string cachedCode;
  static thread_local Strings cached;
  if (cachedCode != code) { cached = LoadStrings(code); cachedCode = code; }
  auto const it = cached.find(key);
  return it == cached.end() ? std::string{} : it->second;
}

std::string GetLocalizedTypeName(std::string const & type)
{
  // The key mapping of the iOS and Android string tables.
  auto key = "type." + type;
  std::replace(key.begin(), key.end(), '-', '.');
  std::replace(key.begin(), key.end(), ':', '_');
  return GetString(key);
}

std::string GetLocalizedBrandName(std::string const & brand)
{
  return brand;
}

std::string GetLocalizedString(std::string const & key)
{
  return GetString(key);
}

std::string GetCurrencySymbol(std::string const & currencyCode)
{
  return currencyCode;
}

std::string GetLocalizedMyPositionBookmarkName()
{
  std::time_t t = std::time(nullptr);
  char buf[100] = {0};
  (void)std::strftime(buf, sizeof(buf), "%Ec", std::localtime(&t));
  return buf;
}
}  // namespace platform
