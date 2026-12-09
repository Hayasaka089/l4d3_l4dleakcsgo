// Original L4D PCF binary 3/4 -> SDK DMX binary 2, in memory only.
#ifndef PCF_BINARY_COMPAT_H
#define PCF_BINARY_COMPAT_H
#include <vector>
#include <string>
#include <string.h>
#include <stdint.h>
namespace PcfBinaryCompat {
class Reader {
public:
 const unsigned char *data; size_t size, pos; bool ok;
 Reader(const void *p,size_t n):data((const unsigned char*)p),size(n),pos(0),ok(true){}
 bool take(size_t n,std::vector<unsigned char>&out) {
  if(!ok || n>size-pos){ok=false;return false;}
  out.insert(out.end(),data+pos,data+pos+n);pos+=n;return true;
 }
 uint32_t integer(size_t n) {
  if(!ok || n>size-pos){ok=false;return 0;} uint32_t v=0;
  for(size_t i=0;i<n;++i)v|=uint32_t(data[pos++])<<(i*8);return v;
 }
 bool string(std::vector<unsigned char>&out) {
  if(!ok)return false;
  const void *end=memchr(data+pos,0,size-pos);
  if(!end){ok=false;return false;}
  return take((const unsigned char*)end-(data+pos)+1,out);
 }
 bool stringView(const char *&text,size_t &length) {
  if(!ok)return false;
  const void *end=memchr(data+pos,0,size-pos);
  if(!end){ok=false;return false;}
  text=(const char*)(data+pos);length=(const unsigned char*)end-(data+pos);
  pos+=length+1;return true;
 }
 bool skip(size_t n) {
  if(!ok || n>size-pos){ok=false;return false;}pos+=n;return true;
 }
};
inline void Integer(std::vector<unsigned char>&out,uint32_t n,size_t bytes) {
 for(size_t i=0;i<bytes;++i)out.push_back((unsigned char)(n>>(8*i)));
}
inline bool Convert(const void *data,size_t size,std::vector<unsigned char>&result) {
 result.clear();Reader r(data,size);std::vector<unsigned char> header;
 if(!r.string(header))return false;
 const char *h=(const char*)&header[0];
 bool v4=!strcmp(h,"<!-- dmx encoding binary 4 format pcf 2 -->\n");
 bool v3=!strcmp(h,"<!-- dmx encoding binary 3 format pcf 2 -->\n");
 if(!v4 && !v3)return false;
 std::vector<unsigned char> out;
 out.reserve(size);
 const char target[]="<!-- dmx encoding binary 2 format pcf 2 -->\n";
 out.insert(out.end(),target,target+sizeof(target));
 // v3 already has the binary-2 layout for PCF attributes.
 if(v3){if(!r.take(size-r.pos,out))return false;result.swap(out);return true;}
 uint32_t count=r.integer(4);
 if(!r.ok || count>65535 || count>size-r.pos)return false;
 std::vector<std::vector<unsigned char> > strings(count);
 Integer(out,count,2);
 for(uint32_t i=0;i<count;++i){if(!r.string(strings[i]))return false;out.insert(out.end(),strings[i].begin(),strings[i].end());}
 uint32_t elements=r.integer(4);Integer(out,elements,4);
 if(!r.ok || elements>(size-r.pos)/20)return false;
 for(uint32_t i=0;i<elements;++i){
  uint32_t type=r.integer(2),name=r.integer(2);
  if(!r.ok || type>=count || name>=count)return false;
  Integer(out,type,2);out.insert(out.end(),strings[name].begin(),strings[name].end());
  if(!r.take(16,out))return false;
 }
 const unsigned sizes[]={0,4,4,4,1,0,0,0,4,8,12,16,12,16,64};
 for(uint32_t i=0;i<elements;++i){
  uint32_t attrs=r.integer(4);Integer(out,attrs,4);
  if(!r.ok || attrs>(size-r.pos)/3)return false;
  for(uint32_t j=0;j<attrs;++j){
   uint32_t name=r.integer(2),type=r.integer(1);
   if(!r.ok || name>=count || type<1 || type>28)return false;
   Integer(out,name,2);Integer(out,type,1);
   bool array=type>=15;uint32_t base=array?type-14:type,n=1;
   if(array){n=r.integer(4);Integer(out,n,4);if(!r.ok || n>size-r.pos)return false;}
   for(uint32_t k=0;k<n;++k){
    if(base==5){
     // String arrays are stored inline, single strings use     the dictionary.
     if(array){if(!r.string(out))return false;}
     else {uint32_t s=r.integer(2);if(!r.ok || s>=count)return false;out.insert(out.end(),strings[s].begin(),strings[s].end());}
    }else if(base==1){
     uint32_t ref=r.integer(4);Integer(out,ref,4);
     if(ref==0xfffffffe){if(!r.string(out))return false;}
     else if(ref!=0xffffffff && ref>=elements)return false;
    }else if(base==6){
     uint32_t bytes=r.integer(4);Integer(out,bytes,4);if(!r.take(bytes,out))return false;
    }else {
     // DMX time (7) has no binary-2 equivalent; never reinterpret it as an ID.
     if(base==7 || !r.take(sizes[base],out))return false;
    }
   }
  }
 }
 if(!r.ok || r.pos!=size)return false;
 result.swap(out);return true;
}
// Inspect the SDK-compatible stream before the particle library resolves its
// materials. No DataModel elements are created, so GUIDs are never registered twice.
inline bool CollectMaterials(const void *data,size_t size,std::vector<std::string>&materials) {
 materials.clear();Reader r(data,size);const char *text;size_t length;
 if(!r.stringView(text,length))return false;
 if(strcmp(text,"<!-- dmx encoding binary 2 format pcf 2 -->\n") &&
    strcmp(text,"<!-- dmx encoding binary 3 format pcf 2 -->\n"))return false;
 const uint32_t count=r.integer(2);
 if(!r.ok || count>size-r.pos)return false;
 // Views remain valid for the lifetime of the input buffer. Only material
 // names need owned copies; operators and all other strings can be skipped.
 std::vector<const char *> strings;strings.reserve(count);
 for(uint32_t i=0;i<count;++i){if(!r.stringView(text,length))return false;strings.push_back(text);}
 const uint32_t elements=r.integer(4);
 if(!r.ok || elements>(size-r.pos)/19)return false;
 for(uint32_t i=0;i<elements;++i){
  const uint32_t type=r.integer(2);
  if(type>=count || !r.stringView(text,length) || !r.skip(16))return false;
 }
 const unsigned sizes[]={0,4,4,4,1,0,0,0,4,8,12,16,12,16,64};
 for(uint32_t i=0;i<elements;++i){
  const uint32_t attrs=r.integer(4);if(!r.ok || attrs>(size-r.pos)/3)return false;
  for(uint32_t j=0;j<attrs;++j){
   const uint32_t name=r.integer(2),type=r.integer(1);
   if(!r.ok || name>=count || type<1 || type>28)return false;
   const bool array=type>=15;const uint32_t base=array?type-14:type;
   const uint32_t n=array?r.integer(4):1;if(!r.ok || n>size-r.pos)return false;
   for(uint32_t k=0;k<n;++k){
    if(base==5){
     if(!r.stringView(text,length))return false;
     if(!strcmp(strings[name],"material") && length>0)materials.push_back(std::string(text,length));
    }else if(base==1){
     const uint32_t ref=r.integer(4);
     if(ref==0xfffffffe){if(!r.stringView(text,length))return false;}
     else if(ref!=0xffffffff && ref>=elements)return false;
    }else if(base==6){const uint32_t bytes=r.integer(4);if(!r.skip(bytes))return false;}
    else if(base==7 || !r.skip(sizes[base]))return false;
   }
  }
 }
 return r.ok && r.pos==size;
}
}
#endif
