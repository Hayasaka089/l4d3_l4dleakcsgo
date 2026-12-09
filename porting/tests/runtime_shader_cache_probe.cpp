// Exercises the production cache functions extracted by run_runtime_shader_cache_probe.py.
// The filesystem adapter keeps the probe independent of a running game/D3D device.
#define NOMINMAX
#include <windows.h>
#include <wincrypt.h>
#include <d3dx9.h>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <vector>
#include <string>
#include <fstream>
#include <filesystem>
#include <chrono>
using uint8 = uint8_t;
using uint32 = uint32_t;
namespace fs = std::filesystem;
constexpr int MD5_DIGEST_LENGTH = 16, FCVAR_ARCHIVE = 0;
struct MD5Context_t { HCRYPTPROV provider; HCRYPTHASH hash; };
void MD5Init(MD5Context_t *c) {
 assert(CryptAcquireContextA(&c->provider, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT));
 assert(CryptCreateHash(c->provider, CALG_MD5, 0, 0, &c->hash));
}
void MD5Update(MD5Context_t *c, const unsigned char *p, unsigned n) {
 assert(CryptHashData(c->hash, p, n, 0));
}
void MD5Final(unsigned char *out, MD5Context_t *c) {
 DWORD n = 16; assert(CryptGetHashParam(c->hash, HP_HASHVAL, out, &n, 0));
 CryptDestroyHash(c->hash); CryptReleaseContext(c->provider, 0);
}
uint32 CRC32_ProcessSingleBuffer(const void *p, int size) {
 uint32 crc = ~0u;
 for (int i=0; i<size; ++i) {
  crc ^= static_cast<const uint8 *>(p)[i];
  for (int bit=0; bit<8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u-(crc&1)));
 }
 return ~crc;
}
int Q_strlen(const char *s) { return static_cast<int>(strlen(s)); }
int Q_snprintf(char *out, int n, const char *fmt, ...) {
 va_list args; va_start(args, fmt); int r=vsnprintf(out,n,fmt,args); va_end(args); return r;
}
void Q_ExtractFilePath(const char *p, char *out, int n) {
 Q_snprintf(out,n,"%s/", fs::path(p).parent_path().string().c_str());
}
bool Q_IsAbsolutePath(const char *p) { return fs::path(p).is_absolute(); }
void Q_ComposeFileName(const char *base, const char *name, char *out, int n) {
 Q_snprintf(out,n,"%s", (fs::path(base)/name).string().c_str());
}
void Msg(const char *fmt, ...) { va_list a; va_start(a,fmt); vprintf(fmt,a); va_end(a); }
#define CON_COMMAND(name, help) void name()
struct ConVar {
 bool enabled = true;
 ConVar(const char *,const char *,int,const char *) {}
 bool GetBool() const { return enabled; }
};
struct CUtlBuffer {
 enum { TEXT_BUFFER = 1 };
 std::vector<uint8> bytes;
 CUtlBuffer(int=0,int=0,int=0) {}
 void *Base() { return bytes.data(); }
 int TellPut() const { return static_cast<int>(bytes.size()); }
 int TellMaxPut() const { return TellPut(); }
 void Put(const void *p, int n) {
  const auto *b=static_cast<const uint8 *>(p); bytes.insert(bytes.end(),b,b+n);
 }
};
struct ProbeFileSystem {
 int Size(const char *p, const char *) {
  std::error_code ec; auto n=fs::file_size(p,ec); return ec ? -1 : static_cast<int>(n);
 }
 bool ReadFile(const char *p,const char *,CUtlBuffer &b) {
  std::ifstream f(p,std::ios::binary); if(!f) return false;
  b.bytes.assign(std::istreambuf_iterator<char>(f),{}); return !f.bad();
 }
 bool WriteFile(const char *p,const char *,CUtlBuffer &b) {
  std::ofstream f(p,std::ios::binary); f.write(static_cast<char *>(b.Base()),b.TellPut()); return bool(f);
 }
 void CreateDirHierarchy(const char *p,const char *) { fs::create_directories(p); }
} probeFileSystem;
ProbeFileSystem *g_pFullFileSystem = &probeFileSystem;
#include "runtime_shader_cache_production.inc"

