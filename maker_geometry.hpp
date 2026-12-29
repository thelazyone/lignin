#pragma once
#include <array>
#include <numeric>
#include <random>
#include <DirectXPackedVector.h>

namespace maker {
using hull::V;
using simplify::dot;
using simplify::cross;
using Path=std::filesystem::path;
using Soup=std::vector<V>;
float len(V p){return float(sqrt(dot(p,p)));}
V unit(V a){return a*(1/std::max(1.e-24f,len(a)));}
V low(V a,V b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
V high(V a,V b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
struct Frame {
 V x,y,z,origin,size;
 V project(V a)const{return {float(dot(a,x)),float(dot(a,y)),float(dot(a,z))};}
 V world(V a)const{return origin+x*a.x+y*a.y+z*a.z;}
};
// Test face-aligned boxes, refining the best orientation about all three
// local axes. Bound the candidate count on dense, tessellated surfaces.
Frame fit(const Soup& pts){
 Frame best{};
 double volume=DBL_MAX;
 auto test=[&](V x,V z){
  V y=unit(cross(z,x));if(len(y)<.99f)return;
  Frame f{unit(cross(y,z)),y,unit(z)};
  V lo=f.project(pts.front()),hi=lo;
  for(V p:pts){
   V q=f.project(p);lo=low(lo,q);hi=high(hi,q);
   V d=hi-lo;if(double(d.x)*d.y*d.z>=volume)return;
  }
  f.size=hi-lo;f.origin=f.world((lo+hi)*.5f);
  best=f;volume=double(f.size.x)*f.size.y*f.size.z;
 };
 test({1,0,0},{0,0,1});
 size_t count=pts.size()/3,trials=std::min(count,std::max<size_t>(16,12000000/pts.size()));
 for(size_t i=0;i<trials;i++){
  auto t=&pts[3*(count*i/trials)];
  V n=unit(cross(t[1]-t[0],t[2]-t[0]));
  if(len(n)<.99f)continue;
  for(int j=0;j<3;j++)test(unit(t[(j+1)%3]-t[j]),n);
 }
 for(float angle=.15f;angle>.0001f;angle*=.5f)for(int sign:{-1,1}){
  float k=sign*angle;
  test(best.x+best.y*k,best.z);test(best.x,best.z+best.y*k);test(best.x,best.z+best.x*k);
 }
 if(!(volume>0 && std::isfinite(volume)))throw std::runtime_error("A part has no solid volume.");
 std::array<std::pair<float,V>,3> a={{{best.size.x,best.x},{best.size.y,best.y},{best.size.z,best.z}}};
 std::stable_sort(a.begin(),a.end(),[](auto l,auto r){return l.first<r.first;});
 auto positive=[](V v){float m=std::max({fabsf(v.x),fabsf(v.y),fabsf(v.z)});
  return v*((fabsf(v.z)==m?v.z:fabsf(v.x)==m?v.x:v.y)<0?-1.f:1.f);};
 V x=positive(a[1].second),z=positive(a[2].second);
 return {x,unit(cross(z,x)),z,best.origin,{a[1].first,a[0].first,a[2].first}};
}
std::vector<Soup> readParts(const Path& file){
 std::ifstream in(file,std::ios::binary|std::ios::ate);
 if(!in || in.tellg()<15 || in.tellg()>256*1024*1024)throw std::runtime_error("Cannot read STL or file exceeds 256 MB.");
 auto bytes=in.tellg();unsigned n=0;
 in.seekg(80);in.read((char*)&n,4);
 Soup pts;
 if(84ull+50ull*n==uint64_t(bytes)){
  pts.resize(3*n);
  for(unsigned i=0;i<n;i++){in.ignore(12);in.read((char*)&pts[3*i],36);in.ignore(2);}
  if(!in)throw std::runtime_error("Truncated STL.");
 }else{
  in.clear();in.seekg(0);std::string word;
  while(in>>word)if(word=="vertex"){
   V p;if(!(in>>p.x>>p.y>>p.z))throw std::runtime_error("Invalid ASCII STL.");
   pts.push_back(p);
  }
 }
 if(pts.empty()||pts.size()%3)throw std::runtime_error("No complete STL triangles found.");
 for(V p:pts)if(!std::isfinite(len(p)))throw std::runtime_error("Invalid STL vertex.");
 // Edge connectivity keeps two solids that touch at one corner separate.
 std::unordered_map<V,unsigned,simplify::Hash,simplify::Equal> ids;
 std::unordered_map<uint64_t,int> edge;
 std::vector<int> parent(pts.size()/3,-1);
 auto root=[&](int i){while(parent[i]>=0){if(parent[parent[i]]>=0)parent[i]=parent[parent[i]];i=parent[i];}return i;};
 for(int i=0;i<int(parent.size());i++){
  unsigned v[3];for(int j=0;j<3;j++)v[j]=ids.emplace(pts[3*i+j],unsigned(ids.size())).first->second;
  for(int j=0;j<3;j++){
   unsigned a=v[j],b=v[(j+1)%3];if(a==b)continue;
   uint64_t k=(uint64_t(std::min(a,b))<<32)|std::max(a,b);
   auto it=edge.emplace(k,i);
   if(!it.second){
    if(it.first->second<0)throw std::runtime_error("A non-manifold STL edge joins more than two faces.");
    int l=root(i),r=root(it.first->second);it.first->second=-1;
    if(l!=r){if(parent[l]>parent[r])std::swap(l,r);parent[l]+=parent[r];parent[r]=l;}
   }
  }
 }
 for(auto& e:edge)if(e.second>=0)throw std::runtime_error("Open STL surface. Maker needs closed solids.");
 std::unordered_map<int,size_t> index;std::vector<Soup> out;
 for(int i=0;i<int(parent.size());i++){
  size_t j=index.emplace(root(i),out.size()).first->second;
  if(j==out.size())out.emplace_back();
  out[j].insert(out[j].end(),pts.begin()+3*i,pts.begin()+3*i+3);
 }
 return out;
}
enum {Coverage,Peels,Erosion,Wear,Cuts,Depth,Run,Spread,ParamCount};
using Values=std::array<int,ParamCount>;
Values defaults(const Settings& s){
 auto pct=[](float v){return int(roundf(v*100));};
 return {95,int(s.passes),pct(s.wear[0]),pct(s.wear[2]),int(s.scars[0]),pct(s.scars[1]),pct(s.scars[2]),pct(s.scars[4])};
}
struct Part{
 Soup source,result;
 Frame frame;
 int seed=0;
 Values local{};
 std::array<bool,ParamCount> custom{};
 bool dirty=true;
 Values values(Values global)const{
  for(int i=0;i<ParamCount;i++)if(custom[i])global[i]=local[i];
  return global;
 }
};
struct Stock {V offset;float radius;};
// Project the union of triangles onto the cross section, recording covered
// cells only once. Each cell has a limiting translation along a seeded ray.
Stock place(const Soup& p,V size,int coverage,const Settings& s){
 float radius=1.35f*hypotf(size.x,size.y);
 float a=3.14159265f*s.variation(4201);
 V dir{cosf(a),sinf(a),0};
 auto reach=[&](V v){
  float across=v.x*dir.y-v.y*dir.x;
  return sqrtf(radius*radius-across*across)-float(dot(dir,v));
 };
 float full=radius*2;for(V v:p)full=std::min(full,reach(v));
 float limit=full;
 if(coverage<100){
  const int N=192;
  std::vector<char> mask(N*N);
  auto grid=[&](V v){return V{N*(v.x/size.x+.5f),N*(v.y/size.y+.5f),0};};
  for(size_t i=0;i<p.size();i+=3){
   V a=grid(p[i]),b=grid(p[i+1]),c=grid(p[i+2]),lo=low(a,low(b,c)),hi=high(a,high(b,c));
   float area=cross(b-a,c-a).z;if(fabsf(area)<1e-8f)continue;
   for(int y=std::max(0,int(lo.y));y<std::min(N,int(hi.y)+1);y++)
    for(int x=std::max(0,int(lo.x));x<std::min(N,int(hi.x)+1);x++){
     if(mask[y*N+x])continue;
     V q{x+.5f,y+.5f,0};
     if(cross(b-a,q-a).z*area>=0 && cross(c-b,q-b).z*area>=0 && cross(a-c,q-c).z*area>=0)mask[y*N+x]=1;
    }
  }
  std::vector<float> thresholds;
  for(int i=0;i<N*N;i++)if(mask[i]){
   float t=radius*2;
   for(int x:{0,1})for(int y:{0,1})
    t=std::min(t,reach({((i%N+x)/float(N)-.5f)*size.x,((i/N+y)/float(N)-.5f)*size.y,0}));
   thresholds.push_back(t);
  }
  if(!thresholds.empty()){
   auto q=thresholds.begin()+thresholds.size()*(100-coverage)/100;
   std::nth_element(thresholds.begin(),q,thresholds.end());limit=std::max(full,*q);
  }
 }
 float u=.5f+.5f*s.variation(4202);
 float r=u<.55f?full*sqrtf(u/.55f):full+(limit-full)*(u-.55f)/.45f;
 return {dir*r,radius};
}
}
