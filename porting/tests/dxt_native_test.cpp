#include <cstdio>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include "bitmap/imageformat.h"
namespace ImageLoader { bool ConvertToDXT(const uint8*,ImageFormat,uint8*,ImageFormat,int,int,int,int); }
static void RGB565(unsigned v,int *c) { c[0]=((v>>11)&31)*255/31;c[1]=((v>>5)&63)*255/63;c[2]=(v&31)*255/31; }
static void Decode(const unsigned char *block,ImageFormat format,int pixel,int *rgba)
{
 const unsigned char *color=block+((format==IMAGE_FORMAT_DXT3 || format==IMAGE_FORMAT_DXT5)?8:0);
 unsigned first=color[0]|unsigned(color[1])<<8,second=color[2]|unsigned(color[3])<<8;int p[4][3];RGB565(first,p[0]);RGB565(second,p[1]);
 bool three=format==IMAGE_FORMAT_DXT1_ONEBITALPHA && first<=second;
 for(int c=0;c<3;++c){p[2][c]=three?(p[0][c]+p[1][c])/2:(2*p[0][c]+p[1][c])/3;p[3][c]=three?0:(p[0][c]+2*p[1][c])/3;}
 unsigned indices=color[4]|unsigned(color[5])<<8|unsigned(color[6])<<16|unsigned(color[7])<<24;unsigned index=(indices>>(pixel*2))&3;
 for(int c=0;c<3;++c)rgba[c]=p[index][c];rgba[3]=three && index==3?0:255;
 if(format==IMAGE_FORMAT_DXT3)rgba[3]=((block[pixel/2]>>((pixel&1)*4))&15)*17;
 if(format==IMAGE_FORMAT_DXT5)
 {
  int alpha[8]={block[0],block[1]};
  if(alpha[0]>alpha[1])for(int i=2;i<8;++i)alpha[i]=((8-i)*alpha[0]+(i-1)*alpha[1])/7;
  else {for(int i=2;i<6;++i)alpha[i]=((6-i)*alpha[0]+(i-1)*alpha[1])/5;alpha[6]=0;alpha[7]=255;}
  unsigned long long bits=0;for(int i=0;i<6;++i)bits|=static_cast<unsigned long long>(block[2+i])<<(8*i);
  rgba[3]=alpha[(bits>>(3*pixel))&7];
 }
}
int main()
{
 int cases=0;
 for(ImageFormat input:{IMAGE_FORMAT_RGBA8888,IMAGE_FORMAT_BGRA8888,IMAGE_FORMAT_RGB888})
 for(ImageFormat format:{IMAGE_FORMAT_DXT1,IMAGE_FORMAT_DXT1_ONEBITALPHA,IMAGE_FORMAT_DXT3,IMAGE_FORMAT_DXT5})
 for(auto size:{std::pair<int,int>(4,4),{1,1},{7,5},{8,4}})
 {
  int width=size.first,height=size.second,pixelBytes=input==IMAGE_FORMAT_RGB888?3:4,stride=width*pixelBytes+8;
  int blockBytes=format==IMAGE_FORMAT_DXT1 || format==IMAGE_FORMAT_DXT1_ONEBITALPHA?8:16,rowBytes=((width+3)/4)*blockBytes,outStride=rowBytes+9,rows=(height+3)/4;
  std::vector<unsigned char> src(stride*height,0xCE),dst(outStride*rows+32,0xA5);
  for(int y=0;y<height;++y)for(int x=0;x<width;++x)
  {unsigned char *p=src.data()+y*stride+x*pixelBytes;p[0]=input==IMAGE_FORMAT_BGRA8888?32:160;p[1]=64;p[2]=input==IMAGE_FORMAT_BGRA8888?160:32;if(pixelBytes==4)p[3]=((y*width+x)%16)*17;}
  if(!ImageLoader::ConvertImageFormat(src.data(),input,dst.data()+16,format,width,height,stride,outStride)){std::printf("conversion failed %d %d\n",input,format);return 1;}
  for(int y=0;y<height;++y)for(int x=0;x<width;++x)
  {
   int rgba[4];Decode(dst.data()+16+(y/4)*outStride+(x/4)*blockBytes,format,(y%4)*4+x%4,rgba);
   int alpha=pixelBytes==4?((y*width+x)%16)*17:255;
   if(format==IMAGE_FORMAT_DXT1)alpha=255;
   if(format==IMAGE_FORMAT_DXT1_ONEBITALPHA)alpha=alpha>=128?255:0;
   if(std::abs(rgba[3]-alpha)>(format==IMAGE_FORMAT_DXT5?20:0)){std::printf("alpha mismatch format=%d pixel=%d,%d actual=%d expected=%d\n",format,x,y,rgba[3],alpha);return 2;}
   if(alpha>0 && (std::abs(rgba[0]-160)>9 || std::abs(rgba[1]-64)>9 || std::abs(rgba[2]-32)>9)){std::printf("color mismatch format=%d rgb=%d,%d,%d\n",format,rgba[0],rgba[1],rgba[2]);return 3;}
  }
  for(int i=0;i<16;++i)if(dst[i]!=0xA5 || dst[dst.size()-1-i]!=0xA5)return 4;
  for(int row=0;row<rows;++row)for(int i=rowBytes;i<outStride;++i)if(dst[16+row*outStride+i]!=0xA5)return 5;
  ++cases;
 }
 unsigned char pixels[64]={0},output[16]={0};
 if(ImageLoader::ConvertToDXT(pixels,IMAGE_FORMAT_RGBA8888,output,IMAGE_FORMAT_DXT1,0,4,0,0))return 6;
 if(ImageLoader::ConvertToDXT(pixels,IMAGE_FORMAT_RGBA8888,output,IMAGE_FORMAT_DXT1,4,4,1,0))return 7;
 std::printf("PASS: %d DXT cases; RGBA/BGRA/RGB, one-bit/4-bit/interpolated alpha, partial blocks, row strides and guard bytes.\n",cases);
 return 0;
}