static void Write(const char *p,const char *text) { std::ofstream(p) << text; }
int main() {
 // A fresh per-run working directory prevents a previous run masking a miss.
 fs::path work=fs::current_path()/std::to_string(GetCurrentProcessId());
 fs::create_directories(work); fs::current_path(work);
 HMODULE compiler=LoadLibraryA("D3DCompiler_43.dll"); assert(compiler);
 Write("constant.h","#define BASE_COLOR float4(0.2,0.3,0.4,1)\n");
 Write("probe.fxc","#include \"constant.h\"\nfloat4 main():COLOR { return BASE_COLOR * SCALE; }\n");
 const std::string file=fs::absolute("probe.fxc").string();
 D3DXMACRO defs[]={{"SCALE","1"},{nullptr,nullptr}};
 char path[MAX_PATH], changed[MAX_PATH]; LPD3DXBUFFER shader=nullptr, errors=nullptr, hit=nullptr;
 assert(!TerrorReadShaderCache(file.c_str(),defs,"ps_3_0",true,path,sizeof(path),&hit));
 auto start=std::chrono::steady_clock::now();
 CDxInclude includes(file.c_str());
 HRESULT hr=D3DXCompileShaderFromFileA(file.c_str(),defs,&includes,"main","ps_3_0",0,&shader,&errors,nullptr);
 if(errors) { std::printf("%s\n",static_cast<char *>(errors->GetBufferPointer())); errors->Release(); }
 assert(SUCCEEDED(hr) && shader);
 double compileMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 TerrorWriteShaderCache(path,shader);
 start=std::chrono::steady_clock::now();
 for(int i=0;i<50;++i) {
  assert(TerrorReadShaderCache(file.c_str(),defs,"ps_3_0",true,changed,sizeof(changed),&hit));
  assert(hit->GetBufferSize()==shader->GetBufferSize());
  assert(!memcmp(hit->GetBufferPointer(),shader->GetBufferPointer(),shader->GetBufferSize()));
  hit->Release(); hit=nullptr;
 }
 double hitMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/50;
 defs[0].Definition="2";
 assert(!TerrorReadShaderCache(file.c_str(),defs,"ps_3_0",true,changed,sizeof(changed),&hit));
 assert(strcmp(path,changed)); defs[0].Definition="1";
 Write("constant.h","#define BASE_COLOR float4(0.8,0.3,0.4,1)\n");
 assert(!TerrorReadShaderCache(file.c_str(),defs,"ps_3_0",true,changed,sizeof(changed),&hit));
 assert(strcmp(path,changed));
 Write("constant.h","#define BASE_COLOR float4(0.2,0.3,0.4,1)\n");
 assert(!TerrorReadShaderCache(file.c_str(),defs,"ps_2_b",true,changed,sizeof(changed),&hit));
 assert(strcmp(path,changed));
 CUtlBuffer good; assert(g_pFullFileSystem->ReadFile(path,nullptr,good));
 // Truncation, bit corruption, and inconsistent size all fall back to compilation.
 for(int mode=0;mode<3;++mode) {
  CUtlBuffer broken=good;
  if(mode==0) broken.bytes.resize(10);
  if(mode==1) broken.bytes.back()^=0x80;
  if(mode==2) broken.bytes[4]^=0x40;
  assert(g_pFullFileSystem->WriteFile(path,nullptr,broken));
  assert(!TerrorReadShaderCache(file.c_str(),defs,"ps_3_0",true,changed,sizeof(changed),&hit));
 }
 TerrorWriteShaderCache(path,shader);
 mat_terror_shader_disk_cache.enabled=false;
 assert(!TerrorReadShaderCache(file.c_str(),defs,"ps_3_0",true,changed,sizeof(changed),&hit));
 assert(!changed[0]);
 shader->Release(); FreeLibrary(compiler);
 std::printf("PASS: byte-identical hits, defines/include/profile invalidation, corrupt/truncated cache, disabled fallback\n");
 std::printf("Probe only: compile %.3f ms, cached read including preprocessing %.3f ms\n",compileMs,hitMs);
}
