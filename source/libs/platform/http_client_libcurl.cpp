// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

// HttpClient on libcurl, for Sailfish OS: its app sandbox doesn't let apps run the curl binary that
// http_client_curl.cpp uses, and Harbour allows libcurl. It follows that implementation's behaviour.

#include "platform/http_client.hpp"
#include "platform/platform.hpp"

#include "coding/zlib.hpp"

#include "base/logging.hpp"
#include "base/macros.hpp"
#include "base/string_utils.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <curl/curl.h>

#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <cctype>
namespace atlasfish_http
{
using HeaderList = std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)>;
static HeaderList Identify(curl_slist const * original)
{
  HeaderList result(nullptr, &curl_slist_free_all);
  auto append = [&result](char const * value)
  {
    auto * next = curl_slist_append(result.get(), value);
    if (!next) throw std::bad_alloc();
    result.release(); result.reset(next);
  };
  for (auto const * item = original; item; item = item->next)
  {
    std::string name(item->data ? item->data : "");
    name = name.substr(0, name.find_first_of(":;"));
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (name != "user-agent" && name != "x-om-appversion" && item->data) append(item->data);
  }
  append("User-Agent: AtlasFish/1.0.10");
  append("X-OM-AppVersion: 1.0.10");
  return result;
}
}

namespace
{
using HeadersVector = std::vector<std::pair<std::string, std::string>>;

size_t AppendToString(char * data, size_t size, size_t count, void * userData)
{
  static_cast<std::string *>(userData)->append(data, size * count);
  return size * count;
}

size_t WriteToFile(char * data, size_t size, size_t count, void * userData)
{
  return std::fwrite(data, size, count, static_cast<FILE *>(userData)) * size;
}

// Keeps the header lines of the last response only: after redirects libcurl passes those of every response.
size_t AppendHeaderLine(char * data, size_t size, size_t count, void * userData)
{
  auto & headers = *static_cast<std::string *>(userData);
  std::string const line(data, size * count);
  if (line.rfind("HTTP/", 0) == 0)
    headers.clear();
  headers += line;
  return size * count;
}

std::string ReadFile(std::string const & path)
{
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

HeadersVector ParseHeaders(std::string const & raw)
{
  std::istringstream stream(raw);
  HeadersVector headers;
  std::string line;
  while (getline(stream, line))
  {
    auto const cr = line.rfind('\r');
    if (cr != std::string::npos)
      line.erase(cr);

    auto const delims = line.find(": ");
    if (delims != std::string::npos)
      headers.emplace_back(line.substr(0, delims), line.substr(delims + 2));
  }
  return headers;
}

std::string Decompress(std::string const & compressed, std::string const & encoding)
{
  std::string decompressed;
  if (encoding == "deflate")
  {
    coding::ZLib::Inflate inflate(coding::ZLib::Inflate::Format::ZLib);
    // As in http_client_curl.cpp: unconsumed data at the end is fine.
    UNUSED_VALUE(inflate(compressed, back_inserter(decompressed)));
  }
  else
  {
    LOG(LWARNING, ("Unsupported Content-Encoding:", encoding));
  }
  return decompressed;
}
}  // namespace

namespace platform
{
bool HttpClient::RunHttpRequest()
{
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> const curl(curl_easy_init(), &curl_easy_cleanup);
  if (!curl)
    return false;
  CURL * const handle = curl.get();

  curl_easy_setopt(handle, CURLOPT_URL, m_urlRequested.c_str());
  curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, static_cast<long>(m_timeoutSec * 1000));
  // Requests run on several threads.
  curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, m_followRedirects ? 1L : 0L);
  // libcurl sends none of its own, and e.g. the OpenStreetMap API asks apps to name themselves. A User-Agent
  // header of the request replaces it.
  std::string const userAgent = "AtlasFish/" + GetPlatform().Version() + " (Sailfish OS)";
  curl_easy_setopt(handle, CURLOPT_USERAGENT, userAgent.c_str());

