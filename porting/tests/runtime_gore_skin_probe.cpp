#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
using uint8 = uint8_t;
template<class T> struct CUtlVector {
 std::vector<T> v;
 void SetCount(int n) { v.resize(n); }
 int Count() const { return static_cast<int>(v.size()); }
 T *Base() { return v.data(); }
 T &operator[](int i) { return v[i]; }
 const T &operator[](int i) const { return v[i]; }
};
struct Vector {
 float x=0,y=0,z=0;
 Vector &operator+=(const Vector &v) { x+=v.x;y+=v.y;z+=v.z;return *this; }
 Vector operator*(float s) const { return {x*s,y*s,z*s}; }
};
const Vector vec3_origin;
int MIN(int a,int b) { return std::min(a,b); }
struct matrix3x4_t { float m[3][4]; };
static uint64_t transforms;
void VectorTransform(const Vector &v,const matrix3x4_t &m,Vector &out) {
 ++transforms;
 out={v.x*m.m[0][0]+v.y*m.m[0][1]+v.z*m.m[0][2]+m.m[0][3],
      v.x*m.m[1][0]+v.y*m.m[1][1]+v.z*m.m[1][2]+m.m[1][3],
      v.x*m.m[2][0]+v.y*m.m[2][1]+v.z*m.m[2][2]+m.m[2][3]};
}
struct GetTriangles_Vertex_t {
 Vector m_Position;
 int m_NumBones, m_BoneIndex[4]; float m_BoneWeight[4];
};
struct GetTriangles_MaterialBatch_t {
 CUtlVector<GetTriangles_Vertex_t> m_Verts;
 CUtlVector<int> m_TriListIndices;
};
struct ProbeHdr { int numbones() const { return 4; } };
#include "runtime_gore_skin_production.inc"
int main() {
 std::mt19937 random(17);
 matrix3x4_t skin[4];
 for(auto &matrix:skin) for(auto &row:matrix.m) for(float &v:row) v=int(random()%200-100)*.01f;
 for(int vertexCount:{0,3,100,2000}) {
  GetTriangles_MaterialBatch_t mesh; mesh.m_Verts.SetCount(vertexCount);
  for(auto &v:mesh.m_Verts.v) {
   v.m_Position={float(random()%100),float(random()%100),float(random()%100)};
   v.m_NumBones=4;
   for(int k=0;k<4;++k) { v.m_BoneIndex[k]=k;v.m_BoneWeight[k]=.25f; }
  }
  const int indices=vertexCount ? 36000 : 0;
  mesh.m_TriListIndices.SetCount(indices);
  for(auto &index:mesh.m_TriListIndices.v) index=random()%vertexCount;
  std::vector<Vector> baseline,actual;
  transforms=0;
  auto start=std::chrono::steady_clock::now();
  for(int index:mesh.m_TriListIndices.v) baseline.push_back(TerrorBulletSurfaceVertex(mesh.m_Verts[index],skin,4));
  const auto oldTransforms=transforms;
  const double before=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  transforms=0;
  start=std::chrono::steady_clock::now();
  Optimized(mesh,skin,actual);
  const double after=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  assert(baseline.size()==actual.size());
  assert(actual.empty() || !memcmp(actual.data(),baseline.data(),actual.size()*sizeof(Vector)));
  assert(transforms<=uint64_t(vertexCount)*4 && transforms<=oldTransforms);
  std::printf("PASS: %d vertices/%d indices, transforms %llu -> %llu, isolated loop %.3f -> %.3f ms\n",
      vertexCount,indices,oldTransforms,transforms,before,after);
 }
}
