#pragma once
// Bounded in-memory reader for ordinary single-disk GTFS ZIP archives.
// No filesystem extraction, ZIP64, encryption, or arbitrary URL handling.
#include <zlib.h>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
namespace sailfish { namespace gtfs {
inline std::map<std::string, std::string> Tables(std::string const & b)
{
  using U = std::uint32_t;
  auto fail = [](){ throw std::runtime_error("Invalid or unsupported GTFS archive"); };
  auto check = [&](size_t p, size_t n){ if(p>b.size() || n>b.size()-p) fail(); };
  auto u16 = [&](size_t p)->U{check(p,2); return U(static_cast<unsigned char>(b[p])) | (U(static_cast<unsigned char>(b[p+1]))<<8);};
  auto u32 = [&](size_t p)->U{return u16(p)|(u16(p+2)<<16);};
  if(b.size()<22 || b.size()>16*1024*1024) fail();
  size_t e=b.size()-22, first=e>65535?e-65535:0;
  for(;;){ if(u32(e)==0x06054b50 && e+22+u16(e+20)==b.size()) break; if(e==first) fail(); --e; }
  U count=u16(e+10), size=u32(e+12), pos=u32(e+16);
  if(u16(e+4)||u16(e+6)||u16(e+8)!=count||!count||count>256||pos>e||size>e-pos) fail();
  size_t p=pos, end=size_t(pos)+size, total=0;
  std::map<std::string,std::string> out;
  std::set<std::string> wanted{"agency.txt","calendar.txt","calendar_dates.txt","routes.txt","trips.txt","stops.txt","stop_times.txt","transfers.txt","frequencies.txt","shapes.txt"};
  for(U i=0;i<count;++i){
    if(p>end||end-p<46||u32(p)!=0x02014b50) fail();
    U flag=u16(p+8), method=u16(p+10), crc=u32(p+16), compressed=u32(p+20), raw=u32(p+24), n=u16(p+28), extra=u16(p+30), comment=u16(p+32), offset=u32(p+42);
    size_t entry=46+size_t(n)+extra+comment;
    if(entry>end-p||u16(p+34)!=0) fail();
    auto name=b.substr(p+46,n); p+=entry;
    auto base=name.substr(name.find_last_of("/\\")+1);
    if(!wanted.count(base)) continue;
    if(out.count(base)||flag&1|| (method!=0&&method!=8)||raw>40*1024*1024||total+raw>64*1024*1024) fail();
    size_t off=offset;check(off,30);
    if(off>=pos||u32(off)!=0x04034b50||u16(off+6)!=flag||u16(off+8)!=method||u16(off+26)!=n) fail();
    check(off+30,n);if(b.compare(off+30,n,name)!=0)fail();
    size_t data=off+30+n+u16(off+28);check(data,compressed);
    if(data>pos||compressed>pos-data) fail();
    std::string value(raw,'\0');
    if(method==0){if(compressed!=raw)fail();value=b.substr(data,raw);}
    else {z_stream z{};z.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(b.data()+data));z.avail_in=compressed;unsigned char dummy=0;z.next_out=raw?reinterpret_cast<Bytef*>(&value[0]):&dummy;z.avail_out=raw?raw:1;
      if(inflateInit2(&z,-MAX_WBITS)!=Z_OK) fail();int status=inflate(&z,Z_FINISH);bool ok=status==Z_STREAM_END&&z.total_out==raw&&z.total_in==compressed;inflateEnd(&z);if(!ok)fail();}
    if(crc32(0,reinterpret_cast<Bytef const*>(value.data()),raw)!=crc) fail();
    total+=raw;out.emplace(base,std::move(value));
  }
  if(p!=end)fail();
  for(auto const & name:{"agency.txt","routes.txt","trips.txt","stops.txt","stop_times.txt"})if(!out.count(name))fail();
  if(!out.count("calendar.txt")&&!out.count("calendar_dates.txt"))fail();
  return out;
}
}}
