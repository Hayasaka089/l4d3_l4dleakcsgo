#include "terror_vtx_compat.h"
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc,char **argv){int failed=0;for(int n=1;n<argc;++n){std::ifstream f(argv[n],std::ios::binary);std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),{}),out,again;bool ok=TerrorVtx::Normalize(b.data(),b.size(),out);if(ok&&!out.empty()){ok=TerrorVtx::Normalize(out.data(),out.size(),again)&&again.empty()&&std::memcmp(b.data(),out.data(),32)==0&&std::memcmp(b.data()+36,out.data()+36,b.size()-36)==0;}std::vector<unsigned char> bad=b;if(bad.size()>=36){int invalid=0x7fffffff;std::memcpy(bad.data()+32,&invalid,4);ok=ok&&!TerrorVtx::Normalize(bad.data(),bad.size(),again)&&!TerrorVtx::Normalize(b.data(),35,again);}std::cout<<(ok?"PASS ":"FAIL ")<<(out.empty()?"native ":"legacy-converted ")<<argv[n]<<"\n";if(!ok)++failed;}return failed?1:0;}
