#pragma once
#include <unordered_map>
#include <limits>

// Weld exact marching-cubes vertices across all slabs, then simplify the
// complete surface. Fit new vertices to the surviving feature planes.
namespace simplify {
using hull::V;
using Id=unsigned;
constexpr Id none=~0u;
double dot(V a,V b){return double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z;}
V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
struct Hash {
 size_t operator()(V v)const{
  std::hash<float> h;
  return h(v.x)^(h(v.y)*0x9e3779b9u)^(h(v.z)*0x85ebca6bu);
 }
};
struct Equal {bool operator()(V a,V b)const{return a.x==b.x&&a.y==b.y&&a.z==b.z;}};
struct Face {Id v[3];};
struct Quadric {
 // Sum of squared distances to the original incident face planes.
 double xx=0,xy=0,xz=0,xw=0,yy=0,yz=0,yw=0,zz=0,zw=0,ww=0;
 void add(const Quadric& q){
  xx+=q.xx;xy+=q.xy;xz+=q.xz;xw+=q.xw;yy+=q.yy;yz+=q.yz;
  yw+=q.yw;zz+=q.zz;zw+=q.zw;ww+=q.ww;
 }
 // Solve in a local frame, with a weak midpoint prior for flat patches
 // and ridges. Well-constrained corners converge to the plane intersection.
 V optimum(V a,V b)const{
  V m=(a+b)*.5f,d=b-a;
  double reg=1.e-5*(xx+yy+zz)+1.e-12;
  double X=xx+reg,Y=yy+reg,Z=zz+reg;
  double u=Y*Z-yz*yz,v=xz*yz-xy*Z,w=xy*yz-xz*Y;
  double det=X*u+xy*v+xz*w;
  if(det<=0)return m;
  double gx=xx*m.x+xy*m.y+xz*m.z+xw;
  double gy=xy*m.x+yy*m.y+yz*m.z+yw;
  double gz=xz*m.x+yz*m.y+zz*m.z+zw;
  double r=X*Z-xz*xz,s=xy*xz-X*yz,t=X*Y-xy*xy;
  V offset{float((u*gx+v*gy+w*gz)/det),float((v*gx+r*gy+s*gz)/det),float((w*gx+s*gy+t*gz)/det)};
  if(dot(offset,offset)<=.49*dot(d,d))return m-offset;
  // Constrain an extrapolated optimum to the original edge.
  double denom=d.x*(X*d.x+xy*d.y+xz*d.z)+d.y*(xy*d.x+Y*d.y+yz*d.z)+d.z*(xz*d.x+yz*d.y+Z*d.z);
  return denom>0?m-d*float(std::clamp((gx*d.x+gy*d.y+gz*d.z)/denom,-.5,.5)):m;
 }
 double cost(V p)const{
  double x=p.x,y=p.y,z=p.z;
  return std::max(0.,x*(xx*x+2*(xy*y+xz*z+xw))+y*(yy*y+2*(yz*z+yw))+z*(zz*z+2*zw)+ww);
 }
};
struct Candidate {double cost=std::numeric_limits<double>::max();Id from=none,to=none;V position={};};
struct Mesh {
 std::unordered_map<V,Id,Hash,Equal> ids;
 std::vector<V> points;
 std::vector<Face> faces;
 std::vector<Quadric> planes;
 void append(){
  for(size_t i=0;i<hull::triangles.size();i+=3){
   Face f;
   for(int j=0;j<3;j++){
    V p=hull::triangles[i+j].p;
    auto entry=ids.emplace(p,Id(points.size()));
    if(entry.second)points.push_back(p);
    f.v[j]=entry.first->second;
   }
   faces.push_back(f);
  }
 }
 // Area normals suppress tiny marching-cubes slivers. Limit the displacement
 // per vertex and freeze sharp creases. Reject local orientation reversals.
 void smooth(float strength,float cap){
  struct Ring{V normal={},sum={};float area=0,minEdge=1.e20f,cosine=1;unsigned n=0;};
  std::vector<Ring> rings(points.size());
  for(auto f:faces){
   V a=points[f.v[0]],n=cross(points[f.v[1]]-a,points[f.v[2]]-a);
   float area=float(sqrt(dot(n,n)));
   for(int j=0;j<3;j++){
    auto i=f.v[j];auto& r=rings[i];V edge=points[f.v[(j+1)%3]]-points[i];
    r.normal=r.normal+n;r.area+=area;r.sum=r.sum+edge;r.n++;
    r.minEdge=std::min(r.minEdge,float(dot(edge,edge)));
   }
  }
  for(auto& r:rings)r.normal=r.normal*(1.f/std::max(1.e-20f,r.area));
  for(auto f:faces){
   V a=points[f.v[0]],n=cross(points[f.v[1]]-a,points[f.v[2]]-a);
   n=n*float(1./std::max(1.e-20,sqrt(dot(n,n))));
   for(Id i:f.v)rings[i].cosine=std::min(rings[i].cosine,float(dot(n,rings[i].normal)));
  }
  for(Id i=0;i<points.size();i++){
   auto& r=rings[i];
   float weight=std::clamp((r.cosine-.77f)/.20f,0.f,1.f);
   V shift=r.sum*(strength*weight/std::max(1u,r.n));
   float limit=std::min(cap,.28f*sqrtf(r.minEdge));
   r.sum=shift*std::min(1.f,limit/float(sqrt(dot(shift,shift)+1e-30)));
  }
  // Retire unsafe moves until every surviving triangle passes together.
  bool retry;
  do{
   retry=false;
   for(auto f:faces){
    auto a=f.v[0],b=f.v[1],c=f.v[2];
    V u=points[b]-points[a],v=points[c]-points[a],n=cross(u,v);
    V m=cross(u+(rings[b].sum-rings[a].sum),v+(rings[c].sum-rings[a].sum));
    if(dot(n,m)<.4*dot(n,n)){
     for(Id i:f.v)rings[i].sum={};
     retry=true;
    }
   }
  }while(retry);
  for(Id i=0;i<points.size();i++)points[i]=points[i]+rings[i].sum;
 }
 template<class Progress> void reduce(Id target,Progress progress){
  decltype(ids){}.swap(ids);
  Id original=Id(faces.size());
  if(original<=target)return;
  planes.resize(points.size());
  // Normal dispersion distinguishes flat runs from fibre ridges and
  // intersections of planes. Weight by area, not triangle count.
  struct Fan{V sum={};float area=0;};
  std::vector<Fan> fan(points.size());
  for(auto f:faces){
   V a=points[f.v[0]],n=cross(points[f.v[1]]-a,points[f.v[2]]-a);
   float area=float(sqrt(dot(n,n)));
   for(Id i:f.v){fan[i].sum=fan[i].sum+n;fan[i].area+=area;}
  }
  std::vector<float> feature(points.size());
  for(Id i=0;i<points.size();i++){
   auto& f=fan[i];
   feature[i]=float(std::clamp(1.-sqrt(dot(f.sum,f.sum))/std::max(1.e-20f,f.area),0.,1.));
  }
  std::vector<Fan>{}.swap(fan);
  for(auto f:faces){
   V a=points[f.v[0]],n=cross(points[f.v[1]]-a,points[f.v[2]]-a);
   double len=sqrt(dot(n,n));if(!len)continue;
   double x=n.x/len,y=n.y/len,z=n.z/len,w=-dot(a,n)/len;
   double weight=len*(1.+18.*std::min(.4f,feature[f.v[0]]+feature[f.v[1]]+feature[f.v[2]]));
   Quadric q{weight*x*x,weight*x*y,weight*x*z,weight*x*w,weight*y*y,weight*y*z,weight*y*w,weight*z*z,weight*z*w,weight*w*w};
   for(Id i:f.v)planes[i].add(q);
  }
  std::vector<Id> begin,adjacent,mark,remap;
  std::vector<unsigned char> locked;
  std::vector<Candidate> best;
  while(faces.size()>target+1){
   progress(original,Id(faces.size()));
   Id count=Id(points.size());
   begin.assign(count+1,0);best.assign(count,{});
   for(auto f:faces)for(Id i:f.v)begin[i+1]++;
   for(Id i=1;i<=count;i++)begin[i]+=begin[i-1];
   auto cursor=begin;
   adjacent.resize(faces.size()*3);
   for(Id i=0;i<faces.size();i++){
    auto f=faces[i];
    for(int j=0;j<3;j++){
     Id a=f.v[j],b=f.v[(j+1)%3];
     adjacent[cursor[a]++]=i;
     if(a>b)continue;
     V d=points[a]-points[b];
     Quadric q=planes[a];q.add(planes[b]);
     V p=q.optimum(points[a],points[b]);
     double err=q.cost(p);
     for(auto pos:{points[a],points[b]}){
      double cost=q.cost(pos);
      if(cost<err){p=pos;err=cost;}
     }
     double cost=err+dot(d,d)*(q.xx+q.yy+q.zz)*.000015;
     if(cost<best[a].cost)best[a]={cost,a,b,p};
     if(cost<best[b].cost)best[b]={cost,b,a,p};
    }
   }
   std::sort(best.begin(),best.end(),[](const auto& a,const auto& b){return a.cost!=b.cost?a.cost<b.cost:a.from<b.from;});
   locked.assign(count,0);mark.assign(count,none);remap.resize(count);
   for(Id i=0;i<count;i++)remap[i]=i;
   Id collapsed=0;
   for(auto candidate:best){
    Id a=candidate.from,b=candidate.to;
    if(a==none || faces.size()-2*collapsed<=target+1)break;
    if(locked[a]||locked[b])continue;
    // On a closed two-manifold the only common neighbours must be
    // the two opposite vertices. Reject tetrahedral caps and face flips.
    if(begin[a+1]-begin[a]==3 && begin[b+1]-begin[b]==3)continue;
    bool safe=true;int shared=0,common=0;
    for(Id j=begin[a];j<begin[a+1];j++){
     Face f=faces[adjacent[j]];
     int k=0;while(f.v[k]!=a)k++;
     Id u=f.v[(k+1)%3],v=f.v[(k+2)%3];
     mark[u]=mark[v]=a;
     if(u==b||v==b){shared++;continue;}
     V n=cross(points[u]-points[a],points[v]-points[a]);
     V m=cross(points[u]-candidate.position,points[v]-candidate.position);
     double cosine=dot(n,m);
     if(cosine<=0 || cosine*cosine<.25*dot(n,n)*dot(m,m)){safe=false;break;}
    }
    if(!safe||shared!=2)continue;
    for(Id j=begin[b];j<begin[b+1];j++){
     Face f=faces[adjacent[j]];
     int k=0;while(f.v[k]!=b)k++;
     Id u=f.v[(k+1)%3],v=f.v[(k+2)%3];
     if(mark[u]==a)common++;
     if(u==a||v==a)continue;
     V n=cross(points[u]-points[b],points[v]-points[b]);
     V m=cross(points[u]-candidate.position,points[v]-candidate.position);
     double cosine=dot(n,m);
     if(cosine<=0 || cosine*cosine<.25*dot(n,n)*dot(m,m)){safe=false;break;}
    }
    if(!safe||common!=2)continue;
    for(Id q:{a,b})for(Id j=begin[q];j<begin[q+1];j++)
     for(Id p:faces[adjacent[j]].v)locked[p]=1;
    points[b]=candidate.position;remap[a]=b;planes[b].add(planes[a]);collapsed++;
   }
   if(!collapsed)break;
   Id kept=0;
   for(auto f:faces){
    for(auto& i:f.v)i=remap[i];
    if(f.v[0]!=f.v[1] && f.v[0]!=f.v[2] && f.v[1]!=f.v[2])faces[kept++]=f;
   }
   faces.resize(kept);
   Id next=0;
   for(Id i=0;i<count;i++)if(remap[i]==i){
    points[next]=points[i];planes[next]=planes[i];remap[i]=next++;
   }
   points.resize(next);planes.resize(next);
   for(auto& f:faces)for(auto& i:f.v)i=remap[i];
  }
 }
};
}
