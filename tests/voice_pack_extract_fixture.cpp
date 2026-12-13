#include "sailfish/voice_pack_extract.hpp"
#include <iostream>

int main(int argc, char ** argv)
{
  if (argc < 5) return 2;
  try
  {
    std::set<std::string> required;
    for (int i = 4; i < argc; ++i) required.insert(argv[i]);
    cmf_voice::Extract(argv[1], argv[2], argv[3], required);
    return 0;
  }
  catch (std::exception const & error)
  {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
