#pragma once
// Archive extraction uses an explicit allowlist and never extracts executable or link entries.
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
namespace cmf_voice
{
namespace fs = std::filesystem;
inline constexpr unsigned long long kMaxPack = 512ull * 1024 * 1024;
inline bool SafeName(std::string const & name)
{
  if (name.empty() || name.size()>240 || name=="." || name=="..") return false;
  return std::all_of(name.begin(), name.end(), [](unsigned char c) {
    return (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-' || c=='_' || c=='.';
  });
}
inline bool Notice(std::string name)
{
  std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
  for (auto prefix : {"license","licence","notice","copying","model_card","readme","credits","attribution"})
    if (name.rfind(prefix,0)==0) return true;
  return false;
}
inline void Extract(fs::path const & input, fs::path const & target, std::string const & pack,
                    std::set<std::string> const & required)
{
  if (!SafeName(pack) || required.empty() || !fs::is_directory(target) || fs::is_symlink(target) || !fs::is_empty(target))
    throw std::runtime_error("Invalid extraction target");
  for (auto const & n:required) if (!SafeName(n)) throw std::runtime_error("Invalid file list");
  std::unique_ptr<archive,decltype(&archive_read_free)> reader(archive_read_new(),archive_read_free);
  if (!reader) throw std::runtime_error("Archive reader unavailable");
  archive_read_support_filter_bzip2(reader.get()); archive_read_support_format_tar(reader.get());
  if (archive_read_open_filename(reader.get(),input.c_str(),65536)!=ARCHIVE_OK) throw std::runtime_error("Cannot open voice archive");
  std::set<std::string> seen; unsigned long long total=0; unsigned count=0;
  archive_entry * entry=nullptr; int status;
  while ((status=archive_read_next_header(reader.get(),&entry))==ARCHIVE_OK)
  {
    if (++count>20000) throw std::runtime_error("Too many archive entries");
    char const * raw=archive_entry_pathname(entry);
    if (!raw) throw std::runtime_error("Missing archive name");
    std::string name=raw;
    if (name.empty() || name.front()=='/' || name.find('\\')!=std::string::npos || name.size()>1024) throw std::runtime_error("Unsafe archive path");
    while (name.rfind("./",0)==0) name.erase(0,2);
    while (!name.empty() && name.back()=='/') name.pop_back();
    std::vector<std::string> parts; size_t pos=0;
    while (pos<name.size()) {auto end=name.find('/',pos);auto part=name.substr(pos,end==std::string::npos?end:end-pos);if(part.empty() || part==".." || part==".") throw std::runtime_error("Unsafe archive path");parts.push_back(part);if(end==std::string::npos)break;pos=end+1;}
    if (parts.empty()) continue;
    // Normalise the single expected release root. Flat archives are also supported.
    if (parts.front()==pack) parts.erase(parts.begin());
    if (parts.empty()) continue;
    bool const data=parts.front()=="espeak-ng-data";
    bool const wanted=(parts.size()==1 && required.count(parts.front())) || data || (parts.size()==1 && Notice(parts.front()));
    if (!wanted) continue;
    // Upstream eSpeak data includes voices/!v/Mr serious. Keep the exception
    // limited to known data names; catalogue names and path checks stay strict.
    if (!std::all_of(parts.begin(),parts.end(),[data](std::string const & part){return SafeName(part) || (data && (part=="!v" || part=="Mr serious"));})) throw std::runtime_error("Unsafe selected filename");
    if (archive_entry_symlink(entry) || archive_entry_hardlink(entry)) throw std::runtime_error("Unexpected link in voice archive");
    if (archive_entry_filetype(entry)==AE_IFDIR) continue;
    if (archive_entry_filetype(entry)!=AE_IFREG) throw std::runtime_error("Unexpected archive member type");
    auto size=archive_entry_size(entry);
    auto const limit=parts.size()==1 && Notice(parts.front())?4ull*1024*1024:kMaxPack;
    if (size<0 || static_cast<unsigned long long>(size)>limit || total+size>kMaxPack) throw std::runtime_error("Voice archive too large");
    fs::path relative;
    if (parts.size()==1 && Notice(parts.front()) && !required.count(parts.front())) relative="notices";
    for (auto const & part:parts) relative/=part;
    if (!seen.insert(relative.generic_string()).second) throw std::runtime_error("Duplicate archive member");
    auto file=target/relative; fs::create_directories(file.parent_path());
    if (fs::exists(file) || fs::is_symlink(file)) throw std::runtime_error("Duplicate extraction target");
    std::ofstream out(file,std::ios::binary|std::ios::out); if (!out) throw std::runtime_error("Cannot write voice file");
    std::array<char,65536> buffer{}; la_ssize_t n; unsigned long long written=0;
    while ((n=archive_read_data(reader.get(),buffer.data(),buffer.size()))>0) {written+=n;if(written>static_cast<unsigned long long>(size))throw std::runtime_error("Invalid archive length");out.write(buffer.data(),n);if(!out)throw std::runtime_error("Voice write failed");}
    out.close(); if(n<0 || written!=static_cast<unsigned long long>(size) || !out)throw std::runtime_error("Incomplete archive member");total+=written;
    fs::permissions(file,fs::perms::owner_read|fs::perms::owner_write,fs::perm_options::replace);
  }
  if (status!=ARCHIVE_EOF) throw std::runtime_error("Invalid voice archive");
  for (auto const & n:required) {auto p=target/n;if(!fs::is_regular_file(p)||fs::is_symlink(p)||fs::file_size(p)==0)throw std::runtime_error("Required voice data missing: "+n);}
}
}
