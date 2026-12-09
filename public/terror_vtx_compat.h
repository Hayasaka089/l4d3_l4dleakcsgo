#pragma once
// Runtime-only conversion of pre-topology VTX v7 meshes. Source assets stay intact.
#include <vector>
#include <cstring>
#include <cstdint>
namespace TerrorVtx
{
class Reader
{
 const unsigned char *data; size_t bytes;
public:
 Reader(const void *p,size_t n):data(static_cast<const unsigned char *>(p)),bytes(n){}
 bool span(int64_t at,int64_t count,int stride) const { return at>=0 && count>=0 && stride>0 && uint64_t(at)<=bytes && uint64_t(count)<= (bytes-size_t(at))/stride; }
 int i(int64_t at) const {int n;std::memcpy(&n,data+at,4);return n;}
 short s(int64_t at) const {short n;std::memcpy(&n,data+at,2);return n;}
 int64_t rel(int64_t at,int field) const {return at+int64_t(i(at+field));}
 bool validate(bool topology) const
 {
  if(!span(0,1,36) || i(0)!=7 || i(20)<1 || i(20)>8 || !span(i(32),i(28),8))return false;
  const int gs=topology?33:25,ss=topology?35:27;
  for(int b=0;b<i(28);++b){int64_t bp=int64_t(i(32))+b*8;
   if(!span(rel(bp,4),i(bp),8))return false;
   for(int m=0;m<i(bp);++m){int64_t model=rel(bp,4)+m*8;
    if(i(model)<0 || i(model)>8 || !span(rel(model,4),i(model),12))return false;
    for(int l=0;l<i(model);++l){int64_t lod=rel(model,4)+l*12;
     if(!span(rel(lod,4),i(lod),9))return false;
     for(int j=0;j<i(lod);++j){int64_t mesh=rel(lod,4)+j*9;
      if(!span(rel(mesh,4),i(mesh),gs))return false;
      for(int g=0;g<i(mesh);++g){int64_t group=rel(mesh,4)+g*gs;
       if(!span(rel(group,4),i(group),9) || !span(rel(group,12),i(group+8),2) || !span(rel(group,20),i(group+16),ss))return false;
       if(topology && !span(rel(group,29),i(group+25),2))return false;
       for(int t=0;t<i(group+16);++t){int64_t strip=rel(group,20)+t*ss;
        if(i(strip)<0 || i(strip+4)<0 || i(strip)>i(group+8)-i(strip+4) || i(strip+8)<0 || i(strip+12)<0 || i(strip+8)>i(group)-i(strip+12) || s(strip+16)<0 || s(strip+16)>512 || !span(rel(strip,23),i(strip+19),8))return false;
        if(topology && !span(rel(strip,31),i(strip+27),2))return false;
       }
      }
     }
    }
   }
  }
  return true;
 }
 bool convert(std::vector<unsigned char> &out) const
 {
  out.assign(data,data+bytes);
  // All appended header arrays use offsets, never pointers across vector resize.
  const auto alloc=[&out](int count,int stride)->int {if(count<0 || size_t(count)>(size_t(0x7fffffff)-out.size())/stride)return -1;int at=int(out.size());out.resize(out.size()+size_t(count)*stride,0);return at;};
  const auto put=[&out](int at,int n){std::memcpy(out.data()+at,&n,4);};
  const auto copy=[&out,this](int at,int64_t old,int n){std::memcpy(out.data()+at,data+old,n);};
  int bodies=alloc(i(28),8);if(bodies<0)return false;put(32,bodies);
  for(int b=0;b<i(28);++b){int64_t bp=int64_t(i(32))+b*8;int nb=bodies+b*8;copy(nb,bp,8);int models=alloc(i(bp),8);if(models<0)return false;put(nb+4,models-nb);
   for(int m=0;m<i(bp);++m){int64_t model=rel(bp,4)+m*8;int nm=models+m*8;copy(nm,model,8);int lods=alloc(i(model),12);if(lods<0)return false;put(nm+4,lods-nm);
    for(int l=0;l<i(model);++l){int64_t lod=rel(model,4)+l*12;int nl=lods+l*12;copy(nl,lod,12);int meshes=alloc(i(lod),9);if(meshes<0)return false;put(nl+4,meshes-nl);
     for(int j=0;j<i(lod);++j){int64_t mesh=rel(lod,4)+j*9;int ne=meshes+j*9;copy(ne,mesh,9);int groups=alloc(i(mesh),33);if(groups<0)return false;put(ne+4,groups-ne);
      for(int g=0;g<i(mesh);++g){int64_t group=rel(mesh,4)+g*25;int ng=groups+g*33;copy(ng,group,25);put(ng+4,int(rel(group,4)-ng));put(ng+12,int(rel(group,12)-ng));int strips=alloc(i(group+16),35);if(strips<0)return false;put(ng+20,strips-ng);
       for(int t=0;t<i(group+16);++t){int64_t strip=rel(group,20)+t*27;int nt=strips+t*35;copy(nt,strip,27);put(nt+23,int(rel(strip,23)-nt));}
      }
     }
    }
   }
  }
  return Reader(out.data(),out.size()).validate(true);
 }
};
// Empty output means the input is already native. Invalid data is rejected.
inline bool Normalize(const void *data,size_t bytes,std::vector<unsigned char> &out)
{
 out.clear();Reader reader(data,bytes);if(reader.validate(true))return true;
 return reader.validate(false) && reader.convert(out);
}
}
