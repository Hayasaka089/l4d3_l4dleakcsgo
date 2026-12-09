// Native PS4 font ownership and FreeType rasterization for VGUI.
#ifndef PS4FONT_H
#define PS4FONT_H
#include "tier1/utlstring.h"
#include "tier0/threadtools.h"
struct FT_LibraryRec_;
struct FT_FaceRec_;
class CPS4Font
{
public:
 CPS4Font();
 virtual ~CPS4Font();
 virtual bool Create(const char*, int, int, int, int, int);
 virtual bool CreateFromMemory(const char*, void*, int, int, int, int, int, int);
 virtual void GetCharRGBA(wchar_t, int, int, unsigned char*);
 virtual bool IsEqualTo(const char*, int, int, int, int, int);
 virtual bool IsValid();
 virtual void GetCharABCWidths(int, int&, int&, int&);
 virtual void GetKernedCharWidth(wchar_t, wchar_t, wchar_t, float&, float&, float&);
 virtual int GetHeight() { return m_iHeight; }
 virtual int GetAscent() { return m_iAscent; }
 virtual int GetMaxCharWidth() { return m_iMaxCharWidth; }
 virtual int GetFlags() { return m_iFlags; }
 virtual bool GetUnderlined() { return m_bUnderlined; }
 const char* GetName() { return m_szName.String(); }
 virtual int GetWeight() { return m_iWeight; }
protected:
 CUtlString m_szName;
 int m_iTall, m_iWeight, m_iFlags;
 bool m_bAntiAliased, m_bRotary, m_bAdditive;
 int m_iDropShadowOffset;
 bool m_bUnderlined;
 int m_iOutlineSize, m_iHeight, m_iMaxCharWidth, m_iAscent, m_iScanLines, m_iBlur;
private:
 CPS4Font(const CPS4Font&);
 CPS4Font& operator=(const CPS4Font&);
 void Clear();
 FT_LibraryRec_* m_Library;
 FT_FaceRec_* m_Face;
 unsigned char* m_Data;
 CThreadMutex m_Lock;
};
#endif
