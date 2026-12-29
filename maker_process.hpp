#pragma once
#include "maker_geometry.hpp"

namespace maker {
// Signed distance in a narrow band. Use exact point-to-triangle distance
// near surfaces and a half-open parity scan along each column for the sign.
std::vector<float> voxelize(const Soup& pts,int w,int d,float step,float band){
 int plane=w*w;
 std::vector<float> field(size_t(plane)*d,band);
 std::vector<unsigned char> flips(field.size());
 V mid{(w-1)*.5f,(w-1)*.5f,(d-1)*.5f};
 auto segment=[](V q,V e){return len(q-e*std::clamp(float(dot(q,e)/dot(e,e)),0.f,1.f));};
 for(size_t i=0;i<pts.size();i+=3){
  V a=pts[i],b=pts[i+1],c=pts[i+2];
  V ab=b-a,bc=c-b,ca=a-c,n=unit(cross(ab,bc));
  if(len(n)<.9f)continue;
  V lo=low(a,low(b,c))*(1/step)+mid,hi=high(a,high(b,c))*(1/step)+mid;
  float pad=band/step;
  V u=cross(n,ab),v=cross(n,bc),t=cross(n,ca);
  for(int y=std::max(0,int(lo.y-pad));y<=std::min(w-1,int(hi.y+pad));y++)
   for(int x=std::max(0,int(lo.x-pad));x<=std::min(w-1,int(hi.x+pad));x++){
    V p{(x-mid.x)*step,(y-mid.y)*step,0};
    int j=y*w+x;
    float start=lo.z-pad,stop=hi.z+pad;
    if(fabsf(n.z)>1e-8f){
     float z=mid.z-float(dot(p-a,n))/(n.z*step);
     start=std::max(start,z-pad/fabsf(n.z));stop=std::min(stop,z+pad/fabsf(n.z));
     auto edge=[&](V l,V r){
      if(n.z<0)std::swap(l,r);
      double e=(double(r.x)-l.x)*(double(p.y)-l.y)-(double(r.y)-l.y)*(double(p.x)-l.x);
      return e>0 || (e==0 && (r.y>l.y || (r.y==l.y && r.x<l.x)));
     };
     if(edge(a,b)&&edge(b,c)&&edge(c,a)){
      int k=int(ceilf(z));if(k>=0&&k<d)flips[j+k*plane]^=1;
     }
    }
    for(int k=std::max(0,int(ceilf(start)));k<=std::min(d-1,int(stop));k++){
     p.z=(k-mid.z)*step;
     auto& f=field[j+k*plane];float dist=fabsf(float(dot(p-a,n)));if(dist>=f)continue;
     if(dot(p-a,u)<0||dot(p-b,v)<0||dot(p-c,t)<0)
      dist=std::min({segment(p-a,ab),segment(p-b,bc),segment(p-c,ca)});
     f=std::min(f,dist);
    }
   }
 }
 for(int j=0;j<plane;j++){
  bool inside=false;
  for(int k=j;k<int(field.size());k+=plane){inside^=flips[k]!=0;if(inside)field[k]=-field[k];}
  if(inside)throw std::runtime_error("Unpaired surface crossing. Check STL for holes.");
 }
 return field;
}
// Anchor each strike on the actual outline at its height, including sloping
// or curved edges. Limit the depth on narrow parts so cuts do not bisect them.
void strikes(const Soup& p,V size,V offset){
 for(int i=0;i<int(cfg.scars[0]);i++){
  auto m=cfg.slashes[i],anchor=cfg.anchors[i];
  V dir{m[0],m[1],0},hit{};
  float z=(m[2]/cfg.length-.5f)*size.z;
  m[2]=z+cfg.weatherCentre;
  float nearSide=-FLT_MAX,farSide=FLT_MAX;
  for(size_t j=0;j<p.size();j+=3)for(int e=0;e<3;e++){
   V a=p[j+e],b=p[j+(e+1)%3];if((a.z>z)==(b.z>z))continue;
   V q=a+(b-a)*((z-a.z)/(b.z-a.z));
   float r=float(dot(q,dir));farSide=std::min(farSide,r);
   if(r>nearSide){nearSide=r;hit=q;}
  }
  if(nearSide<farSide){m[2]=-1e8f;continue;}
  V q=offset+hit-dir*std::min(anchor[0],.42f*(nearSide-farSide));
  anchor[0]=q.x;anchor[1]=q.y;
 }
}
void initMaker(){
 ::init();
 ComPtr<ID3DBlob> code;
 check(D3DReadFileToBlob(session::location(L"maker.cso").c_str(),&code));
 check(dev->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,seedCS.ReleaseAndGetAddressOf()));
}
void age(int w,int d,std::vector<float>& values){
 D3D11_TEXTURE3D_DESC desc{};
 desc.Width=desc.Height=w;desc.Depth=d;desc.MipLevels=1;desc.Format=DXGI_FORMAT_R32_FLOAT;
 desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 D3D11_SUBRESOURCE_DATA data{values.data(),UINT(w*4),UINT(w*w*4)};
 ComPtr<ID3D11Texture3D> input,read;
 ComPtr<ID3D11ShaderResourceView> view;
 check(dev->CreateTexture3D(&desc,&data,&input));check(dev->CreateShaderResourceView(input.Get(),nullptr,&view));
 ctx->CSSetShaderResources(3,1,view.GetAddressOf());
 ageStock(w);
 ID3D11ShaderResourceView* none=nullptr;ctx->CSSetShaderResources(3,1,&none);
 input.Reset();view.Reset();
 desc.Format=DXGI_FORMAT_R16G16_FLOAT;desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 check(dev->CreateTexture3D(&desc,nullptr,&read));
 ComPtr<ID3D11Resource> result;
 maps[(int(cfg.passes)+int(cfg.pitRadius>0&&cfg.passes>0))%2]->GetResource(&result);
 ctx->CopyResource(read.Get(),result.Get());
 D3D11_MAPPED_SUBRESOURCE m{};check(ctx->Map(read.Get(),0,D3D11_MAP_READ,0,&m));
 for(int z=0;z<d;z++)for(int y=0;y<w;y++){
  auto row=(unsigned short*)((char*)m.pData+z*m.DepthPitch+y*m.RowPitch);
  for(int x=0;x<w;x++)values[(z*w+y)*w+x]=DirectX::PackedVector::XMConvertHalfToFloat(row[x*2]);
 }
 ctx->Unmap(read.Get(),0);
}
// A deep pit can leave a disconnected fleck or a sub-voxel cavity.
// Drop whole tiny shells, preserving substantial pieces separated by a cut.
void discardDust(simplify::Mesh& mesh){
 std::vector<unsigned> parent(mesh.points.size());
 std::iota(parent.begin(),parent.end(),0u);
 auto root=[&](unsigned v){
  while(parent[v]!=v){parent[v]=parent[parent[v]];v=parent[v];}
  return v;
 };
 for(auto& f:mesh.faces){
  auto i=root(f.v[0]);parent[root(f.v[1])]=i;parent[root(f.v[2])]=i;
 }
 std::vector<double> area(parent.size());
 for(auto& f:mesh.faces){
  auto a=mesh.points[f.v[0]],b=mesh.points[f.v[1]],c=mesh.points[f.v[2]];
  area[root(f.v[0])]+=len(cross(b-a,c-a));
 }
 double threshold=*std::max_element(area.begin(),area.end())*.001;
 mesh.faces.erase(std::remove_if(mesh.faces.begin(),mesh.faces.end(),
  [&](auto& f){return area[root(f.v[0])]<threshold;}),mesh.faces.end());
}
Soup generate(const Part& part,Settings base,Values settings,int percent,bool final){
 float scale=percent*.01f;
 V size=part.frame.size*(1/scale);
 Soup p;p.reserve(part.source.size());
 for(V q:part.source)p.push_back(part.frame.project(q-part.frame.origin)*(1/scale));
 cfg=base;cfg.spots[3]=float(part.seed);
 auto log=place(p,size,settings[Coverage],cfg);
 cfg.board[0]=log.offset.x;cfg.board[1]=log.offset.y;cfg.diameter=2*log.radius;
 cfg.length=size.z+2*log.radius;cfg.weatherCentre=cfg.length*.5f;
 cfg.trim[0]=cfg.sawn=cfg.inspect=0;cfg.enabled=cfg.weather=1;
 cfg.passes=float(settings[Peels]);cfg.wear[0]=settings[Erosion]*.01f;cfg.wear[2]=settings[Wear]*.01f;
 if(cfg.wear[2]==0)cfg.passes=0;
 cfg.scars[0]=float(settings[Cuts]);cfg.scars[1]=settings[Depth]*.01f;
 cfg.scars[2]=settings[Run]*.01f;cfg.scars[4]=settings[Spread]*.01f;
 cfg.updateLimbs();
 strikes(p,size,log.offset);
 float pitch=std::max({std::min(size.y/20,final?.085f:.17f),size.z/2010,size.x/768,.01f});
 int w=0,d=0;
 for(;;){
  w=8*int(ceilf(size.x/(8*pitch))+1);d=4*int(ceilf(size.z/(4*pitch))+2);
  if(int64_t(w)*w*d<=(final?36000000:7500000))break;
  pitch*=1.06f;
 }
 if(size.y<4*pitch)throw std::runtime_error("Part too thin for the sampling grid.");
 cfg.exportPitch=pitch;cfg.weatherLayers=float(d);
 auto field=voxelize(p,w,d,pitch,2*pitch+cfg.wear[0]);
 age(w,d,field);
 hull::field.swap(field);hull::S=w;hull::A=w*w;hull::Z=d;hull::baseLayer=0;
 cfg.transverse=pitch/hull::pitch;cfg.quality=1;cfg.axialScale=cfg.length/(100*cfg.transverse);
 hull::extract();
 std::vector<float>().swap(hull::field);
 if(hull::triangles.empty())throw std::runtime_error("Part eroded away. Reduce wear or input scale.");
 simplify::Mesh mesh;mesh.append();hull::triangles.clear();
 discardDust(mesh);
 mesh.reduce(final?60000:26000,[](unsigned,unsigned){});
 mesh.smooth(.48f,pitch*.32f);mesh.smooth(-.21f,pitch*.19f);
 Soup out;out.reserve(mesh.faces.size()*3);
 for(auto f:mesh.faces)for(auto i:f.v){
  V q=mesh.points[i];q.z-=(d*.5f-2)*pitch;
  out.push_back(part.frame.world(q*scale));
 }
 return out;
}
void save(const Path& path,const std::vector<Soup>& pieces){
 auto tmp=path;tmp+=L"."+std::to_wstring(GetCurrentProcessId())+L".partial";
 try{
  std::ofstream out(tmp,std::ios::binary);out.exceptions(std::ios::failbit|std::ios::badbit);
  char title[80]="Lignin Maker";unsigned count=0;for(auto& part:pieces)count+=unsigned(part.size()/3);
  out.write(title,80);out.write((char*)&count,4);
  for(auto& part:pieces)for(size_t i=0;i<part.size();i+=3){
   V normal=unit(cross(part[i+1]-part[i],part[i+2]-part[i]));
   out.write((char*)&normal,12);out.write((char*)&part[i],36);out.write("\0\0",2);
  }
  out.close();
  if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Could not save STL.");
 }catch(...){DeleteFileW(tmp.c_str());throw;}
}
}