  if (m_httpMethod == "HEAD")
    curl_easy_setopt(handle, CURLOPT_NOBODY, 1L);
  else if (m_httpMethod != "GET")
    curl_easy_setopt(handle, CURLOPT_CUSTOMREQUEST, m_httpMethod.c_str());

  std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> requestHeaders(nullptr, &curl_slist_free_all);
  for (auto const & [name, value] : m_headers)
    requestHeaders.reset(curl_slist_append(requestHeaders.release(), (name + ": " + value).c_str()));
  curl_easy_setopt(handle, CURLOPT_HTTPHEADER, requestHeaders.get());

  if (!m_cookies.empty())
    curl_easy_setopt(handle, CURLOPT_COOKIE, m_cookies.c_str());

  // The body to send, from memory or from a file.
  std::string const body = m_bodyData.empty() && !m_inputFile.empty() ? ReadFile(m_inputFile) : m_bodyData;
  if (!body.empty())
  {
    curl_easy_setopt(handle, CURLOPT_POSTFIELDS, body.data());
    curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
  }

  // The reply goes to the file given, if any, else into memory.
  std::string response;
  std::unique_ptr<FILE, decltype(&std::fclose)> outputFile(nullptr, &std::fclose);
  if (!m_outputFile.empty())
  {
    outputFile.reset(std::fopen(m_outputFile.c_str(), "wb"));
    if (!outputFile)
    {
      LOG(LERROR, ("Can't write", m_outputFile));
      return false;
    }
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, &WriteToFile);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, outputFile.get());
  }
  else
  {
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, &AppendToString);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &response);
  }

  std::string rawHeaders;
  curl_easy_setopt(handle, CURLOPT_HEADERFUNCTION, &AppendHeaderLine);
  curl_easy_setopt(handle, CURLOPT_HEADERDATA, &rawHeaders);

  LOG(LDEBUG, ("Requesting", m_httpMethod, m_urlRequested));
  auto const atlasfishHeaders = atlasfish_http::Identify(requestHeaders.get());
  if (curl_easy_setopt(handle, CURLOPT_HTTPHEADER, atlasfishHeaders.get()) != CURLE_OK ||
      curl_easy_setopt(handle, CURLOPT_USERAGENT, "AtlasFish/1.0.10") != CURLE_OK)
    throw std::runtime_error("Could not identify AtlasFish HTTP request");
  CURLcode const result = curl_easy_perform(handle);
  outputFile.reset();
  if (result != CURLE_OK)
  {
    LOG(LWARNING, ("Request to", m_urlRequested, "failed:", curl_easy_strerror(result)));
    return false;
  }

  long responseCode = 0;
  curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &responseCode);
  m_errorCode = static_cast<int>(responseCode);

  // The response headers replace the request ones.
  m_headers.clear();
  m_urlReceived.clear();
  auto const headers = ParseHeaders(rawHeaders);
  std::string serverCookies;
  for (auto const & [name, value] : headers)
  {
    if (strings::EqualNoCase(name, "Set-Cookie"))
    {
      serverCookies += value + ", ";
      continue;
    }
    // Without following, a redirect is reported by its target.
    if (!m_followRedirects && strings::EqualNoCase(name, "Location"))
      m_urlReceived = value;
    if (m_loadHeaders)
    {
      std::string key = name;
      strings::AsciiToLower(key);
      m_headers.emplace(key, value);
    }
  }
  m_headers.emplace("Set-Cookie", NormalizeServerCookies(std::move(serverCookies)));

  if (m_urlReceived.empty())
  {
    char * effectiveUrl = nullptr;
    curl_easy_getinfo(handle, CURLINFO_EFFECTIVE_URL, &effectiveUrl);
    m_urlReceived = effectiveUrl ? effectiveUrl : m_urlRequested;
    m_serverResponse = std::move(response);
  }

  for (auto const & [name, value] : headers)
  {
    if (strings::EqualNoCase(name, "content-encoding") && !strings::EqualNoCase(value, "identity"))
    {
      m_serverResponse = Decompress(m_serverResponse, value);
      break;
    }
  }
  return true;
}
}  // namespace platform
