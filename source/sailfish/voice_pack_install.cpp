#include "sailfish/voice_pack_extract.hpp"
#include <curl/curl.h>
#include <openssl/evp.h>
#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <cerrno>
#include <limits>
namespace {
using namespace cmf_voice;
struct Download {
  std::ofstream out; EVP_MD_CTX * hash=nullptr; unsigned long long size=0,limit=0;
  std::chrono::steady_clock::time_point last{};
};
size_t Write(char * p,size_t a,size_t b,void * opaque) {
  auto & d=*static_cast<Download*>(opaque); if (a && b>std::numeric_limits<size_t>::max()/a) return 0; auto n=a*b;
  if(n>d.limit-d.size)return 0;
  d.out.write(p,n); if(!d.out||EVP_DigestUpdate(d.hash,p,n)!=1)return 0; d.size+=n;
  auto now=std::chrono::steady_clock::now();if(now-d.last>std::chrono::milliseconds(300)){std::cout<<"P "<<d.size<<std::endl;d.last=now;}
  return n;
}
std::string Digest(EVP_MD_CTX * hash){unsigned char bytes[EVP_MAX_MD_SIZE];unsigned len=0;if(EVP_DigestFinal_ex(hash,bytes,&len)!=1||len!=32)throw std::runtime_error("Cannot hash voice");std::ostringstream s;s<<std::hex<<std::setfill('0');for(unsigned i=0;i<len;++i)s<<std::setw(2)<<static_cast<unsigned>(bytes[i]);return s.str();}
std::string Fetch(std::string const & pack, unsigned long long size,std::string const & expected,fs::path const & archive){
  std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> hash(EVP_MD_CTX_new(),EVP_MD_CTX_free);
  if(!hash||EVP_DigestInit_ex(hash.get(),EVP_sha256(),nullptr)!=1)throw std::runtime_error("Hash initialization failed");
  Download d;d.hash=hash.get();d.limit=size;d.out.open(archive,std::ios::binary|std::ios::out);if(!d.out)throw std::runtime_error("Cannot create temporary download");
  if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)throw std::runtime_error("Network initialization failed");
  std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)throw std::runtime_error("Network initialization failed");
  // The URL is constructed only from a validated catalogue basename, not a URL supplied by QML or a server.
  auto url="https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/"+pack+".tar.bz2";
  curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(curl.get(),CURLOPT_USERAGENT,"AtlasFish/1.0.10 voice download");
  curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(curl.get(),CURLOPT_MAXREDIRS,4L);
#if LIBCURL_VERSION_NUM >= 0x075500
  curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS_STR,"https");curl_easy_setopt(curl.get(),CURLOPT_REDIR_PROTOCOLS_STR,"https");
#else
  curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);curl_easy_setopt(curl.get(),CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);
#endif
  curl_easy_setopt(curl.get(),CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(curl.get(),CURLOPT_SSL_VERIFYHOST,2L);
  curl_easy_setopt(curl.get(),CURLOPT_NETRC,CURL_NETRC_IGNORED);curl_easy_setopt(curl.get(),CURLOPT_HTTPAUTH,CURLAUTH_NONE);
  curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT,25L);curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,1800L);
  curl_easy_setopt(curl.get(),CURLOPT_LOW_SPEED_LIMIT,1024L);curl_easy_setopt(curl.get(),CURLOPT_LOW_SPEED_TIME,60L);
  curl_easy_setopt(curl.get(),CURLOPT_FAILONERROR,1L);curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,Write);curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&d);
  auto rc=curl_easy_perform(curl.get());long http=0;curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&http);
  d.out.close();if(rc!=CURLE_OK||http!=200||d.size!=size||!d.out)throw std::runtime_error("Download incomplete or network unavailable");
  auto sha=Digest(hash.get());if(sha!=expected)throw std::runtime_error("Publisher checksum mismatch");return sha;
}
}
int main(int argc,char **argv){
 try{
  if(argc<7)throw std::runtime_error("Invalid voice install arguments");
  std::string pack=argv[1],sizeString=argv[2],expected=argv[3];
  if(!SafeName(pack)||sizeString.empty()||sizeString.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Invalid catalogue entry");
  auto size=std::stoull(sizeString);if(!size||size>kMaxPack)throw std::runtime_error("Invalid voice size");
  if(expected.size()!=64||expected.find_first_not_of("0123456789abcdef")!=std::string::npos)throw std::runtime_error("Invalid publisher digest");
  fs::path archive=argv[4],target=argv[5];if(fs::exists(archive)||fs::is_symlink(archive)||!fs::is_directory(target)||fs::is_symlink(target)||!fs::is_empty(target))throw std::runtime_error("Invalid staging paths");
  std::set<std::string> files;for(int i=6;i<argc;++i)if(!files.insert(argv[i]).second)throw std::runtime_error("Duplicate required filename");
  auto sha=Fetch(pack,size,expected,archive);std::cout<<"X"<<std::endl;Extract(archive,target,pack,files);fs::remove(archive);
  // This local receipt distinguishes a publisher digest from trust on first use.
  std::ofstream receipt(target/"archive.sha256");receipt<<sha<<"\n";receipt.close();if(!receipt)throw std::runtime_error("Cannot save voice receipt");
  std::cout<<"OK "<<sha<<std::endl;return 0;
 }catch(std::exception const&e){std::cerr<<e.what()<<'\n';return 1;}
}
