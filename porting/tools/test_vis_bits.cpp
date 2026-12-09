#include "../../utils/vvis/terror_vis_bits.h"
#include <vector>
#include <random>
#include <cstdio>
#include <chrono>
__declspec(noinline) int Scalar(const unsigned char *bits,int n)
{
 int count=0;
 for(int i=0;i<n;++i) if(bits[i>>3] & (1<<(i&7))) ++count;
 return count;
}
__declspec(noinline) int Optimized(const unsigned char *bits,int n) { return TerrorCountVisBits(bits,n); }
int main()
{
 std::mt19937 rng(12093); int cases=0;
 for(int n=0;n<10000;++n) for(int offset=0;offset<8;++offset)
 {
  std::vector<unsigned char> data((n+7)/8+8);
  for(auto &byte:data) byte=(unsigned char)rng();
  if(Scalar(data.data()+offset,n)!=Optimized(data.data()+offset,n))return 1;
  ++cases;
 }
 const int n=9236,iterations=100000;
 std::vector<unsigned char> data((n+7)/8,123);
 volatile int baseline=0,optimized=0;
 auto start=std::chrono::steady_clock::now();
 for(int i=0;i<iterations;++i) { data[0]=(unsigned char)i; baseline+=Scalar(data.data(),n); }
 auto middle=std::chrono::steady_clock::now();
 for(int i=0;i<iterations;++i) { data[0]=(unsigned char)i; optimized+=Optimized(data.data(),n); }
 auto end=std::chrono::steady_clock::now();
 printf("cases=%d scalar_ms=%.3f block_ms=%.3f equal=%d\n",cases,
  std::chrono::duration<double,std::milli>(middle-start).count(),
  std::chrono::duration<double,std::milli>(end-middle).count(),baseline==optimized);
 return baseline==optimized?0:2;
}
