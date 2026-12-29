#pragma once
#include "maker_process.hpp"
namespace maker {
constexpr int vw=416,vh=554;
struct Camera{
 V origin{};
 float span=1,yaw=0,pitch=0,zoom=1,panX=0,panY=0;
 void fitAll(const std::vector<Part>& parts){
  *this=Camera{};if(parts.empty())return;
  V lo=parts[0].source.front(),hi=lo;
  for(auto& part:parts)for(V v:part.source){lo=low(lo,v);hi=high(hi,v);}
  origin=(lo+hi)*.5f;V d=hi-lo;
  if(d.z<std::min(d.x,d.y))pitch=1.57079633f;
  else if(d.x<d.y)yaw=1.57079633f;
  span=std::max(fabsf(cosf(yaw))*d.x+fabsf(sinf(yaw))*d.y,
   (pitch?d.y:d.z)*float(vw)/vh);
 }
 V project(V a)const{
  V p=a-origin;
  float u=p.x*cosf(yaw)-p.y*sinf(yaw),v=p.y*cosf(yaw)+p.x*sinf(yaw);
  float k=vw*.87f*zoom/span;
  return {vw*.5f+panX+k*u,vh*.5f+panY-k*(p.z*cosf(pitch)+v*sinf(pitch)),
    k*(p.z*sinf(pitch)-v*cosf(pitch))};
 }
};
struct View{
 std::vector<unsigned> pixels;
 std::vector<int> ids;
 void draw(const std::vector<Part>& pieces,const Camera& cam,int selected,bool finished){
  constexpr int rw=2*vw,rh=2*vh;
  std::vector<unsigned> colorBuffer(rw*rh,0xebecec);std::vector<int> pickBuffer(rw*rh,-1);std::vector<float> depth(rw*rh,-FLT_MAX);
  for(int index=0;index<int(pieces.size());index++){
   auto& part=pieces[index];bool ready=finished&&!part.result.empty();
   auto& mesh=ready?part.result:part.source;
   for(size_t i=0;i<mesh.size();i+=3){
    V a=cam.project(mesh[i])*2.f,b=cam.project(mesh[i+1])*2.f,c=cam.project(mesh[i+2])*2.f;
    V lo=low(a,low(b,c)),hi=high(a,high(b,c));if(lo.x>=rw||hi.x<0||lo.y>=rh||hi.y<0)continue;
    V n=cross(b-a,c-a);if(fabsf(n.z)<1e-8f)continue;
    V normal=unit(n)*(n.z<0?-1.f:1.f);
    float diffuse=std::max(0.f,float(dot(normal,{-.54f,-.65f,.53f})));
    int g=int(69+160*diffuse+23*normal.z);
    if(finished&&!ready)g=213;
    unsigned color=index==selected?(unsigned(g*.65f)<<16)|(unsigned(g*.95f)<<8)|g:g*0x010101;
    for(int y=std::max(0,int(lo.y));y<=std::min(rh-1,int(hi.y));y++){
     for(int x=std::max(0,int(lo.x));x<=std::min(rw-1,int(hi.x));x++){
      V q{x+.5f-a.x,y+.5f-a.y,0};float u=cross(q,c-a).z/n.z,v=cross(b-a,q).z/n.z;
      if(u<0||v<0||u+v>1)continue;
      int k=y*rw+x;float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
      if(z>depth[k]){depth[k]=z;pickBuffer[k]=index;colorBuffer[k]=color;}
     }
    }
   }
  }
  for(int k=rw;k<rw*(rh-1);k++)if(pickBuffer[k]==selected&&selected>=0&&
   (pickBuffer[k-1]!=selected||pickBuffer[k+1]!=selected||pickBuffer[k+rw]!=selected||pickBuffer[k-rw]!=selected))colorBuffer[k]=0x186171;
  pixels.resize(vw*vh);ids.resize(vw*vh);
  for(int j=0;j<vw*vh;j++){
   int k=2*(j%vw)+2*rw*(j/vw);
   unsigned a=colorBuffer[k],b=colorBuffer[k+1],c=colorBuffer[k+rw],d=colorBuffer[k+rw+1];
   auto avg=[&](unsigned mask){return ((((a&mask)+(b&mask)+(c&mask)+(d&mask))>>2)&mask);};
   pixels[j]=avg(0xff00ff)|avg(0xff00);
   ids[j]=pickBuffer[k];
  }
 }
 void paint(HDC dc,int x,int y){
  BITMAPINFO b{};auto& h=b.bmiHeader;h.biSize=sizeof(h);h.biWidth=vw;h.biHeight=-vh;h.biPlanes=1;h.biBitCount=32;
  SetDIBitsToDevice(dc,x,y,vw,vh,0,0,0,vh,pixels.data(),&b,DIB_RGB_COLORS);
 }
};
}
