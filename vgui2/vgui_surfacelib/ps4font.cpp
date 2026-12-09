// PS4 uses supplied font assets, never host fontconfig or a desktop OS alias.
#if defined(_PS4)
#include "vgui_surfacelib/ps4font.h"
#include "vgui/ISurface.h"
#include "FontEffects.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
using namespace vgui;
CPS4Font::CPS4Font() : m_iTall(0), m_iWeight(0), m_iFlags(0),
 m_bAntiAliased(false), m_bRotary(false), m_bAdditive(false), m_iDropShadowOffset(0),
 m_bUnderlined(false), m_iOutlineSize(0), m_iHeight(0), m_iMaxCharWidth(0),
 m_iAscent(0), m_iScanLines(0), m_iBlur(0), m_Library(NULL), m_Face(NULL), m_Data(NULL) {}
CPS4Font::~CPS4Font() { Clear(); }
void CPS4Font::Clear()
{
 if(m_Face) FT_Done_Face(m_Face);
 if(m_Library) FT_Done_FreeType(m_Library);
 free(m_Data); m_Data=NULL; m_Face=NULL; m_Library=NULL;
 m_iHeight=m_iAscent=m_iMaxCharWidth=0;
}
bool CPS4Font::CreateFromMemory(const char* name, void* data, int size,
 int tall, int weight, int blur, int scanlines, int flags)
{
 AUTO_LOCK(m_Lock);
 Clear();
 if(!name || !data || size <= 0 || size > 32*1024*1024 || tall <= 0 || tall > 512 || blur < 0 || blur > 32 || scanlines < 0 || scanlines > 512) return false;
 m_Data=static_cast<unsigned char*>(malloc(size));
 if(!m_Data) return false;
 memcpy(m_Data,data,size);
 if(FT_Init_FreeType(&m_Library) || FT_New_Memory_Face(m_Library,m_Data,size,0,&m_Face) ||
    FT_Select_Charmap(m_Face,FT_ENCODING_UNICODE) || FT_Set_Pixel_Sizes(m_Face,0,tall)) { Clear(); return false; }
 m_szName=name; m_iTall=tall; m_iWeight=weight; m_iFlags=flags;
 m_iBlur=blur; m_iScanLines=scanlines;
 m_bAntiAliased=(flags&FONTFLAG_ANTIALIAS)!=0;
 m_bUnderlined=(flags&FONTFLAG_UNDERLINE)!=0;
 m_bRotary=(flags&FONTFLAG_ROTARY)!=0; m_bAdditive=(flags&FONTFLAG_ADDITIVE)!=0;
 m_iDropShadowOffset=(flags&FONTFLAG_DROPSHADOW)?1:0;
 m_iOutlineSize=(flags&FONTFLAG_OUTLINE)?1:0;
 m_iAscent=(m_Face->size->metrics.ascender+63)/64;
 m_iHeight=(m_Face->size->metrics.height+63)/64+m_iDropShadowOffset+2*m_iOutlineSize;
 m_iMaxCharWidth=(m_Face->size->metrics.max_advance+63)/64+2*m_iOutlineSize;
 return true;
}
bool CPS4Font::Create(const char* name,int tall,int weight,int blur,int scanlines,int flags)
{
 // Direct asset paths are supported here. Family names must be resolved by
 // the surface font-data callback and passed through CreateFromMemory.
 if(!name || (!strchr(name,'/') && !strchr(name,'\\'))) return false;
 FILE* file=fopen(name,"rb"); if(!file) return false;
 if(fseek(file,0,SEEK_END)) { fclose(file); return false; }
 const long size=ftell(file);
 if(size<=0 || size>32*1024*1024 || fseek(file,0,SEEK_SET)) { fclose(file); return false; }
 void* bytes=malloc(size); if(!bytes) { fclose(file); return false; }
 const bool read=fread(bytes,1,size,file)==static_cast<size_t>(size);
 const int closed=fclose(file);
 const bool result=read && !closed && CreateFromMemory(name,bytes,size,tall,weight,blur,scanlines,flags);
 free(bytes); return result;
}
bool CPS4Font::IsValid() { AUTO_LOCK(m_Lock); return m_Face!=NULL; }
bool CPS4Font::IsEqualTo(const char* name,int tall,int weight,int blur,int scanlines,int flags)
{
 AUTO_LOCK(m_Lock);
 return name && m_Face && !Q_stricmp(name,m_szName.String()) && m_iTall==tall && m_iWeight==weight && m_iBlur==blur && m_iScanLines==scanlines && m_iFlags==flags;
}
void CPS4Font::GetCharABCWidths(int ch,int& a,int& b,int& c)
{
 AUTO_LOCK(m_Lock); a=b=c=0;
 if(!m_Face || ch<0 || FT_Load_Char(m_Face,ch,FT_LOAD_DEFAULT)) return;
 if(m_iWeight>=700) FT_GlyphSlot_Embolden(m_Face->glyph);
 const FT_Glyph_Metrics& metrics=m_Face->glyph->metrics;
 a=metrics.horiBearingX/64-m_iOutlineSize;
 b=(metrics.width+63)/64+2*m_iOutlineSize;
 c=(m_Face->glyph->advance.x+32)/64-a-b;
}
void CPS4Font::GetKernedCharWidth(wchar_t ch,wchar_t before,wchar_t after,float& wide,float& a,float& c)
{
 AUTO_LOCK(m_Lock); int ia,ib,ic; GetCharABCWidths(ch,ia,ib,ic);
 a=ia; c=ic; wide=ia+ib+ic;
 if(!m_Face || !FT_HAS_KERNING(m_Face)) return;
 FT_Vector kern={};
 if(before && !FT_Get_Kerning(m_Face,FT_Get_Char_Index(m_Face,before),FT_Get_Char_Index(m_Face,ch),FT_KERNING_DEFAULT,&kern)) { a+=kern.x/64.0f; wide+=kern.x/64.0f; }
 if(after && !FT_Get_Kerning(m_Face,FT_Get_Char_Index(m_Face,ch),FT_Get_Char_Index(m_Face,after),FT_KERNING_DEFAULT,&kern)) wide+=kern.x/64.0f;
}
void CPS4Font::GetCharRGBA(wchar_t ch,int width,int height,unsigned char* rgba)
{
 AUTO_LOCK(m_Lock);
 if(!rgba || width<=0 || height<=0 || width>4096 || height>4096) return;
 memset(rgba,0,static_cast<size_t>(width)*height*4);
 if(!m_Face || FT_Load_Char(m_Face,ch,FT_LOAD_DEFAULT)) return;
 if(m_iWeight>=700) FT_GlyphSlot_Embolden(m_Face->glyph);
 if(m_iFlags&FONTFLAG_ITALIC) FT_GlyphSlot_Oblique(m_Face->glyph);
 if(FT_Render_Glyph(m_Face->glyph,m_bAntiAliased?FT_RENDER_MODE_NORMAL:FT_RENDER_MODE_MONO)) return;
 const FT_Bitmap& bitmap=m_Face->glyph->bitmap;
 const int top=m_iAscent-m_Face->glyph->bitmap_top+m_iOutlineSize;
 for(unsigned y=0;y<bitmap.rows;++y)
 {
  const int destY=top+static_cast<int>(y); if(destY<0 || destY>=height) continue;
  const unsigned char* row=bitmap.buffer+(bitmap.pitch>=0 ? y : bitmap.rows-1-y)*static_cast<size_t>(bitmap.pitch>=0?bitmap.pitch:-bitmap.pitch);
  for(unsigned x=0;x<bitmap.width && x+static_cast<unsigned>(m_iOutlineSize)<static_cast<unsigned>(width);++x)
  {
   unsigned alpha=0;
   if(bitmap.pixel_mode==FT_PIXEL_MODE_GRAY) alpha=bitmap.num_grays>1 ? row[x]*255u/(bitmap.num_grays-1) : 0;
   else if(bitmap.pixel_mode==FT_PIXEL_MODE_MONO) alpha=(row[x/8]&(0x80>>(x%8)))?255:0;
   unsigned char* pixel=rgba+(static_cast<size_t>(destY)*width+x+m_iOutlineSize)*4;
   pixel[0]=pixel[1]=pixel[2]=255; pixel[3]=static_cast<unsigned char>(alpha);
  }
 }
 if(m_bUnderlined)
 {
  const int y=m_iAscent+1;
  if(y>=0 && y<height) for(int x=0;x<width;++x) memset(rgba+(static_cast<size_t>(y)*width+x)*4,255,4);
 }
 ApplyDropShadowToTexture(width,height,rgba,m_iDropShadowOffset);
 ApplyOutlineToTexture(width,height,rgba,m_iOutlineSize);
 ApplyGaussianBlurToTexture(width,height,rgba,m_iBlur);
 ApplyScanlineEffectToTexture(width,height,rgba,m_iScanLines);
 ApplyRotaryEffectToTexture(width,height,rgba,m_bRotary);
}
#endif
