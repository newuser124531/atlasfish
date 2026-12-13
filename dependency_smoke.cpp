// Deliberately benign, offline library integration test; no external input except bundled font.
#include <expat.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ot.h>
#include <cstring>
#include <iostream>
#include <fstream>
#include <iterator>
#include <string>
int main(int argc,char **argv) {
    if(argc!=2) return 1;
    if(std::strcmp(XML_ExpatVersion(),"expat_2.11.0")!=0) return 2;
    XML_Parser parser=XML_ParserCreate(nullptr);
    if(!parser) return 3;
    const char xml[]="<gpx><wpt lat='0' lon='0'/></gpx>";
    auto result=XML_Parse(parser,xml,sizeof(xml)-1,XML_TRUE);
    XML_ParserFree(parser);
    if(result!=XML_STATUS_OK) return 4;
    parser=XML_ParserCreate(nullptr);
    if(!parser) return 5;
    result=XML_Parse(parser,"<gpx>",5,XML_TRUE);
    XML_ParserFree(parser);
    if(result!=XML_STATUS_ERROR) return 6;
    FT_Library library=nullptr; FT_Face face=nullptr;
    if(FT_Init_FreeType(&library)) return 7;
    FT_Int major=0,minor=0,patch=0; FT_Library_Version(library,&major,&minor,&patch);
    if(major!=2||minor!=15||patch!=0) return 8;
    if(FT_New_Face(library,argv[1],0,&face) || FT_Set_Pixel_Sizes(face,0,20) || FT_Load_Char(face,'A',FT_LOAD_RENDER)) return 9;
    FT_Done_Face(face);FT_Done_FreeType(library);
    if(std::strcmp(hb_version_string(),"15.2.0")!=0) return 10;
    std::ifstream input(argv[1],std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    if(bytes.empty() || bytes.size()>32*1024*1024) return 11;
    hb_blob_t *blob=hb_blob_create(bytes.data(),static_cast<unsigned>(bytes.size()),HB_MEMORY_MODE_READONLY,nullptr,nullptr);
    if(hb_blob_get_length(blob)==0) return 11;
    hb_face_t *hbface=hb_face_create(blob,0);hb_font_t *font=hb_font_create(hbface);hb_ot_font_set_funcs(font);
    const char *samples[]={"AtlasFish",u8"Lisboa — estação",u8"سلام"};
    for(const char *text:samples) {
        hb_buffer_t *buffer=hb_buffer_create();hb_buffer_add_utf8(buffer,text,-1,0,-1);hb_buffer_guess_segment_properties(buffer);hb_shape(font,buffer,nullptr,0);
        unsigned int len=0;auto *info=hb_buffer_get_glyph_infos(buffer,&len);
        if(!hb_buffer_allocation_successful(buffer)||!info||!len) return 12;
        hb_buffer_destroy(buffer);
    }
    hb_font_destroy(font);hb_face_destroy(hbface);hb_blob_destroy(blob);
    std::cout<<"Expat 2.11.0; FreeType 2.15.0; HarfBuzz 15.2.0; smoke PASS\n";
}
