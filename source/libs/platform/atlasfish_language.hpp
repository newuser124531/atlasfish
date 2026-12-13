#pragma once
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace cmf_locale
{
struct Language { std::string_view code; std::string_view qt; };
inline constexpr std::array<Language, 47> kLanguages{{
    {"en", "en_GB"},
    {"ar", "ar"},
    {"eu", "eu_ES"},
    {"bn", "bn_BD"},
    {"bg", "bg_BG"},
    {"ca", "ca_ES"},
    {"zh-Hans", "zh_CN"},
    {"zh-Hant", "zh_TW"},
    {"zh-HK", "zh_HK"},
    {"yue", "zh_HK"},
    {"hr", "hr_HR"},
    {"cs", "cs_CZ"},
    {"da", "da_DK"},
    {"nl", "nl_NL"},
    {"et", "et_EE"},
    {"fi", "fi_FI"},
    {"fr", "fr_FR"},
    {"gl", "gl_ES"},
    {"de", "de_DE"},
    {"el", "el_GR"},
    {"he", "he_IL"},
    {"hi", "hi_IN"},
    {"hu", "hu_HU"},
    {"id", "id_ID"},
    {"it", "it_IT"},
    {"ja", "ja_JP"},
    {"ko", "ko_KR"},
    {"lv", "lv_LV"},
    {"lt", "lt_LT"},
    {"ms", "ms_MY"},
    {"nb", "nb_NO"},
    {"fa", "fa_IR"},
    {"pl", "pl_PL"},
    {"pt", "pt_PT"},
    {"ro", "ro_RO"},
    {"ru", "ru_RU"},
    {"sr", "sr_RS"},
    {"sk", "sk_SK"},
    {"sl", "sl_SI"},
    {"es", "es_ES"},
    {"sw", "sw_TZ"},
    {"sv", "sv_SE"},
    {"th", "th_TH"},
    {"tr", "tr_TR"},
    {"uk", "uk_UA"},
    {"ur", "ur_PK"},
    {"vi", "vi_VN"},
}};
inline bool Supported(std::string_view code)
{
  return std::any_of(kLanguages.begin(), kLanguages.end(), [code](Language const & l) { return l.code == code; });
}
inline std::string Normalise(std::string value)
{
  auto end = value.find_first_of(".@: ");
  if (end != std::string::npos) value.erase(end);
  for (auto & c : value)
  {
    if (c == '_') c = '-';
    else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  auto base = value.substr(0, value.find('-'));
  if (base == "en" || base == "c" || base == "posix") return "en";
  if (base == "pt") return "pt";
  if (base == "yue") return "yue";
  if (base == "zh")
  {
    if (value == "zh-hk" || value == "zh-mo" || value == "zh-hant-hk" || value == "zh-hant-mo") return "zh-HK";
    if (value == "zh-tw" || value == "zh-hant" || value.rfind("zh-hant-", 0) == 0) return "zh-Hant";
    return "zh-Hans";
  }
  if (base == "iw") base = "he";
  if (base == "in") base = "id";
  if (base == "no") base = "nb";
  return Supported(base) ? base : std::string{};
}
// Canonicalise saved English/Portuguese aliases without changing unrelated engine codes.
// Empty remains Follow system / Follow application language.
inline std::string CanonicalChoice(std::string const & value)
{
  auto const normal = Normalise(value);
  if (normal == "en" || normal == "pt") return normal;
  return value;
}
inline std::string Resolve(std::string const & selected, std::string const & original, std::string const & twine)
{
  auto const choice = CanonicalChoice(selected);
  if (Supported(choice)) return choice;
  auto code = Normalise(original);
  if (code.empty()) code = Normalise(twine);
  return code.empty() ? "en" : code;
}
inline std::string QtName(std::string_view code)
{
  for (auto const & l : kLanguages) if (l.code == code) return std::string(l.qt);
  return "en_GB";
}
// Regional identifiers below are upstream resource aliases, never application choice codes.
// Prefer inherited British spellings where the upstream provides an en-GB variant.
// Other upstream aliases fall back to the equivalent catalogue before British English.
inline std::vector<std::string> CatalogueOrder(std::string const & code)
{
  if (code == "en") return {"en-GB", "en"};
  std::vector<std::string> result{code};
  if (code == "pt") result.push_back("pt-PT");
  else if (code == "zh-HK" || code == "yue") result.push_back("zh-Hant");
  else if (code == "nb") result.push_back("no");
  else if (code == "he") result.push_back("iw");
  else if (code == "id") result.push_back("in");
  result.push_back("en-GB");
  result.push_back("en");
  return result;
}
} // namespace cmf_locale

namespace platform { std::string GetVoiceLocalizedString(std::string const & language, std::string const & key); }
