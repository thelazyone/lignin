#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cmath>
#include <chrono>
#include <deque>
#include <commdlg.h>
#pragma comment(lib,"comdlg32.lib")
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
using Microsoft::WRL::ComPtr;
constexpr int N=720,W=1410,H=830;
struct Settings {
 float v[6]={46,1.35f,65,.68f,.4f,1.6f};
 float mode=0,overlay=0,x=5,y=3,size=N,inspect=0;
 float angle=90,pivotX=0,rightX=1,rightZ=0;
 float branch[8]={2,3.2f,90,30,3.6f,1.08f,.32f,0};
 float roots[12][4]={},limbs[12][4]={};
 float warp[2]={.55f,.42f},length=100,diameter=20;
 float wear[4]={.23f,.70f,.23f,1.22f},outline=1,enabled=1,weather=0,detail=0;
 float surface[4]={.57f,32,0,1};
 float detailZoom=1,panX=0,panY=0,display=0;
 float hullZoom=1,hullX=0,hullY=0,quality=1;
 float spots[4]={1.85f,12,1,7};
 float cuts[12][4]={},extension=3,transverse=1,manual=0,tip=.38f;
 float stubSpan(int i)const{
  float dot=0;for(int j=0;j<3;j++)dot+=limbs[i][j]*cuts[i][j];
  return (2.5f*roots[i][3]+1.6f*surface[0]+2*abs(surface[2]))/std::max(.4f,dot);
 }
 void fit(){detailZoom=1;panX=panY=0;}
 float damage[8]={.93f,.84f,.42f,1.7f,-48,1,0,0};
 float strain=.96f,passes=10,cutWear=.35f,sideWear=2.4f;
 float coreDensity=5,firstSlice=0,axialScale=1,voxelPitch=.2f;
 float bendShape[4]={},grainShape[4]={};
 float ringStarts[128]={};
 float trim[8]={0,3.8f,.57f,2,63,6,.48f,11};
 float strikes[12][4]={};
 float faults[4][4]={};
 float radialChop=0,miscuts=0,misalignment=0,pointSeed=11;
 float tipData[3]={},pointVariation=.48f,tipSlope[4]={};
 float facets[12][4]={},slips[12][4]={};
 float scars[8]={0,2.4f,5.5f,24,.55f,19,2,0};
 float slashes[24][4]={},bevels[24][4]={},anchors[24][4]={};
 float pitRadius=0,weatherCentre=0,exportPitch=0,weatherLayers=0;
 float bottomStrikes[12][4]={};
 // World XY centre, width and thickness, then rotation in degrees and enabled.
 float board[4]={0,0,16,5},sawAngle=0,sawn=0,sawPad[2]={};
 float strikeDirs[12][4]={};
 float scale() const {return diameter/20;}

 float spanScale() const {return std::max(.62f,scale());}
 // Key each parameter independently. Adding a limb cannot shift any other draw.
 float variation(unsigned channel,unsigned source=0) const {
  unsigned x=(source?source:unsigned(spots[3]))+0x9e3779b9u*(channel+1);
  x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
  return float(x>>8)*(2.f/16777216.f)-1.f;
 }
 // Pack the stream and both 1..100 seeds before the existing per-channel mixer.
 unsigned cutStream(unsigned stream,float local)const{
  return (stream*101u+unsigned(spots[3]))*101u+unsigned(local);
 }
 // Above the reference diameter the dense core's area grows linearly
 // with trunk diameter. Keep the existing profile on thin stock.
 float ringProfileRadius()const{
  return diameter<=20.f?.5f*diameter:10.f*sqrtf(diameter/20.f);
 }
 void updateLimbs(){
  constexpr float pi=3.14159265f,rad=pi/180;
  transverse=std::max(.62f,scale()*(1+.07f*std::max(0.f,extension-3)));
  for(int j=0;j<3;j++)bendShape[j]=pi*variation(j);
  bendShape[3]=1+.22f*variation(3);
  for(int j=0;j<4;j++)grainShape[j]=pi*variation(4+j);
  // Hard width is physical. Density controls only the gap after each band.
  // Leave the entire core nearly solid and open gaps gradually outwards.
  const float profileRadius=ringProfileRadius();
  ringStarts[0]=0;
  for(int j=1;j<128;j++){
   float edge=ringStarts[j-1]+v[5];
   float t=std::clamp((edge/profileRadius-.28f)/.66f,0.f,1.f);
   float ease=t*t*t*(10+t*(-15+6*t));
   float gap=v[4]*(ease+(1-ease)/(coreDensity*coreDensity));
   ringStarts[j]=edge+gap;
  }
  constexpr float scales[]={1,.82f,.9f,.73f,.84f,.72f,.91f,.64f,.82f,.76f,.7f,.8f};
  for(int end=0;end<2;end++){
   unsigned source=cutStream(1+end,trim[7]);
   float rotation=pi*variation(500,source);
   float number=trim[3];
   for(int j=0;j<12;j++){
    float jitter=trim[6]*variation(510+3*j,source);
    float angle=rotation+2*pi*(j+.21f*jitter)/number;
    float reach=trim[6]*variation(511+3*j,source);
    float depth=trim[6]*variation(512+3*j,source);
    float* cut=end?bottomStrikes[j]:strikes[j];
    cut[0]=cosf(angle);cut[1]=sinf(angle);
    cut[2]=diameter*.5f*trim[2]*(1+.32f*reach);
    if(radialChop)cut[2]=-std::min(cut[2],.70f*diameter);
    cut[3]=trim[1]*(1+.54f*depth);
   }
  }
  // Pointing is a separate operation. Keeping zero errors reproduces
  // the old single-point preset, including its original facet angles.
  unsigned source=cutStream(3,pointSeed);
  float rotation=pi*variation(500,source);
  float R=diameter*.5f, slope=1/tanf(trim[4]*rad*.5f);
  float skew=pi*variation(650,source);
  float dx=cosf(skew),dy=sinf(skew);
  tipData[0]=dx*.24f*R*misalignment;tipData[1]=dy*.24f*R*misalignment;
  tipData[2]=R*.205f*misalignment*std::min(1.7f,slope);
  float tilt=.34f*misalignment*std::min(1.f,slope);
  tipSlope[0]=-dy*tilt;tipSlope[1]=dx*tilt;tipSlope[2]=1/sqrtf(1+tilt*tilt);
  int first=int((variation(654,source)+1)*.5f*trim[5])%int(trim[5]);
  for(int j=0;j<12;j++){
   float jitter=pointVariation*variation(510+3*j,source);
   float angle=rotation+2*pi*(j+.21f*jitter)/trim[5];
   float reach=pointVariation*variation(511+3*j,source);
   float* f=facets[j];
   f[0]=cosf(angle);f[1]=sinf(angle);
   f[2]=slope*(1+.22f*reach);
   f[3]=misalignment*.115f*R*variation(710+j,source)*std::min(1.7f,slope);
  }
  for(int j=0;j<int(trim[5]);j++){
   float* s=slips[j];
   // A blade can arrive anywhere around Z. Its first contact is on the
   // supporting ridge of the point, usually between two facet normals.
   float a=pi*variation(1100+j,source);
   float* direction=strikeDirs[j];
   direction[0]=cosf(a);direction[1]=sinf(a);
   int second=(first+int(trim[5])/2)%int(trim[5]);
   bool shortHit=j==second || (j!=first && variation(860+j,source)>0);
   float choose=j==first?0.f:j==second?.30f:.50f+.44f*(variation(750+j,source)+1)*.5f;
   float amount=std::clamp((miscuts-choose)/(1-choose),0.f,1.f);
   float entry=R*(shortHit?.46f+.22f*variation(800+j,source):.81f+.21f*variation(800+j,source));
   // In blade coordinates each facet is depth = u*run + v*across + w.
   // Opposing transverse slopes bound the lowest depth at this run.
   float u[12],v[12],support=-1.e6f,grade=slope;
   for(int k=0;k<int(trim[5]);k++){
    const auto& f=facets[k];
    u[k]=f[2]*(direction[0]*f[0]+direction[1]*f[1]);
    v[k]=f[2]*(direction[0]*f[1]-direction[1]*f[0]);
   }
   for(int k=0;k<int(trim[5]);k++)if(v[k]<=0)
    for(int l=0;l<int(trim[5]);l++)if(v[l]>=0 && v[l]>v[k]){
     float t=-v[k]/(v[l]-v[k]);
     float m=u[k]+t*(u[l]-u[k]);
     float depth=entry*m+facets[k][3]+t*(facets[l][3]-facets[k][3]);
     if(depth>support){support=depth;grade=m;}
    }
   float bite=entry*amount*(.40f+.12f*variation(820+j,source));
   grade=std::max(.08f*slope,grade);
   float slopeIn=grade*(.43f+.21f*variation(870+j,source));
   s[0]=amount>0?support-bite*slopeIn:0;
   s[1]=entry-bite;
   s[2]=(.21f+.13f*variation(840+j,source))/grade;
   s[3]=slopeIn;
   direction[2]=grade;direction[3]=entry;
  }

  // A low-discrepancy sequence distributes cuts along the stem without
  // moving existing cuts when the count increases.
  unsigned cutSeed=cutStream(4,scars[5]);
  float phase=.5f+.5f*variation(910,cutSeed);
  for(int j=0;j<int(scars[0]);j++){
   unsigned k=920+8*j;
   auto draw=[&](unsigned n){return variation(k+n,cutSeed);};
   float fraction=phase+.61803399f*j+.035f*draw(0);
   float h=length*(.105f+.77f*(fraction-floorf(fraction)));
   float a=pi*draw(1);
   float tilt=tanf(rad*scars[3]*draw(2));
   float depth=std::min(.31f*diameter,scars[1]*(1+.48f*scars[4]*draw(3)));
   float run=scars[2]*(1+.48f*scars[4]*draw(4));
   bool both=scars[6]==1 || (scars[6]==2 && draw(5)>0);
   float lead=run/depth,back=both?lead*(1+.38f*scars[4]*draw(6)):0;
   float* m=slashes[j];m[0]=cosf(a);m[1]=sinf(a);m[2]=h;m[3]=tilt;
   float* b=bevels[j];b[0]=lead;b[1]=1/sqrtf(1+tilt*tilt+lead*lead);
   b[2]=draw(7)<0?-1.f:1.f;
   b[3]=std::max(lead,back)*(depth+diameter*.22f+2)+fabsf(tilt)*diameter+3;
   float* anchor=anchors[j];anchor[0]=depth;anchor[1]=0;
   anchor[2]=back;anchor[3]=1/sqrtf(1+tilt*tilt+back*back);
  }

  for(int i=0;i<12;i++){
   unsigned key=16+4*i;
   float e=std::clamp(branch[3]+7*variation(key+2),5.f,55.f)*rad;
   float upper=std::clamp(length-(11+extension)*scale()*tanf(e)-branch[1]*scale(),.48f*length,.90f*length);
   float lower=.11f*length;
   float h=0,a=0,best=-1;
   // Rejection sampling over the whole usable stem. Prefer separated
   // attachments without assigning any branch a fixed longitudinal zone.
   for(unsigned attempt=0;attempt<32;attempt++){
    unsigned stream=128+i*64+2*attempt;
    float height=lower+(upper-lower)*(.5f+.5f*variation(stream));
    float azimuth=(branch[2]+180*variation(stream+1))*rad;
    float score=2;
    for(int j=0;j<i;j++){
     float dh=fabsf(height-roots[j][2])/length;
     float da=1-cosf(azimuth-atan2f(limbs[j][1],limbs[j][0]));
     score=std::min(score,std::min(dh/.13f,dh/.24f+da));
    }
    if(score>best){best=score;h=height;a=azimuth;}
    if(best>=1)break;
   }
   // Same centreline as centre() in inspect.hlsl, at the new attachment height.
   float t=h*bendShape[3];
   roots[i][0]=v[1]*(sinf(.054f*t+bendShape[0])+.13f*sinf(.14f*t+bendShape[2]));
   roots[i][1]=v[1]*.62f*cosf(.069f*t+bendShape[1]);
   roots[i][2]=h;roots[i][3]=branch[1]*scales[i]*scale()*(1+.1f*variation(key+3));
   limbs[i][0]=cosf(a)*cosf(e);limbs[i][1]=sinf(a)*cosf(e);
   limbs[i][2]=sinf(e);limbs[i][3]=13.f*scale()/cosf(e);
  }
 }
 void rotate(float degrees){
  angle=degrees;
  const float a=angle*0.01745329252f;
  rightX=sinf(a);rightZ=abs(angle)==90?0:cosf(a);
 }
} cfg;
static_assert(sizeof(Settings)==3744 && offsetof(Settings,scars)==2128 && offsetof(Settings,facets)==1744 && offsetof(Settings,bendShape)==864 && offsetof(Settings,ringStarts)==896 && offsetof(Settings,faults)==1632);
const char* damageLabels[]={"Pit size variation","Pit depth","Propagation","Rim opening","Angle bias","Fault searches"};
const float damageMin[]={0,0,0,0,-180,1},damageMax[]={1,1.8f,1,3.5f,180,4};
int panel=2,shownCut=0;
float fillRadius=0;
int exportScale=5;
float stlPercent=10;
unsigned targetFaces=250000;
const char* surfaceLabels[]={"Surface variation","Drift length","Radial offset"};
const float surfaceMin[]={0,14,-.48f},surfaceMax[]={.95f,80,.48f};
const char* wearLabels[]={"Ring erosion","Ring resistance","Fibre wear","Sheltering"};
const float wearMax[]={2,1,.45f,2};
const char* spotNames[]={"Spot spacing","Spot length","Localisation","Pit widening"};
const float spotMin[]={1,3,0,0},spotMax[]={5,30,1,.8f};
float& spotValue(int i){return i==3?cfg.pitRadius:cfg.spots[i];}
float data[6][4];
unsigned pixels[N*N];
bool software=false;
ComPtr<ID3D11Device> dev;
ComPtr<ID3D11DeviceContext> ctx;
ComPtr<ID3D11Buffer> buf;
ComPtr<ID3D11VertexShader> vs;
ComPtr<ID3D11PixelShader> ps,detailPS,shadePS,cutPS;
ComPtr<ID3D11ShaderResourceView> reliefMap;
void check(HRESULT h){if(FAILED(h)){char msg[80];sprintf_s(msg,"Direct3D error %08X",unsigned(h));throw std::runtime_error(msg);}}
struct Target{
 ComPtr<ID3D11Texture2D> tex,read;
 ComPtr<ID3D11RenderTargetView> view;
 D3D11_TEXTURE2D_DESC d={};
 void init(int w,int h,DXGI_FORMAT fmt,bool readable=false){
  d={};tex.Reset();read.Reset();view.Reset();
  d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;d.Format=fmt;
  d.BindFlags=D3D11_BIND_RENDER_TARGET|(readable?D3D11_BIND_SHADER_RESOURCE:0);
  check(dev->CreateTexture2D(&d,nullptr,&tex));check(dev->CreateRenderTargetView(tex.Get(),nullptr,&view));
  if(readable)return;
  d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  check(dev->CreateTexture2D(&d,nullptr,&read));
 }
 void run(void* dst,int stride,UINT count=3,ID3D11DepthStencilView* depth=nullptr){
  ctx->UpdateSubresource(buf.Get(),0,nullptr,&cfg,0,0);
  ctx->OMSetRenderTargets(1,view.GetAddressOf(),depth);
  D3D11_VIEWPORT vp={0,0,float(d.Width),float(d.Height),0,1};
  ctx->RSSetViewports(1,&vp);ctx->Draw(count,0);
  if(!dst)return;
  ctx->CopyResource(read.Get(),tex.Get());
  D3D11_MAPPED_SUBRESOURCE map;
  check(ctx->Map(read.Get(),0,D3D11_MAP_READ,0,&map));
  for(UINT i=0;i<d.Height;i++) memcpy((char*)dst+i*stride,(char*)map.pData+i*map.RowPitch,stride);
  ctx->Unmap(read.Get(),0);
 }
} image,probe,closeup,heights,cutTarget,faultTarget;
ComPtr<ID3D11PixelShader> faultPS;
ComPtr<ID3D11ShaderResourceView> maps[2];
ComPtr<ID3D11SamplerState> linearClamp;
ComPtr<ID3D11ComputeShader> seedCS,widenCS,peelCS;
ComPtr<ID3D11UnorderedAccessView> writes[2];
// Export the wear field in overlapping, grid-aligned Z bands. The
// preview keeps its own fixed budget independent of STL sampling.
float wearPitch(int k){
 float span=45*cfg.transverse;
 float live=std::max({.15f,span/192.f,cfg.length/1992.f});
 if(k<5)return live;
 return std::min(live,std::max(.070f,span/(192+16*k)));
}
void ageStock(UINT requestedWidth=0){
 static UINT width=0,depth=0;
 const float span=45*cfg.transverse;
 // Isotropic voxels, including along Z. Bound memory on long stems.
 float pitch=cfg.exportPitch>0?cfg.exportPitch:wearPitch(1);
 UINT w=8*UINT(ceilf(span/(8*pitch))),d=4*UINT(ceilf(cfg.length/(4*pitch))+4);
 if(cfg.exportPitch>0)d=UINT(cfg.weatherLayers);
 if(requestedWidth)w=requestedWidth;
 ID3D11ShaderResourceView* empty=nullptr;
 ctx->PSSetShaderResources(2,1,&empty);
 if(width!=w || depth!=d){
  D3D11_TEXTURE3D_DESC desc={};
  desc.Width=desc.Height=w;desc.Depth=d;desc.MipLevels=1;
  desc.Format=DXGI_FORMAT_R16G16_FLOAT;
  desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
  for(int j=0;j<2;j++){
   ComPtr<ID3D11Texture3D> tex;
   check(dev->CreateTexture3D(&desc,nullptr,&tex));
   check(dev->CreateShaderResourceView(tex.Get(),nullptr,maps[j].ReleaseAndGetAddressOf()));
   check(dev->CreateUnorderedAccessView(tex.Get(),nullptr,writes[j].ReleaseAndGetAddressOf()));
  }
  width=w;depth=d;
 }
 cfg.voxelPitch=pitch;
 ctx->UpdateSubresource(buf.Get(),0,nullptr,&cfg,0,0);
 ctx->CSSetConstantBuffers(0,1,buf.GetAddressOf());ctx->CSSetSamplers(0,1,linearClamp.GetAddressOf());
 bool widen=cfg.pitRadius>0 && cfg.passes>0;
 int n=int(cfg.passes)+int(widen);
 for(int j=0;j<=n;j++){
  ctx->CSSetShader(!j?seedCS.Get():(j==1 && widen?widenCS.Get():peelCS.Get()),nullptr,0);
  if(j)ctx->CSSetShaderResources(2,1,maps[(j-1)%2].GetAddressOf());
  ctx->CSSetUnorderedAccessViews(0,1,writes[j%2].GetAddressOf(),nullptr);
  ctx->Dispatch(w/8,w/8,d/4);
  ID3D11UnorderedAccessView* none=nullptr;
  ctx->CSSetUnorderedAccessViews(0,1,&none,nullptr);
  ctx->CSSetShaderResources(2,1,&empty);
 }
 ctx->CSSetShader(nullptr,nullptr,0);
 ctx->PSSetShaderResources(2,1,maps[n%2].GetAddressOf());
}

void updateDamage(){
 if(cfg.manual){
  for(int i=0;i<4;i++){
   float* f=cfg.faults[i];
   f[0]=(cfg.damage[4]+137.508f*i)*.01745329252f;
   f[1]=cfg.diameter*.5f;
   f[2]=cfg.damage[7]?0.f:cfg.length;
   f[3]=1-.13f*i;
  }
 }else{
 float candidates[4][64][4];
 ctx->PSSetShader(faultPS.Get(),nullptr,0);
 faultTarget.run(candidates,sizeof(candidates[0]));
 for(int i=0;i<4;i++){
  auto best=candidates[i][0];
  for(auto& c:candidates[i])if(c[3]>best[3])best=c;
  memcpy(cfg.faults[i],best,sizeof(cfg.faults[i]));
 }
 }
 if(cfg.weather && cfg.passes && cfg.wear[2] && !cfg.exportPitch)ageStock();
}
void updateCuts(){
 cfg.updateLimbs();
 static Settings prev; static float pitch=.2f;
 Settings key=cfg;key.voxelPitch=key.axialScale=key.inspect=key.size=0;
 // Chops alter the initial volume. Pointing reuses the aged flat stock.
 key.cutWear=key.trim[4]=key.trim[5]=0;
 key.trim[0]=float(int(key.trim[0])&1);
 key.miscuts=key.misalignment=key.pointSeed=key.pointVariation=0;
 memset(key.tipData,0,sizeof(key.tipData));memset(key.tipSlope,0,sizeof(key.tipSlope));
 memset(key.facets,0,sizeof(key.facets));memset(key.slips,0,sizeof(key.slips));memset(key.strikeDirs,0,sizeof(key.strikeDirs));
 if(key.trim[0]!=1){
  key.radialChop=0;memset(key.trim,0,sizeof(key.trim));memset(key.strikes,0,sizeof(key.strikes));memset(key.bottomStrikes,0,sizeof(key.bottomStrikes));
 }
 memset(key.cuts,0,sizeof(key.cuts));
 memset(key.faults,0,sizeof(key.faults));
 key.detailZoom=key.panX=key.panY=key.hullX=key.hullY=key.hullZoom=0;
 key.detail=key.display=key.x=key.y=key.v[0]=key.pivotX=key.angle=key.rightX=key.rightZ=0;
 key.branch[5]=key.branch[6]=key.branch[7]=0;
 key.scars[7]=0;static float saved[36][4]={};
 static float faults[4][4]={};
 static bool valid=false;
 if(!valid || memcmp(&key,&prev,sizeof(key))){
  ctx->PSSetShader(cutPS.Get(),nullptr,0);
  cutTarget.run(saved,sizeof(saved));
  memcpy(cfg.cuts,saved,sizeof(cfg.cuts));memcpy(cfg.anchors,saved+12,sizeof(cfg.anchors));
  updateDamage();pitch=cfg.voxelPitch;
  memcpy(faults,cfg.faults,sizeof(faults));
  ctx->PSSetShader(ps.Get(),nullptr,0);
  prev=key;valid=true;
 }
 memcpy(cfg.cuts,saved,sizeof(cfg.cuts));memcpy(cfg.anchors,saved+12,sizeof(cfg.anchors));
 cfg.voxelPitch=pitch;memcpy(cfg.faults,faults,sizeof(faults));
}
#include "hull.hpp"
void init(){
 auto device=[](D3D_DRIVER_TYPE type){D3D_FEATURE_LEVEL lvl=D3D_FEATURE_LEVEL_11_0;
  return D3D11CreateDevice(nullptr,type,nullptr,0,&lvl,1,D3D11_SDK_VERSION,&dev,nullptr,&ctx);};
 if(FAILED(device(D3D_DRIVER_TYPE_HARDWARE))){software=true;check(device(D3D_DRIVER_TYPE_WARP));}
 wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
 std::wstring path(exe);path.resize(path.find_last_of(L"\\")+1);path+=L"inspect.hlsl";
 for(int i=0;i<2;i++){
  ComPtr<ID3DBlob> code,err;
  HRESULT hr=E_FAIL;
  if(i){
   auto cache=path.substr(0,path.size()-4)+L"cso";
   WIN32_FILE_ATTRIBUTE_DATA src={},bin={};
   if(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&src) &&
      GetFileAttributesExW(cache.c_str(),GetFileExInfoStandard,&bin) &&
      CompareFileTime(&bin.ftLastWriteTime,&src.ftLastWriteTime)>=0)
    hr=D3DReadFileToBlob(cache.c_str(),&code);
  }
  if(FAILED(hr))hr=D3DCompileFromFile(path.c_str(),nullptr,nullptr,i?"ps":"vs",i?"ps_5_0":"vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&code,&err);
  if(FAILED(hr))throw std::runtime_error(err?(char*)err->GetBufferPointer():"Cannot read inspect.hlsl beside executable");
  if(i) check(dev->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&ps));
  else check(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&vs));
 }
 auto detailPath=path.substr(0,path.find_last_of(L"\\")+1)+L"magnify.hlsl";
 auto detailCache=detailPath.substr(0,detailPath.size()-4)+L"cso";
 WIN32_FILE_ATTRIBUTE_DATA src={},shared={},bin={};
 ComPtr<ID3DBlob> detailCode,detailErr;
 if(GetFileAttributesExW(detailPath.c_str(),GetFileExInfoStandard,&src) &&
    GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&shared) &&
    GetFileAttributesExW(detailCache.c_str(),GetFileExInfoStandard,&bin) &&
    CompareFileTime(&bin.ftLastWriteTime,&src.ftLastWriteTime)>=0 &&
    CompareFileTime(&bin.ftLastWriteTime,&shared.ftLastWriteTime)>=0)
  D3DReadFileToBlob(detailCache.c_str(),&detailCode);
 if(!detailCode && FAILED(D3DCompileFromFile(detailPath.c_str(),nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,
      "detailPS","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&detailCode,&detailErr)))
  throw std::runtime_error(detailErr?(char*)detailErr->GetBufferPointer():"Cannot load magnify.hlsl");
 check(dev->CreatePixelShader(detailCode->GetBufferPointer(),detailCode->GetBufferSize(),nullptr,&detailPS));
 auto shadePath=path.substr(0,path.find_last_of(L"\\")+1)+L"shade.cso";
 ComPtr<ID3DBlob> shade;
 if(GetFileAttributesExW(shadePath.c_str(),GetFileExInfoStandard,&bin) &&
    CompareFileTime(&bin.ftLastWriteTime,&src.ftLastWriteTime)>=0 &&
    CompareFileTime(&bin.ftLastWriteTime,&shared.ftLastWriteTime)>=0)
    D3DReadFileToBlob(shadePath.c_str(),&shade);
 if(!shade)check(D3DCompileFromFile(detailPath.c_str(),nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,
      "shadePS","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&shade,nullptr));
 check(dev->CreatePixelShader(shade->GetBufferPointer(),shade->GetBufferSize(),nullptr,&shadePS));
 auto cutPath=path.substr(0,path.find_last_of(L"\\")+1)+L"cuts.cso";
 ComPtr<ID3DBlob> cut;
 if(GetFileAttributesExW(cutPath.c_str(),GetFileExInfoStandard,&bin) &&
    CompareFileTime(&bin.ftLastWriteTime,&src.ftLastWriteTime)>=0 &&
    CompareFileTime(&bin.ftLastWriteTime,&shared.ftLastWriteTime)>=0)
    D3DReadFileToBlob(cutPath.c_str(),&cut);
 if(!cut)check(D3DCompileFromFile(detailPath.c_str(),nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,
      "cutPS","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&cut,nullptr));
 check(dev->CreatePixelShader(cut->GetBufferPointer(),cut->GetBufferSize(),nullptr,&cutPS));
 cutTarget.init(36,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
 auto extra=[&](const wchar_t* name,const char* entry,ComPtr<ID3D11PixelShader>& shader){
  ComPtr<ID3DBlob> code,errors;
  auto file=path.substr(0,path.find_last_of(L"\\")+1)+name;
  if(GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&bin) &&
     CompareFileTime(&bin.ftLastWriteTime,&src.ftLastWriteTime)>=0 &&
     CompareFileTime(&bin.ftLastWriteTime,&shared.ftLastWriteTime)>=0)
   D3DReadFileToBlob(file.c_str(),&code);
  if(!code && FAILED(D3DCompileFromFile(detailPath.c_str(),nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,
      entry,"ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&code,&errors)))
   throw std::runtime_error(errors?(char*)errors->GetBufferPointer():entry);
  check(dev->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shader));
 };
 extra(L"fault.cso","faultPS",faultPS);
 faultTarget.init(64,4,DXGI_FORMAT_R32G32B32A32_FLOAT);
 auto kernel=[&](const wchar_t* name,ComPtr<ID3D11ComputeShader>& shader){
  ComPtr<ID3DBlob> code;
  auto file=path.substr(0,path.find_last_of(L"\\")+1)+name;
  if(FAILED(D3DReadFileToBlob(file.c_str(),&code)))
   throw std::runtime_error("Missing weathering shaders. Run build.cmd.");
  check(dev->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shader));
 };
 kernel(L"seedCS.cso",seedCS);kernel(L"widenCS.cso",widenCS);kernel(L"peelCS.cso",peelCS);

 D3D11_SAMPLER_DESC sampler={};sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
 sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
 sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;sampler.MaxLOD=1;
 check(dev->CreateSamplerState(&sampler,&linearClamp));
 ctx->PSSetSamplers(0,1,linearClamp.GetAddressOf());
 D3D11_BUFFER_DESC b={};b.ByteWidth=sizeof(cfg);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
 check(dev->CreateBuffer(&b,nullptr,&buf));
 ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
 ctx->PSSetConstantBuffers(0,1,buf.GetAddressOf());
 image.init(N,N,DXGI_FORMAT_B8G8R8A8_UNORM);probe.init(6,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
 closeup.init(2*N,2*N,DXGI_FORMAT_B8G8R8A8_UNORM);
 heights.init(2*N,2*N,DXGI_FORMAT_R32G32B32A32_FLOAT,true);
 check(dev->CreateShaderResourceView(heights.tex.Get(),nullptr,&reliefMap));
 hull::init(path);
}
struct Plank {
 float x,y,width,depth,angle;
 explicit Plank(const Settings& s):x(s.board[0]),y(s.board[1]),width(s.board[2]),depth(s.board[3]),angle(s.sawAngle){}
 void apply(Settings& s)const{
  s.board[0]=x;s.board[1]=y;s.board[2]=width;s.board[3]=depth;s.sawAngle=angle;s.sawn=1;
 }
};
std::vector<Plank> sawPlan;
int sawIndex=0;
#include "export.hpp"
#include "batch.hpp"
void sample(){updateCuts();cfg.inspect=1;probe.run(data,sizeof(data));cfg.inspect=0;}
void render(){
 shownCut=std::clamp(shownCut,0,std::max(0,int(cfg.scars[0])-1));
 cfg.scars[7]=panel==8 && cfg.scars[0]?float(shownCut+1):0;
 sample();
 // Resolve four samples per pixel in all views. Keep relief separate so
 // shading and comparisons do not retrace the surface.
 static unsigned hi[4*N*N];
 cfg.size=2*N;
 if(cfg.detail){
  static Settings previous;
  Settings key=cfg;key.voxelPitch=key.axialScale=key.inspect=key.size=0;key.display=0;key.surface[3]=0;key.hullX=key.hullY=key.hullZoom=0;
  key.branch[5]=key.branch[6]=key.branch[7]=0;key.quality=1;
  if(memcmp(&key,&previous,sizeof(key))){
   const float empty[]={0,0,-100,0};
   ctx->ClearRenderTargetView(heights.view.Get(),empty);
   ctx->PSSetShader(detailPS.Get(),nullptr,0);
   heights.run(nullptr,0);
   ctx->OMSetRenderTargets(0,nullptr,nullptr);
   previous=key;
  }
  ctx->PSSetShader(shadePS.Get(),nullptr,0);
  ctx->PSSetShaderResources(1,1,reliefMap.GetAddressOf());
 }
 closeup.run(hi,2*N*4);cfg.size=N;
 ID3D11ShaderResourceView* none=nullptr;ctx->PSSetShaderResources(1,1,&none);
 ctx->PSSetShader(ps.Get(),nullptr,0);
 for(int y=0;y<N;y++)for(int x=0;x<N;x++){
  auto row=hi+4*y*N+2*x;
  unsigned rgb=0;
  for(int s=0;s<24;s+=8){
   auto channel=[&](int k){return (row[k]>>s)&255;};
   rgb|=((channel(0)+channel(1)+channel(2*N)+channel(2*N+1)+2)/4)<<s;
  }
  pixels[y*N+x]=rgb|0xff000000u;
 }
}
const COLORREF green=RGB(47,47,47),paper=RGB(240,240,240),white=RGB(255,255,255),muted=RGB(83,83,83);
const COLORREF ink[]={RGB(40,40,40),RGB(65,65,65),RGB(80,80,80)};
const char* labels[]={"Slice height","Bend","Twist","Irregularity","Outer soft gap","Hard width","Medium warp","Fine warp"};
const char* units[]={" mm"," mm"," deg",""," mm"," mm","",""};
const float low[]={0,0,-180,0,.02f,.2f,0,0},high[]={100,2.4f,180,1,4,3,1,1};
const char* sideLabels[]={"Branch count","Radius","Azimuth","Elevation","Junction blend","Cut length"};
const char* sideUnits[]={""," mm"," deg"," deg"," mm"," mm"};
const float sideLow[]={0,1,-180,10,.5f,0},sideHigh[]={12,4.5f,180,55,5,7};
bool editPoint=false;
const char* trimLabels[]={"Mode","Chop depth","Bite width","Hits","Tip angle","Facets","Variation","Chop seed","Cut wear","Miscuts","Misalignment","Point seed","Variation"};
const float trimMin[]={0,.25f,.2f,1,32,3,0,1,0,0,0,1,0},trimMax[]={3,12,1.5f,6,150,12,1,100,1,1,1,100,1};
int trimIndex(int row){
 static const int chop[]={1,2,3,6,7},point[]={4,5,12,9,10,11,8};
 return editPoint?point[row]:chop[row];
}
float& trimValue(int k){
 switch(k){
 case 8:return cfg.cutWear;
 case 9:return cfg.miscuts;
 case 10:return cfg.misalignment;
 case 11:return cfg.pointSeed;
 case 12:return cfg.pointVariation;
 default:return cfg.trim[k];
 }
}
const char* scarNames[]={"Cut count","Depth","Ramp length","Max tilt","Variation","Cut seed"};
const float scarMin[]={0,.4f,1,0,0,1},scarMax[]={24,6,16,45,1,100};
const int tabX[]={765,809,877,932,988,1027,1067};
const int tabPage[]={0,1,2,3,7,8};

void focusCut(){
 if(!cfg.scars[0])return;
 cfg.updateLimbs();
 shownCut%=int(cfg.scars[0]);
 auto m=cfg.slashes[shownCut];
 cfg.detail=15;cfg.display=0;cfg.fit();cfg.v[0]=m[2];
 cfg.branch[5]=atan2f(m[1],m[0])+1.57079633f+.52f;
 cfg.branch[6]=.16f;
 float zoom=std::max(cfg.length/100,cfg.transverse*.87f);
 cfg.hullZoom=std::clamp(zoom*30/cfg.diameter,1.f,12.f);
 cfg.hullX=0;cfg.hullY=std::clamp((m[2]-.5f*cfg.length)*cosf(cfg.branch[6])/(60*zoom),1/cfg.hullZoom-1,1-1/cfg.hullZoom);
}

#include "session.hpp"
void box(HDC d,int x,int y,int w,int h,COLORREF c){
 RECT r{x,y,x+w,y+h};SetDCBrushColor(d,c);FillRect(d,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void text(HDC d,int x,int y,const char* s,int sz=17,COLORREF color=green,const char* face="Segoe UI"){
 auto f=CreateFontA(-sz,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);
 auto old=SelectObject(d,f);SetTextColor(d,color);TextOutA(d,x,y,s,(int)strlen(s));SelectObject(d,old);DeleteObject(f);
}
BITMAPINFO bitmap(){BITMAPINFO b={};auto& h=b.bmiHeader;h.biSize=sizeof(h);h.biWidth=N;h.biHeight=-N;h.biPlanes=1;h.biBitCount=32;return b;}
#include "sawmill.hpp"
void paint(HDC d){
 SetBkMode(d,TRANSPARENT);box(d,0,0,W,H,paper);
 auto tab=[&](int x,int w,const char* name,bool active){
  box(d,x,14,w,36,active?green:white);text(d,x+9,21,name,16,active?white:green);
 };
 tab(16,76,"Section",!cfg.detail);tab(96,57,"Ends",cfg.detail>0&&cfg.detail<15);tab(157,55,"Side",cfg.detail==15);
 char str[160];
 auto preset=[&](int x,const char* name,bool active){
  box(d,x,14,57,36,active?green:white);text(d,x+17,20,name,18,active?white:green);
 };
 if(!cfg.detail){preset(228,"XY",cfg.angle==90);preset(293,"YZ",cfg.angle==0);}
 auto slider=[&](int x,int width,const char* title,float value,const char* unit,float fraction){
  text(d,x,8,title,16,green);sprintf_s(str,"%+.1f %s",value,unit);
  text(d,x+width-85,10,str,16,green,"Consolas");
  box(d,x,43,width,2,muted);box(d,x+width/2,39,1,11,green);
  box(d,x+int(width*fraction)-5,36,11,17,green);
 };
 if(!cfg.detail)slider(389,330,"Rotation about Y",cfg.angle,"deg",(cfg.angle+90)/180);
 else if(cfg.detail==15)text(d,235,21,"Front surface     Move Slice height to follow the stem",16);
 else{
  tab(228,54,"Top",cfg.detail==1);tab(286,75,"Bottom",cfg.detail==2);
  for(int i=0;i<cfg.branch[0];i++){
   int step=cfg.branch[0]>4?30:82;
   sprintf_s(str,step==30?"%d":"Stub %d",i+1);
   tab(368+i*step,step-2,str,cfg.detail==3+i);
  }
 }
 if(panel==1 && cfg.branch[0]>0){
  std::string positions="Attachment heights (mm)";
  for(int i=0;i<int(cfg.branch[0]);i++){
   sprintf_s(str,cfg.branch[0]>5?"  %.0f":"    %.1f mm",cfg.roots[i][2]);positions+=str;
  }
  text(d,228,53,positions.c_str(),15,muted);
 }
 if(!cfg.detail)slider(1076,291,"Pivot X",cfg.pivotX,"mm",.5f+cfg.pivotX/(24*cfg.spanScale()));
 else{
  tab(1070,72,"Shaded",cfg.display==0);tab(1147,51,"Split",cfg.display==1);tab(1203,81,"Depth",cfg.display==2);tab(1289,96,"Hardness",cfg.display==3);
 }
 auto b=bitmap();
 const unsigned* preview=pixels;
 SetDIBitsToDevice(d,16,76,N,N,0,0,0,N,preview,&b,DIB_RGB_COLORS);
 if(!cfg.detail){
 float tick=cfg.detailZoom<2?5:cfg.detailZoom<6?1:.5f;
 int bar=int(24*tick*cfg.detailZoom/cfg.spanScale()+.5f);
 sprintf_s(str,"%.1f mm",tick);
 box(d,28,731,std::max(bar+20,86),51,paper);box(d,38,765,bar,3,green);text(d,38,739,str);
 sprintf_s(str,"Up +Y     Right  %+.2f X  %+.2f Z",cfg.rightX,cfg.rightZ);
 box(d,27,85,294,27,paper);text(d,34,90,str,15,muted,"Consolas");
 text(d,28,799,"Drag to probe     1 mm grid",16,muted);
 text(d,461,799,cfg.mode?"Tilt from Z    0 to 19.5 deg":"Wheel to zoom",16);
 }else{
  float span=cfg.detail>=3&&cfg.detail<15?cfg.stubSpan(int(cfg.detail)-3):30*cfg.spanScale();
  sprintf_s(str,"%.2f mm across     %.1fx",span/cfg.detailZoom,cfg.detailZoom);text(d,18,799,str,16,muted);
  text(d,270,799,"Wheel to zoom     Drag to pan",16,muted);
  if(cfg.display==1){
   box(d,375,76,2,720,white);box(d,30,89,80,28,green);box(d,641,89,80,28,green);
   text(d,46,92,"Before",16,white);text(d,658,92,"After",16,white);
  }
  if(cfg.display==2||cfg.display==3){
   box(d,35,733,232,48,white);
   for(int i=0;i<212;i++){int v=240-i;box(d,45+i,742,1,9,RGB(v,v,v));}
   text(d,45,755,cfg.display==3?"Hard":"0",15);sprintf_s(str,"%.3f mm",cfg.detail==15?cfg.damage[1]+cfg.sideWear*cfg.wear[2]+.32f*cfg.wear[0]:cfg.enabled*cfg.wear[0]+(cfg.detail<=2?cfg.weather*std::min(.18f*cfg.length,1.6f*cfg.passes*cfg.wear[2]):0));text(d,180,755,cfg.display==3?"Weak":str,15);
  }
 }
 text(d,748,19,cfg.sawn?"Plank":"3D hull",21);
 box(d,866,14,101,36,cfg.branch[7]?green:white);
 text(d,878,21,"Slice line",16,cfg.branch[7]?white:green);
 box(d,976,14,71,36,white);text(d,990,21,"Home",16);
 b.bmiHeader.biWidth=hull::B;b.bmiHeader.biHeight=-hull::Ht;
 SetStretchBltMode(d,HALFTONE);SetBrushOrgEx(d,0,0,nullptr);
 StretchDIBits(d,773,76,250,600,0,0,hull::B,hull::Ht,hull::color,&b,DIB_RGB_COLORS,SRCCOPY);
 if(cfg.sawn && hull::triangles.empty())text(d,762,370,"No wood left. Reopen Sawmill.",16);
 auto measure=[&](int y,const char* label,float value,float fraction){
  text(d,760,y,label,16);sprintf_s(str,"%.1f mm",value);text(d,954,y,str,16,green,"Consolas");
  box(d,765,y+30,268,2,RGB(195,195,195));box(d,765,y+30,int(268*fraction),2,green);
  box(d,760+int(268*fraction),y+25,11,12,green);
 };
 measure(688,"Length",cfg.length,(cfg.length-30)/470);
 measure(743,"Nominal diameter",cfg.diameter,(cfg.diameter-8)/32);
 text(d,760,799,"Drag to rotate",16,muted);
 sprintf_s(str,"%u triangles",unsigned(hull::triangles.size()/3));text(d,922,799,str,14,muted);
 SetViewportOrgEx(d,310,0,nullptr);
 box(d,751,76,333,742,white);
 auto button=[&](int x,int y,int w,const char* s,bool on){box(d,x,y,w,34,on?green:paper);text(d,x+12,y+6,s,16,on?white:green);};
 if(!cfg.detail){button(768,92,145,"Growth rings",!cfg.mode);button(918,92,145,"Fibre tilt",cfg.mode!=0);}
 else {button(768,92,60,"Fit",false);button(834,92,85,"Zoom in",false);button(925,92,138,"Pits and splits",panel==5);}
 bool branches=panel==1;
 const char* tabs[]={"Stem","Branches","Erosion","Surface","Trim","Cuts"};
 for(int i=0;i<6;i++){
  bool active=panel==tabPage[i];
  box(d,tabX[i],186,tabX[i+1]-tabX[i]-2,34,active?green:white);
  text(d,tabX[i]+4,194,tabs[i],14,active?white:green);
 }
 if(panel==8){
  button(768,228,104,"One slope",cfg.scars[6]==0);
  button(876,228,94,"V notch",cfg.scars[6]==1);
  button(974,228,90,"Mixed",cfg.scars[6]==2);
  for(int i=0;i<6;i++){
   int y=265+32*i;float v=cfg.scars[i];
   text(d,770,y,scarNames[i],16);
   if(i==4)sprintf_s(str,"%.0f %%",v*100);
   else sprintf_s(str,i==1||i==2?"%.2f mm":i==3?"%.0f deg":"%.0f",v);
   text(d,966,y,str,16,green,"Consolas");
   int dx=int(286*(v-scarMin[i])/(scarMax[i]-scarMin[i]));
   box(d,774,y+24,286,2,RGB(195,195,195));box(d,774,y+24,dx,2,green);box(d,769+dx,y+20,11,10,green);
  }
  if(cfg.scars[0]){
   sprintf_s(str,"Cut %d of %d",shownCut+1,int(cfg.scars[0]));
   button(768,457,147,str,cfg.scars[7]>0);button(921,457,143,"Next cut",false);
  }else text(d,770,463,"Raise Cut count to add cuts.",15,muted);
 }

 if(panel==7){
  bool chop=int(cfg.trim[0])&1,point=cfg.trim[0]>=2;
  button(768,229,83,"Chop",!editPoint);button(853,229,57,chop?"On":"Off",chop);
  button(922,229,83,"Point",editPoint);button(1007,229,57,point?"On":"Off",point);
  if(editPoint?!point:!chop){
   text(d,771,291,editPoint?"Point after weathering":"Chop both ends before weathering",16);
   text(d,771,322,"Click Off to enable this cut.",16,muted);
   text(d,771,351,"Both can be on together.",16,muted);
  }else for(int row=0;row<(editPoint?7:5);row++){
   int k=trimIndex(row),y=267+row*(editPoint?32:37);
   float v=trimValue(k);
   text(d,770,y,trimLabels[k],16);
   if(k==1)sprintf_s(str,"%.2f mm",v);
   else if(k==2 || k==6 || (k>=8 && k!=11))sprintf_s(str,"%.0f %%",v*100);
   else sprintf_s(str,k==4?"%.0f deg":"%.0f",v);
   text(d,966,y,str,16,green,"Consolas");
   int dx=int(286*(v-trimMin[k])/(trimMax[k]-trimMin[k]));
   box(d,774,y+24,286,2,RGB(195,195,195));box(d,774,y+24,dx,2,green);box(d,769+dx,y+20,11,10,green);
  }
  if(chop && !editPoint){
   button(768,452,144,"Through cut",!cfg.radialChop);
   button(918,452,146,"Rim chip",cfg.radialChop!=0);
   text(d,770,490,"Chop applies to both ends",15,muted);
  }

 }
 for(int i=0;i<(panel>=2?1:branches?7:8);i++){
  if(!branches && cfg.detail && (i==4||i==5))continue;
  int row=!branches && cfg.detail && i>=6?i-2:i;
  int y=i?225+(row-1)*(branches?42:37):133;
  bool side=branches && i>0;
  text(d,770,y,side?sideLabels[i-1]:labels[i]);
  float val=side?(i==6?cfg.extension:cfg.branch[i-1]):(i<6?cfg.v[i]:cfg.warp[i-6]);
  if(side && i==1)sprintf_s(str,"%d",int(val));
  else sprintf_s(str,"%.2f%s",val*(side&&(i==2||i==5||i==6)?cfg.scale():1),side?sideUnits[i-1]:units[i]);
  text(d,965,y,str,16,green,"Consolas");
  int dx=int(286*(side?(val-sideLow[i-1])/(sideHigh[i-1]-sideLow[i-1]):(val-low[i])/((i?high[i]:cfg.length)-low[i])));
  int cy=y+((side||!i)?35:27);
  box(d,774,cy-1,286,2,RGB(195,195,195));box(d,774,cy-1,dx,2,green);box(d,769+dx,cy-6,11,12,green);
 }
 if(panel==3){
  for(int i=0;i<3;i++){
   int y=231+i*48;
   text(d,770,y,surfaceLabels[i]);
   sprintf_s(str,"%.2f mm",cfg.surface[i]);text(d,966,y,str,16,green,"Consolas");
   int dx=int(286*(cfg.surface[i]-surfaceMin[i])/(surfaceMax[i]-surfaceMin[i]));
   box(d,774,y+30,286,2,RGB(195,195,195));box(d,774,y+30,dx,2,green);box(d,769+dx,y+25,11,12,green);
  }
  button(768,379,295,"Pits and splits",false);
  button(768,420,145,"Aligned",cfg.surface[0]==0&&cfg.surface[2]==0);
  button(918,420,145,"Gentle drift",cfg.surface[0]==.57f&&cfg.surface[1]==32&&cfg.surface[2]==0);
  text(d,769,462,"Applies before erosion and weathering",15,muted);
 }
 if(panel==2){
  for(int i=0;i<5;i++){
   int y=224+i*37;
   text(d,770,y,i==4?"Peel passes":wearLabels[i]);
   if(i==4)sprintf_s(str,"%.0f",cfg.passes);else sprintf_s(str,i%2?"%.2f":"%.2f mm",cfg.wear[i]);text(d,965,y,str,16,green,"Consolas");
   int dx=int(286*(i==4?cfg.passes/120:cfg.wear[i]/wearMax[i]));
   box(d,774,y+26,286,2,RGB(195,195,195));box(d,774,y+26,dx,2,green);box(d,769+dx,y+21,11,12,green);
  }
  button(768,413,134,cfg.enabled?"Erosion on":"Erosion off",cfg.enabled!=0);
  button(907,413,156,cfg.weather?"Weathering on":"Weathering off",cfg.weather!=0);
  if(!cfg.detail)button(768,451,142,"Original edge",cfg.outline!=0);
  button(cfg.detail?768:918,451,cfg.detail?295:145,"Weak spots",false);
 }
 if(panel==4){
  for(int i=0;i<4;i++){
   int y=228+i*45;
   text(d,770,y,spotNames[i]);sprintf_s(str,i==2?"%.2f":"%.2f mm",spotValue(i));text(d,965,y,str,16,green,"Consolas");
   int dx=int(286*(spotValue(i)-spotMin[i])/(spotMax[i]-spotMin[i]));
   box(d,774,y+30,286,2,RGB(195,195,195));box(d,774,y+30,dx,2,green);box(d,769+dx,y+25,11,12,green);
  }
  button(768,413,136,"Back to wear",false);button(910,413,154,cfg.weather?"Weathering on":"Weathering off",cfg.weather!=0);
  button(768,451,295,"Pits and splits",false);
 }
 if(panel==5){
  for(int i=0;i<6;i++){
   int y=224+i*36;
   text(d,770,y,cfg.manual && i>=4?(i==4?"Cut angle":"Cut count"):damageLabels[i],16);
   float value=cfg.damage[i];
   if(i==0||i==2)sprintf_s(str,"%.0f %%",value*100);
   else sprintf_s(str,i==4?"%.0f deg":i==5?"%.0f":"%.2f mm",value);
   text(d,966,y,str,16,green,"Consolas");
   int dx=int(286*(value-damageMin[i])/(damageMax[i]-damageMin[i]));
   box(d,774,y+25,286,2,RGB(195,195,195));box(d,774,y+25,dx,2,green);box(d,769+dx,y+20,11,12,green);
  }
  button(768,448,92,cfg.damage[6]?"Split on":"Split off",cfg.damage[6]!=0);
  button(865,448,93,cfg.damage[7]?"Bottom":"Top",true);
  button(963,448,103,cfg.weather?"Wear on":"Wear off",cfg.weather!=0);
 }
 if(!cfg.detail && panel!=6){
 text(d,769,491,"Direction overlay",18);
 const char* options[]={"Off","L","R","T"}; for(int i=0;i<4;i++)button(769+74*i,518,69,options[i],cfg.overlay==i);
 float probeZ=cfg.v[0]+cfg.rightZ*cfg.x;
 sprintf_s(str,"X %+.2f  Y %+.2f  Z %.2f mm",cfg.pivotX+cfg.rightX*cfg.x,cfg.y,probeZ);
 text(d,769,564,str,16,green,"Consolas");
 if(data[0][3]<=cfg.diameter*.5f && probeZ>=0 && probeZ<=cfg.length){
  text(d,769,584,"Axis      X        Y        Z",16,muted,"Consolas");
  for(int i=0;i<6;i++){
   if(i==3)text(d,769,652,"Tensor    L 1    R .5    T .25",16,muted,"Consolas");
   sprintf_s(str,"%c     %+.3f   %+.3f   %+.3f","LRTXYZ"[i],data[i][0],data[i][1],data[i][2]);
   if(data[1][0]==0 && data[1][1]==0 && data[1][2]==0 && i>0)strcpy_s(str,"Undefined at pith");
   text(d,769,601+17*i+(i>=3?18:0),str,16,i<3?ink[i]:green,"Consolas");
  }
 }else text(d,769,604,"Probe outside branch",18,muted);
 }else if(panel!=6){
  if(panel==5){
   int opened=0;
   for(int i=0;i<cfg.damage[5];i++)opened+=cfg.faults[i][3]>0 && cfg.damage[6] && cfg.damage[2] && cfg.damage[3];
   button(768,487,112,"Manual",cfg.manual!=0);button(884,487,104,"Faults",!cfg.manual);
   sprintf_s(str,"%d open",opened);text(d,996,496,str,16);
   for(int j=0;j<2;j++){
    int y=527+46*j;
    text(d,770,y,j?"Peel passes":cfg.manual?"Tip radius":"Strain");
    sprintf_s(str,j?"%.0f":cfg.manual?"%.0f %%":"%.2f",j?cfg.passes:cfg.manual?cfg.tip*100:cfg.strain);text(d,965,y,str,16,green,"Consolas");
    int dx=int(286*(j?cfg.passes/120:cfg.manual?cfg.tip:cfg.strain/1.6f));
    box(d,774,y+30,286,2,RGB(195,195,195));box(d,774,y+30,dx,2,green);box(d,769+dx,y+25,11,12,green);
   }
  }else{
  text(d,769,496,"Growth rings",18);
  for(int j=0;j<2;j++){
   int y=527+46*j,k=4+j;
   text(d,770,y,labels[k]);sprintf_s(str,"%.2f mm",cfg.v[k]);text(d,965,y,str,16,green,"Consolas");
   int dx=int(286*(cfg.v[k]-low[k])/(high[k]-low[k]));
   box(d,774,y+30,286,2,RGB(195,195,195));box(d,774,y+30,dx,2,green);box(d,769+dx,y+25,11,12,green);
  }
  }button(769,625,142,"Preview hull",cfg.quality==1);button(918,625,145,"Fine hull",cfg.quality==3);
  float step=.625f*cfg.transverse/cfg.quality;
  sprintf_s(str,"%.3f mm XY    %.1f samples per ring",step,(cfg.v[4]+cfg.v[5])/step);text(d,769,667,str,14,muted,"Consolas");
 }
  if(panel==6){
   auto line=[&](int y,const char* label,float t,const char* value){
    text(d,770,y,label,16);text(d,971,y,value,16,green,"Consolas");
    box(d,774,y+27,286,2,RGB(195,195,195));box(d,774,y+27,int(286*t),2,green);box(d,769+int(286*t),y+22,11,12,green);
   };
   sprintf_s(str,"%.1f x",cfg.coreDensity);
   line(233,"Core ring density",(cfg.coreDensity-1)/7,str);
   text(d,770,279,"STL sampling resolution",19);
   for(int i=0;i<output::levelCount;i++){
    sprintf_s(str,"%dx",output::levels[i]);button(768+i*50,310,46,str,exportScale==output::levels[i]);
   }
   if(fillRadius)sprintf_s(str,"%.2f mm",fillRadius);else strcpy_s(str,"Off");
   line(360,"Export fill radius",fillRadius/2.5f,str);
   if(targetFaces)sprintf_s(str,"%u k",targetFaces/1000);else strcpy_s(str,"Off");
   line(406,"Target triangles",targetFaces?powf((targetFaces-10000)/1990000.f,.5f)*.96f+.04f:0,str);
   auto cost=output::estimate(exportScale,fillRadius);
   sprintf_s(str,"%d x %d x %d samples",output::gridWidth(exportScale),output::gridWidth(exportScale),hull::intervals(exportScale)+4);
   text(d,770,452,str,16,green,"Consolas");
   sprintf_s(str,"XY %.3f mm    Z %.3f mm",.625f*cfg.transverse/exportScale,cfg.length/hull::intervals(exportScale));
   text(d,770,475,str,16,green,"Consolas");
   sprintf_s(str,"%.0f %%",stlPercent);
   line(500,"STL output size",stlPercent<=100?(stlPercent-1)/279.f:(99+(stlPercent-100)/5)/279.f,str);
   sprintf_s(str,"%.1f MB STL    %.1f GB RAM",cost.mb,cost.ram/1000);text(d,770,541,str,16,green,"Consolas");
   sprintf_s(str,"About %.0f seconds",ceil(cost.seconds));text(d,770,561,str,16,muted);
   if(!output::active){
    button(768,601,143,"Save STL...",true);
    button(916,601,147,"Batch STL...",true);
   }else{
    auto& batch=output::series;
    if(output::active->cancel)strcpy_s(str,"Cancelling...");
    else if(batch.count)sprintf_s(str,"Cancel batch    %d / %d    %d %%",batch.done+1,batch.total(),output::percent());
    else sprintf_s(str,"Cancel export      %d %%",output::percent());
    button(768,601,295,str,true);
   }
   if(auto job=output::active){
    const char* names[]={"Starting","Sampling and meshing","Filling","Meshing","Decimating","Writing STL","Refining fibres","Smoothing"};
    box(d,769,641,292,7,RGB(203,203,203));box(d,769,641,int(2.92f*output::percent()),7,green);
    if(output::series.count)sprintf_s(str,"Seed %.0f    %s    %ld %%",job->model.spots[3],names[job->stage],job->progress);
    else strcpy_s(str,names[job->stage]);
    text(d,770,652,str,15);
   }else button(769,641,292,"Small STL   60k triangles   ~3 MB",targetFaces==60000);
   button(769,682,142,"Preview hull",cfg.quality==1);button(918,682,145,"Fine hull",cfg.quality==3);
  }
  for(int j=cfg.detail && panel!=6?0:1;j<2;j++){
   int y=685+42*j;
   text(d,770,y,j?"Seed":"Fibre contrast",16);
   if(j)sprintf_s(str,"%.0f",cfg.spots[3]);
   else sprintf_s(str,j?"%.2f mm":"%.2f x",j?fillRadius:cfg.sideWear);
   text(d,966,y,str,16,green,"Consolas");
   int dx=int(286*(j?(cfg.spots[3]-1)/99:cfg.sideWear/5));
   box(d,774,y+26,286,2,RGB(195,195,195));box(d,774,y+26,dx,2,green);box(d,769+dx,y+21,11,12,green);
  }
 button(769,777,79,"Reset",false);button(856,777,207,output::active?"Export in progress":"Model and export",panel==6);
 SetViewportOrgEx(d,0,0,nullptr);
}

int drag=-1;
bool dirty=true,hullDirty=true;
int lastX,lastY;
void zoomAt(bool model,float ratio,float u,float v){
 float& zoom=model?cfg.hullZoom:cfg.detailZoom;
 float& px=model?cfg.hullX:cfg.panX;
 float& py=model?cfg.hullY:cfg.panY;
 float next=std::clamp(zoom*ratio,1.f,12.f);
 float extent=(model?1.f:.5f)*(1-1/next);
 px=std::clamp(px+u*(1/zoom-1/next),-extent,extent);
 py=std::clamp(py+v*(1/zoom-1/next),-extent,extent);
 zoom=next;
}
LRESULT CALLBACK events(HWND win,UINT msg,WPARAM wp,LPARAM lp){
 RECT r;GetClientRect(win,&r);
 if(msg==WM_LBUTTONUP || msg==WM_RBUTTONUP || msg==WM_MOUSEWHEEL ||
    msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || (msg==WM_MOUSEMOVE && drag>=0))
  SetTimer(win,2,650,nullptr);
 switch(msg){
 case WM_COMMAND:{
  KillTimer(win,2);
  switch(LOWORD(wp)){
   case MENU_SAVE:session::choosePreset(win,true);break;
   case MENU_LOAD:session::choosePreset(win,false);break;
   case MENU_MILL:mill::open(win);break;
   case MENU_MAKER:{
    auto path=session::location(L"LigninMaker.exe");
    STARTUPINFOW start{sizeof(start)};PROCESS_INFORMATION proc{};
    if(!session::save(session::location(L"lignin.ini")))
     MessageBoxW(win,L"Could not save current settings for Maker.",L"Lignin",MB_ICONWARNING);
    else if(CreateProcessW(path.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&start,&proc)){
     CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
    }else MessageBoxW(win,L"Cannot launch LigninMaker.exe. Run build.cmd.",L"Lignin",MB_ICONWARNING);
    break;
   }
   case MENU_TRUNK:cfg.sawn=0;break;
   default:return DefWindowProcA(win,msg,wp,lp);
  }
  dirty=hullDirty=true;InvalidateRect(win,nullptr,FALSE);SetTimer(win,2,650,nullptr);
  return 0;
 }
 case WM_TIMER:
  if(wp==2){KillTimer(win,2);session::save(session::location(L"lignin.ini"));}
  else output::poll(win);
  return 0;
 case WM_CLOSE:if(output::active){MessageBoxA(win,"Export is running. Finish or cancel it in the export panel first.","Lignin",MB_OK);return 0;}
  KillTimer(win,2);
  if(!session::save(session::location(L"lignin.ini")))
   MessageBoxA(win,"Could not save lignin.ini beside the application.","Lignin",MB_ICONWARNING);
  break;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT p;auto dc=BeginPaint(win,&p);
  if(dirty){render();dirty=false;}
  if(hullDirty){hull::draw();hullDirty=false;}
  auto mem=CreateCompatibleDC(dc);auto bmp=CreateCompatibleBitmap(dc,W,H);auto old=SelectObject(mem,bmp);
  paint(mem);SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
  StretchBlt(dc,0,0,r.right,r.bottom,mem,0,0,W,H,SRCCOPY);
  SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);EndPaint(win,&p);return 0;}
 case WM_CAPTURECHANGED:drag=-1;return 0;
 case WM_MOUSEWHEEL:{
  POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(win,&pt);
  float x=pt.x*float(W)/std::max(1L,r.right),y=pt.y*float(H)/std::max(1L,r.bottom);
  float ratio=powf(1.28f,GET_WHEEL_DELTA_WPARAM(wp)/120.f);
  if(x>=748&&x<=1048&&y>=76&&y<=676){
   zoomAt(true,ratio,(x-898)/125,(376-y)/300);hullDirty=true;
  }else if(x>=16&&x<=736&&y>=76&&y<=796){
   zoomAt(false,ratio,(x-376)/720,(y-436)/720);dirty=true;
  }
  InvalidateRect(win,nullptr,FALSE);return 0;
 }
 case WM_RBUTTONUP:case WM_LBUTTONUP:ReleaseCapture();return 0;
 case WM_MOUSEMOVE:if(drag<0)return 0;[[fallthrough]];
 case WM_RBUTTONDOWN:case WM_LBUTTONDOWN:{
  int x=GET_X_LPARAM(lp)*W/std::max(1L,r.right),y=GET_Y_LPARAM(lp)*H/std::max(1L,r.bottom);
  bool branches=panel==1;
  if(msg==WM_RBUTTONDOWN){
   if(x>=748&&x<1048&&y>=76&&y<676)drag=22;
   else if(x>=16&&x<736&&y>=76&&y<796)drag=21;
   else return 0;
   lastX=x;lastY=y;SetCapture(win);
  }else if(msg==WM_LBUTTONDOWN){
   float prevDetail=cfg.detail;
   if(y>=9&&y<=56){
    if(x>=16&&x<=92)cfg.detail=0;
    if(x>=96&&x<=153){cfg.detail=1;if(panel!=5 && panel!=7 && panel!=8)panel=2;}
    if(x>=157&&x<=212){cfg.detail=15;if(panel!=5 && panel!=7 && panel!=8)panel=2;}
    if(!cfg.detail){
     if(x>=228&&x<=285)cfg.rotate(90);
     if(x>=293&&x<=350)cfg.rotate(0);
     if(x>=382&&x<=726)drag=7;
    }else if(cfg.detail<15){
     if(x>=228&&x<=282)cfg.detail=1;
     if(x>=286&&x<=361)cfg.detail=2;
     int step=cfg.branch[0]>4?30:82;
      if(x>=368&&x<368+step*cfg.branch[0])cfg.detail=float(3+(x-368)/step);
    }
    if(x>=1069&&x<=1378){
     if(cfg.detail)cfg.display=x<1145?0.f:x<1201?1.f:x<1287?2.f:3.f;else drag=8;
    }
    if(x>=866&&x<=967)cfg.branch[7]=1-cfg.branch[7];
    if(x>=976&&x<=1047){cfg.branch[5]=1.08f;cfg.branch[6]=.32f;cfg.hullZoom=1;cfg.hullX=cfg.hullY=0;}
   }
   else if(!cfg.detail&&x>=16&&x<736&&y>=76&&y<796)drag=6;
   else if(cfg.detail&&x>=16&&x<736&&y>=76&&y<796){drag=21;lastX=x;lastY=y;}
   else if(x>=748&&x<1048&&y>=76&&y<676){drag=9;lastX=x;lastY=y;}
   else if(x>=755&&x<=1043&&abs(y-719)<17)drag=12;
   else if(x>=755&&x<=1043&&abs(y-774)<17)drag=13;
   else if(x>=1075&&x<=1376){
    x-=310;
    if(y>=92&&y<=126){
     if(!cfg.detail)cfg.mode=x>=916;else if(x<831)cfg.fit();else if(x<922)zoomAt(false,1.6f,0,0);else panel=5;
    }
    if(cfg.detail && panel!=6){
     if(abs(y-711)<14)drag=38;

     if(panel==5 && y>=487 && y<=521 && x<990){cfg.manual=x<882;cfg.damage[6]=1;}
     if(abs(y-558)<14)drag=panel==5?36:27;
     if(abs(y-604)<14)drag=panel==5?37:28;
     if(y>=625&&y<=659)cfg.quality=x<916?1.f:3.f;
    }
    if(abs(y-753)<14)drag=39;
    if(panel==6){
     if(abs(y-261)<15)drag=40;
     if(abs(y-388)<15)drag=41;
     if(abs(y-434)<15)drag=42;
     if(abs(y-528)<15)drag=43;
     if(y>=310&&y<=344){exportScale=output::levels[std::clamp((x-768)/50,0,output::levelCount-1)];}
     if(y>=601&&y<=635){
      if(output::active)InterlockedExchange(&output::active->cancel,1);
      else if(x>=916)output::batch(win);
      else if(x<=911)output::start(win);
      InvalidateRect(win,nullptr,FALSE);return 0;
     }
     if(!output::active && y>=641&&y<=675)targetFaces=60000;
     if(y>=682&&y<=716)cfg.quality=x<916?1.f:3.f;
    }
    if(!cfg.detail&&panel!=6&&y>=518&&y<=552)cfg.overlay=float(std::min(3,(x-765)/74));
    if(y>=777&&y<=811){
     if(x<852)session::reset();
     else{
      panel=6;InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);
      if(!output::active)output::batch(win);
      SetTimer(win,2,650,nullptr);InvalidateRect(win,nullptr,FALSE);return 0;
     }
    }
    if(y>=186&&y<=220){
     for(int i=0;i<6;i++)if(x>=tabX[i]&&x<tabX[i+1])panel=tabPage[i];
     if(panel==8 && cfg.scars[0])focusCut();
     if(panel==7){cfg.detail=1;cfg.display=0;cfg.fit();}
    }
    if(panel==8){
     if(y>=228&&y<=262)cfg.scars[6]=x<874?0.f:x<972?1.f:2.f;
     for(int i=0;i<6;i++)if(abs(y-290-32*i)<12)drag=70+i;
     if(y>=457&&y<=491&&cfg.scars[0]){if(x>=919)shownCut++;focusCut();}
    }
    if(panel==7){
     if(y>=229&&y<=263){
      editPoint=x>=916;
      if((!editPoint && x>=853 && x<=910)||(editPoint && x>=1007))
       cfg.trim[0]=float(int(cfg.trim[0])^(editPoint?2:1));
      cfg.detail=1;cfg.display=0;
     }
     if(int(cfg.trim[0])&(editPoint?2:1)){
      if(!editPoint && y>=452 && y<=486)cfg.radialChop=x>=916?1.f:0.f;
      for(int row=0;row<(editPoint?7:5);row++)
       if(abs(y-292-row*(editPoint?32:37))<12)drag=50+trimIndex(row);
     }

    }
    if(abs(y-168)<17)drag=0;
    if(panel==5){
     for(int i=0;i<6;i++)if(abs(y-250-36*i)<11)drag=30+i;
     if(y>=448&&y<=482){
      if(x<862)cfg.damage[6]=1-cfg.damage[6];
      else if(x<961){cfg.damage[7]=1-cfg.damage[7];if(cfg.detail==1||cfg.detail==2)cfg.detail=1+cfg.damage[7];}
      else cfg.weather=1-cfg.weather;
     }
    }else if(panel==4){
     for(int i=0;i<4;i++)if(abs(y-259-45*i)<15)drag=23+i;
     if(y>=413&&y<=447){if(x<905)panel=2;else cfg.weather=1-cfg.weather;}
     if(y>=451&&y<=485)panel=5;
    }else if(panel==2){
     for(int i=0;i<5;i++)if(abs(y-250-37*i)<13)drag=i==4?37:14+i;
     if(y>=413&&y<=447){
      if(x<905)cfg.enabled=1-cfg.enabled;else cfg.weather=1-cfg.weather;
     }
     if(y>=451&&y<=485){
      if(!cfg.detail&&x<915)cfg.outline=1-cfg.outline;
      else {panel=4;cfg.detail=15;cfg.weather=1;}
     }
    }
    if(panel==3){
     if(y>=379&&y<=413)panel=5;
     for(int i=0;i<3;i++)if(abs(y-262-48*i)<16)drag=18+i;
     if(y>=420&&y<=454){
      cfg.surface[0]=x<916?0:.57f;cfg.surface[1]=32;cfg.surface[2]=0;
     }
    }
    for(int i=1;i<(panel>=2?1:branches?7:8);i++){
     if(!branches && cfg.detail && (i==4||i==5))continue;
     int row=!branches && cfg.detail && i>=6?i-2:i;
     int cy=branches?260+42*(i-1):252+37*(row-1);
     if(abs(y-cy)<(branches?18:11))drag=branches&&i==6?29:i>=6?10+i-6:i;
    }
    x+=310;
   }
   if(prevDetail!=cfg.detail)cfg.fit();
   if(drag>=0)SetCapture(win);
  }
  if(drag==21||drag==22){
   if(drag==21){cfg.panX-=(x-lastX)/(720*cfg.detailZoom);cfg.panY-=(y-lastY)/(720*cfg.detailZoom);}
   else{cfg.hullX-=(x-lastX)/(125*cfg.hullZoom);cfg.hullY+=(y-lastY)/(300*cfg.hullZoom);}
   zoomAt(drag==22,1,0,0);lastX=x;lastY=y;
  }else if(drag==9){
   cfg.branch[5]-=(x-lastX)*.013f;
   cfg.branch[6]=std::clamp(cfg.branch[6]+(y-lastY)*.011f,-1.56f,1.56f);
   lastX=x;lastY=y;
  }else if(drag>=70){
   int i=drag-70;
   float t=std::clamp((x-1084)/286.f,0.f,1.f);
   float value=scarMin[i]+t*(scarMax[i]-scarMin[i]);
   cfg.scars[i]=(i==0||i==3||i==5)?roundf(value):value;
   if(i==0||i==5){shownCut=0;focusCut();}
  }else if(drag>=50){
   int i=drag-50;
   float v=trimMin[i]+(trimMax[i]-trimMin[i])*std::clamp((x-1084)/286.f,0.f,1.f);
   trimValue(i)=(i==3||i==4||i==5||i==7||i==11)?roundf(v):v;
  }else if(drag==43){
   int tick=int(roundf(279*std::clamp((x-1084)/286.f,0.f,1.f)));
   stlPercent=float(tick<=99?1+tick:100+5*(tick-99));
   InvalidateRect(win,nullptr,FALSE);return 0;
  }else if(drag==42){
   float t=std::clamp((x-1084)/286.f,0.f,1.f);
   float f=(t-.04f)/.96f;
   targetFaces=t<.04f?0:10000*unsigned(1+roundf(199*f*f));
   InvalidateRect(win,nullptr,FALSE);return 0;
  }else if(drag==40 || drag==41){
   float t=std::clamp((x-1084)/286.f,0.f,1.f);
   if(drag==40)cfg.coreDensity=1+.1f*roundf(70*t);
   else {fillRadius=.05f*roundf(50*t);InvalidateRect(win,nullptr,FALSE);return 0;}
  }else if(drag==38 || drag==39){
   float t=std::clamp((x-1084)/286.f,0.f,1.f);
   if(drag==38){cfg.sideWear=t*5;cfg.weather=1;}
   else cfg.spots[3]=1+roundf(t*99);
  }else if(drag==36 || drag==37){
   float t=std::clamp((x-1084)/286.f,0.f,1.f);
   if(drag==36){if(cfg.manual)cfg.tip=t;else cfg.strain=1.6f*t;cfg.damage[6]=1;}
   else{cfg.passes=roundf(120*t);cfg.weather=1;}
  }else if(drag>=30){
   int k=drag-30;
   float value=damageMin[k]+(damageMax[k]-damageMin[k])*std::clamp((x-1084)/286.f,0.f,1.f);
   cfg.damage[k]=k>=4?roundf(value):value;
   if(k<2)cfg.weather=1;else cfg.damage[6]=1;
  }else if(drag==29){cfg.extension=7*std::clamp((x-1084)/286.f,0.f,1.f);
  }else if(drag>=27){
   int i=drag-23;
   cfg.v[i]=low[i]+(high[i]-low[i])*std::clamp((x-1084)/286.f,0.f,1.f);
  }else if(drag>=23){
   int i=drag-23;
   spotValue(i)=spotMin[i]+(spotMax[i]-spotMin[i])*std::clamp((x-1084)/286.f,0.f,1.f);
   if(i==3)cfg.weather=1;
  }else if(drag>=18){
   int i=drag-18;
   cfg.surface[i]=surfaceMin[i]+(surfaceMax[i]-surfaceMin[i])*std::clamp((x-1084)/286.f,0.f,1.f);
  }else if(drag>=14){
   cfg.wear[drag-14]=wearMax[drag-14]*std::clamp((x-1084)/286.f,0.f,1.f);
  }else if(drag==12){
   float len=roundf(30+470*std::clamp((x-765)/268.f,0.f,1.f));
   cfg.v[0]=std::min(len,cfg.v[0]*(len/cfg.length));cfg.length=len;
  }else if(drag==13){
   float old=cfg.spanScale();
   cfg.diameter=.5f*roundf(16+64*std::clamp((x-765)/268.f,0.f,1.f));
   float ratio=cfg.spanScale()/old;cfg.x*=ratio;cfg.y*=ratio;cfg.pivotX*=ratio;
  }else if(drag>=10)cfg.warp[drag-10]=std::clamp((x-1084)/286.f,0.f,1.f);
  else if(drag==6){cfg.x=cfg.spanScale()*std::clamp((x-376)/(24*cfg.detailZoom)+30*cfg.panX,-15.f,15.f);cfg.y=cfg.spanScale()*std::clamp((436-y)/(24*cfg.detailZoom)-30*cfg.panY,-15.f,15.f);}
  else if(drag==7)cfg.rotate(roundf(std::clamp((x-554)*90.f/165,-90.f,90.f)));
  else if(drag==8)cfg.pivotX=roundf(cfg.spanScale()*std::clamp((x-1221)*12.f/145,-12.f,12.f)*10)/10;
  else if(drag==0)cfg.v[0]=cfg.length*std::clamp((x-1084)/286.f,0.f,1.f);
  else if(drag>0 && branches){
   int k=drag-1;
   float value=sideLow[k]+(sideHigh[k]-sideLow[k])*std::clamp((x-1084)/286.f,0.f,1.f);
   cfg.branch[k]=(k==0||k==2||k==3)?roundf(value):value;
   if(cfg.detail<15 && cfg.detail>cfg.branch[0]+2)cfg.detail=1;
  }else if(drag>=0)cfg.v[drag]=low[drag]+(high[drag]-low[drag])*std::clamp((x-1084)/286.f,0.f,1.f);
  if(drag!=9&&drag!=22)dirty=true;
  if(drag!=6&&drag!=21)hullDirty=true;
  InvalidateRect(win,nullptr,FALSE);return 0;}
 }
 return DefWindowProcA(win,msg,wp,lp);
}
void snapshot(const char* path,HWND dialog=nullptr){
  RECT area={0,0,::W,::H};if(dialog)GetClientRect(dialog,&area);
  int W=area.right,H=area.bottom;
  BITMAPINFO info=bitmap();info.bmiHeader.biWidth=W;info.bmiHeader.biHeight=-H;
  auto dc=CreateCompatibleDC(nullptr);void* raw=nullptr;
  auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&raw,nullptr,0);
  auto old=SelectObject(dc,bmp);
  if(dialog)PrintWindow(dialog,dc,PW_CLIENTONLY);else paint(dc);
  GdiFlush();
  BITMAPFILEHEADER f={};f.bfType=0x4D42;f.bfOffBits=sizeof(f)+sizeof(info.bmiHeader);f.bfSize=f.bfOffBits+W*H*4;
  FILE* fp=nullptr;fopen_s(&fp,path,"wb");
  if(fp){fwrite(&f,sizeof(f),1,fp);fwrite(&info.bmiHeader,sizeof(info.bmiHeader),1,fp);fwrite(raw,W*4,H,fp);fclose(fp);}
  SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
 };
// Run the actual compute kernel against a machined block. The two
// narrow walls straddle the groove, with open air beyond both walls.
bool checkOcclusion(){
 constexpr int W=64,H=32,D=32;
 struct Cell{float distance,weakness;};
 std::vector<Cell> cells(W*H*D);
 for(int z=0;z<D;z++)for(int y=0;y<H;y++)for(int x=0;x<W;x++){
  float block=float(std::max(z-16,x-44));
  float walls=std::max(abs(abs(x-10)-4)-1.5f,float(z-25));
  cells[(z*H+y)*W+x]={std::clamp(std::min(block,walls),-1.5f,1.5f),y==7?.18f:1.5f};
 }
 D3D11_TEXTURE3D_DESC desc={};
 desc.Width=W;desc.Height=H;desc.Depth=D;desc.MipLevels=1;desc.Format=DXGI_FORMAT_R32G32_FLOAT;
 desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 ComPtr<ID3D11Texture3D> input,output,read;
 D3D11_SUBRESOURCE_DATA src={cells.data(),W*sizeof(Cell),W*H*sizeof(Cell)};
 check(dev->CreateTexture3D(&desc,&src,&input));
 ComPtr<ID3D11ShaderResourceView> view;
 check(dev->CreateShaderResourceView(input.Get(),nullptr,&view));
 desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
 check(dev->CreateTexture3D(&desc,nullptr,&output));
 ComPtr<ID3D11UnorderedAccessView> dest;
 check(dev->CreateUnorderedAccessView(output.Get(),nullptr,&dest));
 desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 check(dev->CreateTexture3D(&desc,nullptr,&read));
 Settings fixture;fixture.voxelPitch=.235f;fixture.wear[3]=0;
 ctx->UpdateSubresource(buf.Get(),0,nullptr,&fixture,0,0);
 ctx->CSSetShader(peelCS.Get(),nullptr,0);
 ctx->CSSetConstantBuffers(0,1,buf.GetAddressOf());ctx->CSSetSamplers(0,1,linearClamp.GetAddressOf());
 ctx->CSSetShaderResources(2,1,view.GetAddressOf());
 ctx->CSSetUnorderedAccessViews(0,1,dest.GetAddressOf(),nullptr);
 ctx->Dispatch(W/8,H/8,D/4);
 ID3D11UnorderedAccessView* none=nullptr;ID3D11ShaderResourceView* empty=nullptr;
 ctx->CSSetUnorderedAccessViews(0,1,&none,nullptr);ctx->CSSetShaderResources(2,1,&empty);
 ctx->CSSetShader(nullptr,nullptr,0);
 ctx->CopyResource(read.Get(),output.Get());
 D3D11_MAPPED_SUBRESOURCE map;
 check(ctx->Map(read.Get(),0,D3D11_MAP_READ,0,&map));
 auto loss=[&](int x,int y){
  auto row=(Cell*)((char*)map.pData+16*map.DepthPitch+y*map.RowPitch);
  return row[x].distance*fixture.voxelPitch;
 };
 float floor=loss(10,16),flat=loss(27,16),rim=loss(44,16),strong=loss(27,7);
 ctx->Unmap(read.Get(),0);
 FILE* log=nullptr;fopen_s(&log,"occlusion.partial","w");
 if(log){fprintf(log,"Single pass mm: sheltered %.6f flat %.6f rim %.6f strong flat %.6f\n",floor,flat,rim,strong);fclose(log);}
 return floor>=0 && floor<flat*.5f && flat>strong*10 && rim>flat*2;
}

// Sample the exported surface along the local outward direction at
// each hinge, just inside the ramp. The outermost triangle is visible.
void inspectCutExport(){
 FILE* in=nullptr;fopen_s(&in,"stick-cuts-60k.stl","rb");
 if(!in)return;
 fseek(in,80,SEEK_SET);unsigned n=0;
 if(fread(&n,4,1,in)!=1||n>1000000){fclose(in);return;}
 float front[24];std::fill_n(front,24,-1000.f);
 for(unsigned j=0;j<n;j++){
  hull::V tri[4];unsigned short tag;
  if(fread(tri,12,4,in)!=4||fread(&tag,2,1,in)!=1)break;
  for(int i=0;i<int(cfg.scars[0]);i++){
   auto m=cfg.slashes[i];auto anchor=cfg.anchors[i];
   float z=m[2]+cfg.bevels[i][2]*.38f;
   if(z<std::min({tri[1].z,tri[2].z,tri[3].z})||z>std::max({tri[1].z,tri[2].z,tri[3].z}))continue;
   float t[3],h[3],radius[3];
   for(int k=0;k<3;k++){
    auto v=tri[k+1];float x=v.x-anchor[0],y=v.y-anchor[1];
    t[k]=y*m[0]-x*m[1];h[k]=v.z-z;radius[k]=x*m[0]+y*m[1];
   }
   float a=t[1]*h[2]-t[2]*h[1],b=t[2]*h[0]-t[0]*h[2],c=t[0]*h[1]-t[1]*h[0];
   if((a>=0&&b>=0&&c>=0)||(a<=0&&b<=0&&c<=0)){
    if(fabsf(a+b+c)>1e-8f)front[i]=std::max(front[i],(a*radius[0]+b*radius[1]+c*radius[2])/(a+b+c));
   }
  }
 }
 fclose(in);
 FILE* log=nullptr;fopen_s(&log,"compact-check.partial","w");
 if(!log)return;
 Settings original=cfg;original.updateLimbs();
 for(int i=0;i<int(cfg.scars[0]);i++)
  fprintf(log,"Cut %d  planned %.2f mm  observed %.2f mm\n",i+1,original.anchors[i][0],original.anchors[i][0]-front[i]);
 fclose(log);
}

int test(){
 if(!checkOcclusion())return 98;
 // Exercise the binary writer without resampling the model.
 hull::triangles={{{1,2,3},{}},{{11,2,3},{}},{{1,22,3},{}}};
 for(float percent:{10.f,100.f,200.f}){
  output::Job job{};job.sizePercent=percent;
  FILE* test=nullptr;fopen_s(&test,"scale-test.partial","w+b");if(!test)return 123;
  output::emit(test,job);rewind(test);
  hull::V record[4];auto count=fread(record,sizeof(hull::V),4,test);fclose(test);
  if(count!=4||job.faces!=1||record[0].z!=1)return 124;
  for(int i=0;i<3;i++){
   auto delta=record[i+1]-hull::triangles[i].p*(percent/100.f);
   if(delta.x||delta.y||delta.z)return 125;
  }
 }
 hull::triangles.clear();DeleteFileW(L"scale-test.partial");
 // Changing seed must spread both attachment heights across the stem.
 float lo[]={100,100},hi[]={0,0};
 for(int seed=1;seed<=100;seed++){
  Settings check;check.spots[3]=float(seed);check.updateLimbs();
  for(int j=0;j<2;j++){
   lo[j]=std::min(lo[j],check.roots[j][2]);hi[j]=std::max(hi[j],check.roots[j][2]);
  }
  if(fabsf(check.roots[1][2]-check.roots[0][2])<12.99f)return 71;
  if(seed<4)printf("Seed %d heights %.1f %.1f mm\n",seed,check.roots[0][2],check.roots[1][2]);
 }
 if(hi[0]-lo[0]<60 || hi[1]-lo[1]<60)return 72;
 Settings rings;rings.updateLimbs();
 Settings thin=rings,large=rings;
 thin.diameter=12;large.diameter=40;thin.updateLimbs();large.updateLimbs();
 if(thin.ringProfileRadius()!=6 || rings.ringProfileRadius()!=10 ||
    fabsf(large.ringProfileRadius()*large.ringProfileRadius()-200.f)>.001f)return 158;
 // A 40 mm trunk reaches full outer spacing at 13.29 mm from the pith.
 for(int i=1;i<32;i++){
  float edge=large.ringStarts[i-1]+large.v[5],gap=large.ringStarts[i]-edge;
  if(edge<=3.95f && fabsf(gap-.016f)>.0001f)return 159;
  if(edge>=13.30f && fabsf(gap-.4f)>.0001f)return 160;
 }
 for(int j=1;j<127;j++){
  float gap=rings.ringStarts[j]-rings.ringStarts[j-1]-rings.v[5];
  float r=rings.ringStarts[j-1]+rings.v[5];
  if(r<=2.8f && fabsf(gap-.016f)>.0001f)return 73;
  if(r>=9.4f && fabsf(gap-.4f)>.0001f)return 74;
  if(j>1 && gap+.0001f<rings.ringStarts[j-1]-rings.ringStarts[j-2]-rings.v[5])return 75;
 }
 render();
 hull::draw();
 if(hull::color[hull::Ht/2*hull::B+hull::B/2]==hull::color[0])return 20;

 
 cfg.detail=1;render();snapshot("rings-new.bmp");
 std::vector<unsigned> top(pixels,pixels+N*N);
 cfg.weather=1;render();
 if(!memcmp(top.data(),pixels,sizeof(pixels)))return 36;
 cfg.passes=0;render();if(memcmp(top.data(),pixels,sizeof(pixels)))return 53;
 cfg.passes=10;
 cfg.weather=0;
 cfg.detail=2;render();
 cfg.detail=3;render();
 cfg.detail=4;render();
 cfg.detail=0;render();

 std::vector<unsigned> unmarked(hull::color,hull::color+hull::B*hull::Ht);
 cfg.branch[7]=1;hull::draw();
 if(!memcmp(unmarked.data(),hull::color,sizeof(hull::color)))return 26;
 if(hull::builds!=1)return 21;
 cfg=Settings{};cfg.enabled=0;hull::draw();render();
 if(hull::builds!=2)return 22;
 std::vector<float> fresh=hull::field;
 cfg.enabled=1;cfg.wear[0]=0;hull::draw();
 if(memcmp(fresh.data(),hull::field.data(),fresh.size()*sizeof(float)))return 30;
 cfg=Settings{};hull::draw();
 int lost=0;
 for(size_t i=0;i<fresh.size();i++){
  if(fresh[i]>0 && hull::field[i]<0)return 31;
  lost+=fresh[i]<0 && hull::field[i]>=0;
 }
 if(lost<100)return 32;
 cfg.rotate(0);cfg.v[0]=cfg.length-9;render();
 cfg=Settings{};cfg.detail=15;cfg.weather=1;hull::draw();render();
 std::vector<float> wornSide=hull::field;
 cfg.weather=0;hull::draw();
 int grooves=0;
 for(size_t i=0;i<fresh.size();i++){
  if(hull::field[i]>0 && wornSide[i]<0)return 37;
  grooves+=hull::field[i]<0 && wornSide[i]>=0;
 }
 if(grooves<10)return 38;
 cfg.enabled=0;hull::draw();render();
 float originalProbe[6][4];memcpy(originalProbe,data,sizeof(data));
 int before=hull::builds;
 cfg.surface[3]=0;hull::draw();render();
 if(before!=hull::builds)return 39;
 cfg.surface[3]=1;cfg.surface[0]=0;hull::draw();render();
 int inward=0,outward=0;
 for(size_t i=0;i<fresh.size();i++){
  inward+=fresh[i]>0 && hull::field[i]<0;
  outward+=fresh[i]<0 && hull::field[i]>0;
 }
 if(inward<100 || outward<100)return 40;
 for(int i=0;i<6;i++)for(int j=0;j<3;j++)
  if(fabsf(data[i][j]-originalProbe[i][j])>.00001f)return 41;
 // Isolate differential wear on the same stock with uniform exposure.
 cfg=Settings{};cfg.wear[1]=cfg.wear[2]=0;hull::draw();
 std::vector<float> uniform=hull::field;
 cfg.wear[1]=1;hull::draw();int saved=0;
 for(size_t i=0;i<fresh.size();i++){
  if(uniform[i]<0 && hull::field[i]>=0)return 33;
  saved+=uniform[i]>=0 && hull::field[i]<0;
 }
 if(saved<100)return 34;
 cfg.wear[3]=1;hull::draw();
 for(size_t i=0;i<fresh.size();i++)if(fresh[i]>0 && hull::field[i]<0)return 35;
 cfg.enabled=0;cfg.branch[0]=0;
 cfg.surface[0]=0;
 cfg.warp[0]=cfg.warp[1]=cfg.mode=1;
 for(float len:{30.f,200.f})for(float dia:{8.f,40.f}){
  cfg.length=len;cfg.diameter=dia;cfg.v[1]=0;cfg.v[3]=0;cfg.v[2]=0;
  hull::draw();float top=0,bottom=len,xmax=0;
  for(auto& v:hull::triangles){
   top=std::max(top,v.p.z);bottom=std::min(bottom,v.p.z);xmax=std::max(xmax,v.p.x);
  }
  if(!(fabsf(top-len)<.002f && fabsf(bottom)<.002f && xmax>.5f*dia && xmax<.65f*dia))return 29;
 }
 cfg=Settings{};
 cfg.branch[0]=4;cfg.branch[1]=4.5f;cfg.branch[3]=55;cfg.branch[4]=5;
 cfg.v[1]=2.4f;cfg.v[2]=-180;cfg.v[3]=cfg.warp[0]=cfg.warp[1]=1;
 hull::draw();
 for(const auto& v:hull::triangles){
  if(!(fabsf(v.p.x)<21 && fabsf(v.p.y)<21 && v.p.z>=-.001f && v.p.z<=100.001f))return 28;
 }
 cfg=Settings{};sample();
 for(int i=0;i<2;i++){
  cfg=Settings{};sample();float prev[6][4];memcpy(prev,data,sizeof(data));
  cfg.warp[i]=0;sample();
  if(!memcmp(prev+3,data+3,3*sizeof(data[0])))return 23+i;
 }
 cfg=Settings{};render();
 if(pixels[N*N/2+N/2]==pixels[0])return 4;
 FILE* out=nullptr;fopen_s(&out,"slice.bmp","wb");if(!out)return 5;
 auto b=bitmap();BITMAPFILEHEADER f={};f.bfType=0x4D42;f.bfOffBits=sizeof(f)+sizeof(b.bmiHeader);f.bfSize=f.bfOffBits+sizeof(pixels);
 fwrite(&f,sizeof(f),1,out);fwrite(&b.bmiHeader,sizeof(b.bmiHeader),1,out);fwrite(pixels,sizeof(pixels),1,out);fclose(out);
 cfg.branch[0]=0; for(int n=0;n<200;n++){
  cfg.v[0]=float(n%101);cfg.v[1]=2.4f;cfg.v[2]=n%2?180.f:-180.f;cfg.v[3]=1;cfg.x=7*cosf(n*.71f);cfg.y=7*sinf(n*.71f);sample();
  if(!(data[0][2]>0))return 6;
  for(int i=0;i<3;i++)for(int j=0;j<3;j++){
   float dot=0,av=0;
   for(int k=0;k<3;k++){dot+=data[i][k]*data[j][k];av+=data[3+j][k]*data[i][k];}
   if(!(fabs(dot-(i==j))<.001 && fabs(av-data[i][j]/(1<<i))<.001))return 7;
  }
 }
 // Match a probe in each oblique plane to an independent XY query.
 for(int a=-90;a<=90;a+=15){
  cfg=Settings{};cfg.pivotX=1;cfg.rotate(float(a));sample();
  float observed[6][4];memcpy(observed,data,sizeof(data));
  double theta=a*3.141592653589793/180;
  cfg=Settings{};cfg.x=float(1+5*sin(theta));cfg.v[0]=float(46+5*cos(theta));sample();
  for(int i=0;i<6;i++)for(int j=0;j<4;j++)
   if(!(fabs(observed[i][j]-data[i][j])<.002))return 9;
 }
 cfg=Settings{};cfg.rotate(0);cfg.overlay=1;render();
 fopen_s(&out,"yz.bmp","wb");if(!out)return 10;
 fwrite(&f,sizeof(f),1,out);fwrite(&b.bmiHeader,sizeof(b.bmiHeader),1,out);fwrite(pixels,sizeof(pixels),1,out);fclose(out);
 // On either approach to a knot, following L should preserve both parent
 // fibre coordinates. Test outside the joint where the branch has its own UV.
 cfg=Settings{};cfg.branch[0]=1;
 cfg.v[1]=cfg.v[2]=cfg.v[3]=cfg.warp[0]=cfg.warp[1]=0;
 cfg.updateLimbs();
 for(int side:{-1,1})for(int end:{-1,1}){
  auto axis=cfg.limbs[0],root=cfg.roots[0];
  float h=hypotf(axis[0],axis[1]),dx=axis[0]/h,dy=axis[1]/h;
  float x=root[0]+7*dx-side*root[3]*dy,y=root[1]+7*dy+side*root[3]*dx;
  float z=root[2]+(7*axis[2]+end*4.1f*root[3])/h;
  cfg.x=x;cfg.y=y;cfg.v[0]=z;sample();
  float lx=data[0][0],ly=data[0][1],lz=data[0][2];
  if(!(side*end*(ly*dx-lx*dy)<-.01f))return 151;
  auto step=[&](float d){cfg.x=x+d*lx;cfg.y=y+d*ly;cfg.v[0]=z+d*lz;sample();};
  step(-.01f);
  float u=data[3][3],v=data[4][3];
  step(.01f);
  if(!(hypotf(data[3][3]-u,data[4][3]-v)<.0002f))return 152;
 }
 // Compare the same world location before and after each limb is added.
 for(int n=0;n<4;n++){
  cfg=Settings{};cfg.updateLimbs();
  auto a=cfg.limbs[n],root=cfg.roots[n];
  cfg.x=root[0]+10*a[0]-.45f*a[1];
  cfg.y=root[1]+10*a[1]+.45f*a[0];
  cfg.v[0]=root[2]+10*a[2];
  cfg.branch[0]=float(n);sample();
  float old[6][4];memcpy(old,data,sizeof(data));
  cfg.branch[0]+=1;sample();
  float change=0,alignment=0;
  for(int j=0;j<3;j++){
   alignment+=data[0][j]*a[j];
   for(int k=0;k<3;k++)change+=fabsf(old[j+3][k]-data[j+3][k]);
  }
  if(!(change>.1f && alignment>.65f && data[0][3]<10))return 11+n;
  for(int s=-8;s<=8;s++){
   cfg.v[0]=root[2]+(10+s*.4f)*a[2];sample();
   // Where the projected radial gradient vanishes, R and T converge in strength.
   if(!(data[5][3]>=0 && std::isfinite(data[5][3])))return 15;
   float t=std::clamp(data[5][3]/.01f,0.f,1.f);
   float deviation=.125f*t*t*(3-2*t);
   float eigen[]={1,.375f+deviation,.375f-deviation};
   for(int i=0;i<3;i++)for(int j=0;j<3;j++){
    float dot=0,av=0;
    for(int k=0;k<3;k++){dot+=data[i][k]*data[j][k];av+=data[3+j][k]*data[i][k];}
    if(!(fabs(dot-(i==j))<.001 && fabs(av-data[i][j]*eigen[i])<.001))return 15;
   }
  }
 }
 cfg=Settings{};cfg.v[0]=3;cfg.branch[0]=0;sample();
 float farField[6][4];memcpy(farField,data,sizeof(data));cfg.branch[0]=4;sample();
 if(memcmp(farField,data,sizeof(data)))return 16;
 cfg=Settings{};cfg.x=cfg.y=cfg.v[1]=0;sample();if(data[0][3]>.0001)return 8;
 
 cfg=Settings{};cfg.detail=15;cfg.weather=1;cfg.quality=3;cfg.display=1;panel=4;
 hull::draw();render();snapshot("weak-spots.bmp");
 if(hull::S!=216 || hull::triangles.empty())return 42;
 cfg.display=3;render();snapshot("hardness.bmp");
 std::vector<unsigned> hard(pixels,pixels+N*N);
 cfg.display=2;render();snapshot("wear-map.bmp");
 // Compare the same pixels on the surface, excluding the background.
 double weakSum=0,strongSum=0;int weakN=0,strongN=0;
 for(int i=0;i<N*N;i++){
  int strength=hard[i]&255,loss=240-int(pixels[i]&255);
  if(strength<85){weakSum+=loss;weakN++;}
  if(strength>182 && strength<215){strongSum+=loss;strongN++;}
 }
 if(!weakN || !strongN || weakSum/weakN<=strongSum/strongN)return 44;
 cfg.display=3;zoomAt(false,2.f,.08f,.1f);render();cfg.fit();render();
 if(memcmp(hard.data(),pixels,sizeof(pixels)))return 45;
 cfg.spots[3]+=1;render();
 if(!memcmp(hard.data(),pixels,sizeof(pixels)))return 43;
 cfg.spots[3]-=1;cfg.display=2;zoomAt(false,2,.1f,.1f);render();snapshot("loss.bmp");
 panel=2;cfg.fit();cfg.detail=1;cfg.display=1;cfg.weather=0;
 cfg.branch[6]=1.47f;cfg.hullZoom=1.65f;hull::draw();render();snapshot("rings-split.bmp");
 cfg.v[4]=.15f;cfg.v[5]=.2f;cfg.display=0;zoomAt(false,3,.1f,.08f);hull::draw();render();snapshot("narrow.bmp");
 cfg=Settings{};cfg.enabled=0;cfg.branch[0]=0;cfg.extension=0;
 hull::draw();auto bare=hull::field;
 cfg.branch[0]=4;hull::draw();
 for(size_t i=0;i<bare.size();i++)if(bare[i]<0 && hull::field[i]>0)return 46;
 cfg.branch[0]=2;cfg.quality=3;cfg.rotate(0);panel=1;
 float prevDot=-1,prevLen=-1;
 for(float extra:{0.f,1.1f,2.5f,5.f}){
  cfg.extension=extra;cfg.detail=0;render();hull::draw();
  float dot=0;for(int j=0;j<3;j++)dot+=cfg.limbs[0][j]*cfg.cuts[0][j];
  if(!(dot>=prevDot-.0001f && cfg.cuts[0][3]>prevLen))return 47;
  prevDot=dot;prevLen=cfg.cuts[0][3];
  if(extra==0)snapshot("flush.bmp");
  if(extra==1.1f)snapshot("short.bmp");
  if(extra==5)snapshot("long.bmp");
  if(extra==0){cfg.detail=3;cfg.enabled=1;render();hull::draw();snapshot("knot.bmp");cfg.enabled=0;}
 }
 if(prevDot<.999f)return 48;
 cfg=Settings{};cfg.detail=1;panel=5;cfg.quality=3;cfg.weather=1;cfg.branch[6]=.85f;
 cfg.damage[6]=1;cfg.damage[5]=4;render();hull::draw();snapshot("faults.bmp");
 auto firstWear=hull::field;
 for(int i=0;i<4;i++){
  auto f=cfg.faults[i];
  if(f[1]<4 || f[3]<=0)return 54;
  if((i&1) && (f[2]<=0 || f[2]>=cfg.length))return 55;
 }
 cfg.detail=2;render();snapshot("lower.bmp");cfg.detail=1;
 cfg.passes=22;cfg.hullZoom=1.94f;cfg.hullY=.46f;render();hull::draw();snapshot("peeling.bmp");
 int topLoss=0,bottomLoss=0;
 for(size_t i=0;i<firstWear.size();i++){
  if(firstWear[i]>0 && hull::field[i]<0)return 56;
  if(firstWear[i]<0 && hull::field[i]>=0){
   if(i<10*hull::A)bottomLoss++;
   if(i>154*hull::A)topLoss++;
  }
 }
 if(topLoss<100 || bottomLoss<100)return 57;
 cfg.hullZoom=1;cfg.hullY=0;cfg.strain=0;sample();
 for(auto& f:cfg.faults)if(f[3]>0)return 58;
 cfg.strain=.96f;
 cfg.passes=10;cfg.damage[5]=1;render();hull::draw();snapshot("wedge.bmp");
 cfg.damage[6]=0;cfg.detail=15;cfg.display=1;render();hull::draw();snapshot("pits.bmp");
 auto baseline=hull::field;
 cfg.damage[0]=0;hull::draw();
 int enlarged=0;
 for(size_t i=0;i<baseline.size();i++)if(baseline[i]>0 && hull::field[i]<0)enlarged++;
 if(enlarged<30)return 49;
 cfg.detail=1;cfg.display=0;cfg.weather=0;hull::draw();baseline=hull::field;
 cfg.damage[6]=1;hull::draw();
 int removed=0;
 for(size_t i=0;i<baseline.size();i++)if(baseline[i]<0 && hull::field[i]>0){
  if(i<80*hull::A)return 50;
  removed++;
 }
 if(removed<500)return 51;
 cfg.damage[2]=1;cfg.damage[3]=2.8f;render();hull::draw();snapshot("break.bmp");
 auto solid=hull::field;
 int pieces=0;
 std::vector<int> queue;
 for(int i=0;i<int(solid.size());i++)if(solid[i]<0){
  queue.clear();queue.push_back(i);solid[i]=0;
  for(size_t j=0;j<queue.size();j++){
   for(int step:{-1,1,-hull::S,hull::S,-hull::A,hull::A}){
    int n=queue[j]+step;
    if(n>=0 && n<int(solid.size()) && solid[n]<0){solid[n]=0;queue.push_back(n);}
   }
  }
  if(queue.size()>10000)pieces++;
 }
 if(pieces!=2)return 52;
 // Only hard material in this fixture. Turning on pits should remove
 // local samples while leaving most of the face at its previous height.
 cfg=Settings{};cfg.weather=1;cfg.quality=3;cfg.wear[1]=1;cfg.passes=36;
 cfg.branch[0]=0;cfg.v[4]=0;cfg.damage[1]=0;cfg.sideWear=0;
 hull::draw();auto intact=hull::field;
 cfg.damage[1]=1.7f;hull::draw();
 int affected=0,total=0;
 for(int k=0;k<hull::A;k++){
  int x=k%hull::S-hull::S/2,y=k/hull::S-hull::S/2;
  if(x*x+y*y>28*28)continue;
  int i=(hull::Z-3)*hull::A+k;
  total++;if(hull::field[i]-intact[i]>.03f)affected++;
 }
 FILE* report=nullptr;fopen_s(&report,"occlusion.partial","a");
 if(report){fprintf(report,"Hard face samples with additional pit loss above .03 mm: %d / %d\n",affected,total);fclose(report);}
 if(affected<5 || affected>total/3)return 99;
 // Compare the centre of both ends away from the perimeter and any splits.
 cfg=Settings{};cfg.detail=1;cfg.quality=3;cfg.weather=1;cfg.branch[6]=.78f;
 cfg.hullZoom=1.86f;cfg.hullY=.47f;cfg.passes=0;panel=2;
 render();hull::draw();snapshot("unpeeled.bmp");
 auto unpeeled=hull::field;
 cfg.passes=14;render();hull::draw();snapshot("grain.bmp");
 int inside[2]={};
 for(int i=0;i<int(unpeeled.size());i++){
  int x=i%hull::S-hull::S/2,y=i/hull::S%hull::S-hull::S/2;
  if(x*x+y*y<22*22 && unpeeled[i]<0 && unpeeled[i]>-.5f && hull::field[i]-unpeeled[i]>.01f)inside[i>=82*hull::A]++;
 }
 if(inside[0]<100 || inside[1]<100)return 59;
 cfg.display=3;render();snapshot("grain-hard.bmp");
 cfg.display=0;panel=5;cfg.passes=50;render();hull::draw();snapshot("deep.bmp");
 cfg.passes=120;render();hull::draw();snapshot("rim120.bmp");
 // Measure loss in the top 6 mm of columns through the original hull.
 {
  double core=0,edge=0,square=0;int coreN=0,edgeN=0;
  for(int j=0;j<hull::A;j++){
   int top=(hull::Z-3)*hull::A+j;
   if(unpeeled[top]>=0)continue;
   int x=j%hull::S-hull::S/2,y=j/hull::S-hull::S/2;
   double loss=0;
   for(int k=0;k<10;k++){
    int idx=top-k*hull::A;
    if(unpeeled[idx]<0 && hull::field[idx]>=0)loss+=.625;
   }
   if(x*x+y*y<18*18){core+=loss;coreN++;}
   bool rim=false;
   for(int step:{-3,3,-3*hull::S,3*hull::S})if(unpeeled[top+step]>=0)rim=true;
   if(rim){edge+=loss;square+=loss*loss;edgeN++;}
  }
  if(!coreN || !edgeN)return 76;
  double variation=sqrt(std::max(0.,square/edgeN-pow(edge/edgeN,2)));
  FILE* stats=nullptr;fopen_s(&stats,"peel-test.partial","w");
  if(stats){fprintf(stats,"Core %.3f mm, rim %.3f mm, rim standard deviation %.3f mm\n",core/coreN,edge/edgeN,variation);fclose(stats);}
  if(edge/edgeN<3*core/coreN || variation<.25)return 77;
 }
 cfg.passes=14;panel=0;render();hull::draw();snapshot("stem-layout.bmp");
 cfg.passes=14;cfg.wear[0]=0;panel=2;render();hull::draw();snapshot("zero-end.bmp");
 auto edgeOnly=hull::field;
 cfg.passes=0;hull::draw();
 int rim=0;
 for(int i=0;i<int(edgeOnly.size());i++){
  int x=i%hull::S-hull::S/2,y=i/hull::S%hull::S-hull::S/2;
  if(edgeOnly[i]<0 && hull::field[i]>=0)return 60;
  if(edgeOnly[i]>=0 && hull::field[i]<0)rim++;
 }
 if(!rim)return 61;
 cfg.wear[0]=.23f;cfg.detail=15;cfg.hullZoom=1;cfg.hullY=0;cfg.branch[6]=.31f;
 cfg.passes=14;cfg.damage[1]=0;cfg.sideWear=0;hull::draw();auto plain=hull::field;
 cfg.sideWear=2.4f;render();hull::draw();snapshot("side-fibres.bmp");
 int groovesAdded=0;
 for(int i=50*hull::A;i<115*hull::A;i++)if(plain[i]<0 && hull::field[i]>=0)groovesAdded++;
 if(groovesAdded<100)return 62;
 cfg=Settings{};cfg.detail=1;panel=5;cfg.quality=3;cfg.weather=1;cfg.passes=14;
 cfg.manual=1;cfg.damage[6]=1;cfg.damage[5]=2;cfg.strain=0;cfg.branch[6]=.78f;cfg.hullZoom=1.86f;cfg.hullY=.47f;
 render();hull::draw();snapshot("manual.bmp");auto beforeFill=hull::field;
 int current=hull::builds;
 fillRadius=1.1f;hull::draw();
 if(hull::builds!=current || hull::field!=beforeFill)return 63;
 hull::fillConcavities(fillRadius);if(hull::filledSamples<100)return 64;
 hull::field=beforeFill;
 auto prior=cfg;
 cfg.spots[3]=37;render();hull::draw();if(hull::field==beforeFill)return 65;
 if(!memcmp(cfg.bendShape,prior.bendShape,sizeof(cfg.bendShape)))return 68;
 // Isolate the stem coordinate map. A nearby void would change the
 // signed distance even though the pith itself has not moved.
 cfg.damage[6]=cfg.weather=cfg.enabled=0;cfg.branch[0]=0;
 for(int i=0;i<4;i++){
  if(cfg.roots[i][2]==prior.roots[i][2] || cfg.limbs[i][0]==prior.limbs[i][0])return 69;
  auto p=cfg.roots[i];cfg.x=p[0];cfg.y=p[1];cfg.v[0]=p[2];sample();
  if(fabsf(data[0][3])>.001f)return 70;
 }
 cfg=prior;
 cfg.spots[3]=7;render();hull::draw();if(hull::field!=beforeFill)return 66;
 fillRadius=0;panel=6;snapshot("export-panel.bmp");
 cfg.coreDensity=1;hull::draw();if(hull::field==beforeFill)return 67;
 cfg=Settings{};cfg.detail=1;panel=1;cfg.quality=3;cfg.weather=1;cfg.passes=14;
 cfg.spots[3]=6;render();hull::draw();snapshot("seed6.bmp");
 cfg.spots[3]=2;render();hull::draw();snapshot("seed2.bmp");
 cfg=Settings{};cfg.detail=1;cfg.quality=3;cfg.branch[6]=.55f;cfg.weather=1;cfg.passes=14;panel=7;
 cfg.hullZoom=1.95f;cfg.hullY=.55f;
 render();hull::draw();auto flat=hull::field;
 for(int mode=1;mode<=2;mode++){
  editPoint=mode==2;cfg.trim[0]=float(mode);render();hull::draw();snapshot(mode==1?"chop.bmp":"point.bmp");
  int removed=0,bottomRemoved=0;
  for(size_t i=0;i<flat.size();i++){
   if(mode==2 && i<10*hull::A && flat[i]!=hull::field[i])return 78;
   if(flat[i]<0 && hull::field[i]>0){if(i<flat.size()/2)bottomRemoved++;else removed++;}
  }
  if(removed<500 || (mode==1 && bottomRemoved<500))return 79;
  auto active=hull::field;
  cfg.cutWear=0;hull::draw();
  int finished=0;
  for(size_t j=0;j<active.size();j++){
   if(active[j]<0 && hull::field[j]>0)return 86;
   if(active[j]>hull::field[j]+.005f)finished++;
   if(j<100*hull::A && active[j]!=hull::field[j])return 87;
  }
  if(mode==2?finished<100:active!=hull::field)return 88;
  cfg.cutWear=.35f;
  float& seed=mode==1?cfg.trim[7]:cfg.pointSeed;seed++;hull::draw();if(active==hull::field)return 80;
  seed--;cfg.weather=0;hull::draw();if(active==hull::field)return 81;cfg.weather=1;
 }
 // An old cut can survive on one side while the other side is pointed.
 // Point edits must not change the aged body, and must work without chop.
 {
  auto original=cfg;
  cfg.trim[0]=1;cfg.trim[1]=9;cfg.trim[2]=.87f;cfg.trim[3]=1;cfg.trim[4]=96;
  hull::draw();auto chopped=hull::field;
  cfg.trim[0]=3;cfg.miscuts=.76f;cfg.misalignment=.62f;
  hull::draw();auto both=hull::field;
  int shaved=0,retained=0;
  for(size_t i=0;i<both.size();i++){
   if(chopped[i]>0 && both[i]<0)return 92;
   if(chopped[i]<0 && both[i]>=0)shaved++;
   if(flat[i]<0 && chopped[i]>0 && both[i]==chopped[i])retained++;
  }
  if(shaved<100||retained<100)return 93;
  cfg.pointSeed++;hull::draw();
  if(hull::field==both || !std::equal(both.begin(),both.begin()+120*hull::A,hull::field.begin()))return 94;
  cfg.pointSeed--;hull::draw();if(hull::field!=both)return 95;
  cfg.trim[0]=2;hull::draw();auto error=hull::field;
  cfg.miscuts=0;hull::draw();if(hull::field==error)return 96;
  auto skewed=hull::field;
  cfg.misalignment=0;hull::draw();if(hull::field==skewed)return 97;
  cfg=original;
 }

 // Compare the same through cut before and after peeling. Count
 // sideways loss on the vertical back wall, clear of the rim and floor.
 editPoint=false;cfg.trim[0]=1;cfg.trim[3]=1;cfg.trim[1]=5;cfg.trim[2]=.75f;cfg.trim[6]=0;
 cfg.v[1]=0;cfg.passes=0;cfg.cutWear=0;cfg.branch[0]=0;cfg.branch[6]=.89f;
 render();hull::draw();snapshot("notch-before.bmp");auto freshNotch=hull::field;
 cfg.passes=36;render();hull::draw();snapshot("notch-after.bmp");
 int wallLoss=0,floorLoss=0;
 for(int k=0;k<int(freshNotch.size());k++){
  if(freshNotch[k]>=0 || hull::field[k]-freshNotch[k]<.01f)continue;
  int row=k/hull::S;
  float x=(k%hull::S-107.5f)*.625f/3,y=(row%hull::S-107.5f)*.625f/3;
  float depth=100-(row/hull::S-1.5f)*.625f;
  // Cut is centred on the top pith. Set the test bend to zero.
  float u=x*cfg.strikes[0][0]+y*cfg.strikes[0][1],v=y*cfg.strikes[0][0]-x*cfg.strikes[0][1];
  if(u>2.2f && u<2.5f && abs(v)<3 && depth>1 && depth<4)wallLoss++;
  if(u>3 && u<7 && abs(v)<3 && depth>5 && depth<5.6f)floorLoss++;
 }
 FILE* wearLog=nullptr;fopen_s(&wearLog,"notch-test.partial","w");
 if(wearLog){fprintf(wearLog,"Wall %d, floor %d\n",wallLoss,floorLoss);fclose(wearLog);}
 if(!wallLoss || !floorLoss)return 85;

 // The chip retains the core and both flanks, opening only near the rim.
 cfg.radialChop=1;cfg.passes=0;hull::draw();
 int central=0,flanks=0,mouth=0;
 for(int k=158*hull::A;k<159*hull::A;k++){
  int row=k/hull::S;
  float x=(k%hull::S-107.5f)*.625f/3,y=(row%hull::S-107.5f)*.625f/3;
  float u=x*cfg.strikes[0][0]+y*cfg.strikes[0][1],v=y*cfg.strikes[0][0]-x*cfg.strikes[0][1];
    if(u>3 && u<5 && abs(v)<1 && freshNotch[k]>0 && hull::field[k]<0)central++;
  if(u>7 && u<8 && abs(v)<1 && hull::field[k]>0)mouth++;
  if(u>3 && u<4 && abs(v)>4 && abs(v)<5 && freshNotch[k]>0 && hull::field[k]<0)flanks++;
 }
 if(central<60 || flanks<20 || mouth<30)return 89;
 cfg.passes=36;render();hull::draw();snapshot("radial.bmp");
 // A square stop removes only one side of the hinge. The V removes
 // additional wood on the other side. Seed changes must be repeatable.
 {
  cfg=Settings{};cfg.branch[0]=0;cfg.quality=3;cfg.enabled=0;cfg.weather=0;
  hull::draw();auto plain=hull::field;
  cfg.scars[0]=4;cfg.scars[6]=0;hull::draw();auto one=hull::field;
  cfg.scars[6]=1;hull::draw();auto two=hull::field;
  int ramps=0,stops=0;
  for(size_t i=0;i<plain.size();i++){
   if(plain[i]<0 && one[i]>0)ramps++;
   if(one[i]<0 && two[i]>0)stops++;
   if((plain[i]>0 && one[i]<0)||(one[i]>0 && two[i]<0))return 100;
  }
  if(ramps<100 || stops<100)return 101;
  cfg.scars[5]++;hull::draw();if(two==hull::field)return 102;
  cfg.scars[5]--;hull::draw();if(two!=hull::field)return 103;
  auto fixed=cfg;cfg.scars[0]=24;hull::draw();
  if(memcmp(fixed.slashes,cfg.slashes,4*sizeof(cfg.slashes[0])))return 104;
  cfg.scars[0]=0;hull::draw();if(plain!=hull::field)return 105;
 }

 cfg=Settings{};cfg.branch[0]=12;cfg.length=500;cfg.detail=14;panel=1;
 render();hull::draw();snapshot("long12.bmp");
 if(hull::Z<804 || cfg.cuts[11][3]<=0)return 82;
 const auto path=session::location(L"settings-test.partial");
 cfg.radialChop=1;cfg.trim[0]=3;cfg.pointSeed=42;cfg.miscuts=.6f;cfg.misalignment=.45f;cfg.trim[5]=9;cfg.trim[7]=74;cfg.rotate(-33);cfg.hullZoom=2.3f;
 cfg.scars[0]=17;cfg.scars[5]=71;cfg.scars[6]=1;shownCut=6;panel=8;exportScale=10;targetFaces=650000;fillRadius=1.25f;
 cfg.pitRadius=.46f;stlPercent=125;
 if(!session::save(path))return 83;
 stlPercent=10;
 cfg=Settings{};panel=0;exportScale=1;targetFaces=0;fillRadius=0;
 if(!session::load(path)||cfg.radialChop!=1||cfg.trim[0]!=3||cfg.pointSeed!=42||cfg.miscuts!=.6f||cfg.misalignment!=.45f||cfg.trim[5]!=9||cfg.trim[7]!=74||
    cfg.branch[0]!=12||cfg.length!=500||cfg.detail!=14||cfg.angle!=-33||cfg.hullZoom!=2.3f||
    cfg.pitRadius!=.46f||stlPercent!=125||panel!=8||cfg.scars[0]!=17||cfg.scars[5]!=71||cfg.scars[6]!=1||shownCut!=6||exportScale!=10||targetFaces!=650000||fillRadius!=1.25f)return 84;
 DeleteFileW(path.c_str());
 return 0;
}
// Exercise the real dialog controls and worker queue without changing the saved session.
int testBatch(){
 using namespace output;
 session::load(session::location(L"lignin.ini"));
 BatchForm form;
 auto& b=form.request;
 b.model=cfg;b.sizePercent=10;b.scale=1;b.target=60000;b.first=9;b.count=3;
 auto dir=session::location((L"batch-check-"+std::to_wstring(GetCurrentProcessId())).c_str());
 if(!CreateDirectoryW(dir.c_str(),nullptr))return 106;
 b.folder=dir.wstring();
 HWND dlg=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(BATCH_DIALOG),nullptr,batchProc,(LPARAM)&form);
 if(!dlg)return 107;
 SetDlgItemInt(dlg,FIRST_SEED,99,FALSE);
 if(IsWindowEnabled(GetDlgItem(dlg,IDOK)) || b.valid())return 108;
 SetDlgItemInt(dlg,SEED_COUNT,2,FALSE);
 if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) || !b.valid())return 109;
 SetDlgItemInt(dlg,FIRST_SEED,9,FALSE);SetDlgItemInt(dlg,SEED_COUNT,3,FALSE);
 DestroyWindow(dlg);
 if(b.first!=9 || b.count!=3 || !beginSeries(nullptr,b))return 110;
 cfg.spots[3]=37;stlPercent=200;targetFaces=500000;exportScale=10;
 for(int j=0;j<3;j++){
  if(!active || active->model.spots[3]!=9+j || active->sizePercent!=10||active->target!=60000 || active->scale!=1)return 111;
  if(WaitForSingleObject(process,180000)!=WAIT_OBJECT_0 || active->progress!=100)return 112;
  if(percent()!=100*(j+1)/3)return 113;
  auto msg=advance(nullptr);
  if((j==2)!=!msg.empty() || GetFileAttributesW(b.path(j).c_str())==INVALID_FILE_ATTRIBUTES)return 114;
 }
 if(active || cfg.spots[3]!=37 || b.validate().empty() || beginSeries(nullptr,b))return 115;
 // Cancel after a successful rename but before the timer advances the queue.
 b.first=12;b.count=2;
 if(!beginSeries(nullptr,b))return 116;
 if(WaitForSingleObject(process,180000)!=WAIT_OBJECT_0 || active->progress!=100)return 117;
 InterlockedExchange(&active->cancel,1);advance(nullptr);
 if(active || series.count || !std::filesystem::exists(b.path(0)) || std::filesystem::exists(b.path(1)))return 118;
 // Cancel during meshing. No final or partial file should remain.
 b.first=14;
 if(!beginSeries(nullptr,b))return 119;
 InterlockedExchange(&active->cancel,1);
 if(WaitForSingleObject(process,180000)!=WAIT_OBJECT_0 || active->progress==100)return 120;
 advance(nullptr);
 if(active || series.count || std::filesystem::exists(b.path(0)))return 121;
 for(auto& f:std::filesystem::directory_iterator(dir))if(f.path().extension()==L".partial")return 122;
 return 0;
}

// Follow the real button, dialog and timer path without writing the user's session.
int testExportDialog(HWND win,bool multi=false){
 static int seen=0;
 static auto folder=session::location((L"batch-check-"+std::to_wstring(GetCurrentProcessId())).c_str());
 if(!CreateDirectoryW(folder.c_str(),nullptr))return 126;
 cfg.trim[0]=1;cfg.weather=1;cfg.passes=14;cfg.spots[3]=13;
 cfg.sawn=1;cfg.sawAngle=17;cfg.board[1]=1;
 exportScale=3;panel=6;cfg.hullZoom=5;cfg.hullY=.6f;
 render();hull::draw();dirty=hullDirty=false;
 mill::Editor e;
 if(multi){
  win=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(MILL_DIALOG),nullptr,mill::proc,(LPARAM)&e);
  if(!win)return 151;
  ShowWindow(win,SW_SHOWNOACTIVATE);
  auto r=e.bounds();int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
  SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON|MK_CONTROL,MAKELPARAM(x-80,y-10));
  SendMessageW(win,WM_LBUTTONUP,0,MAKELPARAM(x+80,y+60));
  if(!e.preview()||e.boards.size()!=2)return 152;
  e.store();sawPlan=e.boards;sawIndex=e.index;
  auto path=folder/L"sawmill.partial";
  if(!session::save(path))return 153;
  sawPlan.clear();sawIndex=0;
  if(!session::load(path,true)||sawPlan.size()!=2 || sawIndex!=1 ||
     sawPlan[0].width!=16 || sawPlan[1].width!=e.model.board[2])return 154;
  DeleteFileW(path.c_str());
  snapshot("mill-multi.bmp",win);
 }
 RECT client;GetClientRect(win,&client);
 SetTimer(win,3,80,[](HWND owner,UINT,UINT_PTR,DWORD){
  KillTimer(owner,2);
  HWND popup=GetLastActivePopup(owner);
  wchar_t title[64]={};GetWindowTextW(popup,title,64);
  if(!wcscmp(title,L"STL export")){PostMessageW(popup,WM_CLOSE,0,0);return;}
  HWND dlg=GetWindow(owner,GW_ENABLEDPOPUP);
  if(!dlg || dlg==owner)return;
  if(!IsWindowEnabled(dlg)){
   HWND result=GetWindow(dlg,GW_ENABLEDPOPUP);
   if(result && result!=dlg)PostMessageW(result,WM_CLOSE,0,0);
   return;
  }
  if(!seen){
   SetDlgItemInt(dlg,SEED_COUNT,2,FALSE);
   SetDlgItemTextW(dlg,BATCH_FOLDER,folder.c_str());
   SendDlgItemMessageW(dlg,COMPACT_MESH,BM_CLICK,0,0);
   snapshot("export-ready.bmp",dlg);
   seen=1;SendDlgItemMessageW(dlg,IDOK,BM_CLICK,0,0);
  }else if(output::active){
   wchar_t text[256];GetDlgItemTextW(dlg,EXPORT_STATUS,text,256);
   if(wcsstr(text,L"Seed 13"))seen|=2;
   if(wcsstr(text,L"Seed 14"))seen|=4;
   if(output::percent()>=50 && !(seen&8)){seen|=8;snapshot("export-working.bmp",dlg);}
  }
 });
 if(multi)SendMessageW(win,WM_COMMAND,MILL_EXPORT,0);
 else SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(1250*client.right/W,792*client.bottom/H));
 KillTimer(win,3);KillTimer(win,2);
 if(multi){
  DestroyWindow(win);
  for(int seed:{13,14})for(int i:{1,2}){
   wchar_t file[64];swprintf_s(file,L"Lignin-%03d-plank%02d-3x.stl",seed,i);
   if(!std::filesystem::exists(folder/file))return 155;
  }
  return (seen&7)==7 && !output::active?0:156;
 }
 return (seen&7)==7 && cfg.hullZoom==5 && cfg.hullY==.6f && !output::active && std::filesystem::exists(folder/L"Lignin-013-3x.stl")
  && std::filesystem::exists(folder/L"Lignin-014-3x.stl")?0:127;
}

int testMill(HWND win){
 Settings first;first.spots[3]=13;first.scars[0]=6;first.trim[0]=3;first.updateLimbs();
 auto second=first;second.spots[3]++;second.updateLimbs();
 auto same=[](auto& a,auto& b){return !memcmp(&a,&b,sizeof(a));};
 if(same(first.strikes,second.strikes)||same(first.bottomStrikes,second.bottomStrikes)||
    same(first.facets,second.facets)||same(first.slashes,second.slashes))return 130;
 second.spots[3]--;second.updateLimbs();
 if(!same(first,second))return 131;
 second.pointSeed++;second.updateLimbs();
 if(!same(first.strikes,second.strikes)||same(first.facets,second.facets)||!same(first.slashes,second.slashes))return 132;
 second=first;second.scars[5]++;second.updateLimbs();
 if(!same(first.strikes,second.strikes)||!same(first.facets,second.facets)||same(first.slashes,second.slashes))return 133;
 second=first;second.trim[7]++;second.updateLimbs();
 if(same(first.strikes,second.strikes)||!same(first.facets,second.facets)||!same(first.slashes,second.slashes))return 134;
 cfg=Settings{};cfg.weather=1;cfg.quality=3;cfg.spots[3]=13;cfg.branch[0]=6;cfg.passes=14;
 render();hull::draw();auto whole=hull::field;
 SetTimer(win,4,150,[](HWND owner,UINT,UINT_PTR,DWORD){
  auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);if(dlg==owner || !dlg)return;
  auto e=(mill::Editor*)GetWindowLongPtrW(dlg,DWLP_USER);if(!e)return;
  KillTimer(owner,4);
  auto r=e->bounds();int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
  int u=(r.bottom-r.top)/4,v=(r.bottom-r.top)/10;
  SendMessageW(dlg,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x-u,y-v));
  SendMessageW(dlg,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+u,y+v));
  SendMessageW(dlg,WM_LBUTTONUP,0,MAKELPARAM(x+u,y+v));
  SetDlgItemTextW(dlg,MILL_ANGLE,L"17");
  SetDlgItemTextW(dlg,MILL_Y,L"2.5");
  SendMessageW(dlg,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,500),(LPARAM)GetDlgItem(dlg,MILL_HEIGHT));
  e->preview();snapshot("sawmill.bmp",dlg);
  SendMessageW(dlg,WM_COMMAND,e->valid?IDOK:IDCANCEL,0);
 });
 SendMessageW(win,WM_COMMAND,MENU_MILL,0);
 KillTimer(win,2);KillTimer(win,4);
 if(!cfg.sawn||abs(cfg.board[2]-15)>.25f||abs(cfg.board[3]-6)>.25f||cfg.sawAngle!=17)return 135;
 render();hull::draw();snapshot("plank.bmp");
 if(hull::triangles.empty()||whole==hull::field)return 136;
 float c=cosf(17*mill::rad),s=sinf(17*mill::rad);
 for(auto& vert:hull::triangles){
  float x=vert.p.x-cfg.board[0],y=vert.p.y-cfg.board[1];
  if(abs(x*c+y*s)>cfg.board[2]*.5f+.01f||abs(y*c-x*s)>cfg.board[3]*.5f+.01f)return 137;
 }
 auto path=session::location(L"plank-test.partial");
 if(!session::save(path))return 138;
 auto plank=hull::field;
 cfg.sawn=0;hull::draw();if(hull::field!=whole)return 139;
 if(!session::load(path,true))return 140;
 DeleteFileW(path.c_str());
 hull::draw();if(hull::field!=plank)return 141;
 cfg.board[2]=60;cfg.board[1]=0;cfg.sawAngle=0;hull::draw();
 bool left=false,right=false;
 for(auto& v:hull::triangles){left|=v.p.x<-8;right|=v.p.x>8;}
 if(!left||!right||hull::field==plank)return 142;
 render();snapshot("live-edges.bmp");
 mill::Editor e;auto dlg=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(MILL_DIALOG),win,mill::proc,(LPARAM)&e);
 if(!dlg)return 143;
 SendMessageW(dlg,WM_COMMAND,MILL_KNOT,0);SendMessageW(dlg,WM_COMMAND,MILL_ALIGN,0);
 bool ok=e.preview();DestroyWindow(dlg);if(!ok||e.focus<0)return 144;
 cfg=e.model;cfg.v[0]=e.focus;cfg.wear[0]=.55f;cfg.v[4]=1.2f;cfg.wear[1]=.9f;
 render();hull::draw();snapshot("knot-face.bmp");
 cfg.wear[2]=.37f;cfg.wear[3]=.34f;cfg.pitRadius=.46f;cfg.damage[1]=1.66f;cfg.passes=16;
 render();hull::draw();snapshot("knot-weathered.bmp");
 if(session::load(session::location(L"lignin.ini")) && cfg.branch[0]){
  updateCuts();mill::Editor saved;
  auto view=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(MILL_DIALOG),win,mill::proc,(LPARAM)&saved);
  if(!view)return 163;
  saved.model.board[2]=cfg.diameter; saved.model.board[3]=.27f*cfg.diameter;
  for(int j=0;j<std::min(3,int(cfg.branch[0]));j++){
   saved.findKnot(false);saved.findKnot(true);
   cfg=saved.model;cfg.v[0]=saved.focus;cfg.detail=15;cfg.display=0;cfg.fit();panel=2;
   render();hull::draw();char path[64];sprintf_s(path,"flow-check-%d.bmp",j);snapshot(path);
  }
  DestroyWindow(view);
 }
 return 0;
}

#ifdef LIGNIN_MAKER
#include "maker.hpp"
#else
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR args,int){
 bool testing=strstr(args,"--test")!=nullptr;
 try{
  if(!strncmp(args,"--worker ",9))return output::worker(args+9);
  if(!strcmp(args,"--test-batch"))return testBatch();
  if(!strcmp(args,"--test-worker")){
   const wchar_t* file=L"worker-final.stl";
   if(GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES)return 88;
   cfg.weather=1;cfg.damage[6]=1;cfg.damage[5]=2;cfg.passes=14;exportScale=5;
   output::launch(nullptr,file);if(!output::active)return 89;
   if(WaitForSingleObject(output::process,180000)!=WAIT_OBJECT_0)return 90;
   bool done=output::active->progress==100;
   output::release();return done?0:91;
  }
  if(!strncmp(args,"--test-quality ",15)){
   output::Job job{};
   job.scale=atoi(args+15);
   if(job.scale<1||job.scale>20)return 87;
   auto& m=job.model;m.spots[3]=13;m.weather=1;m.passes=14;m.pitRadius=.32f;
   m.sawn=1;m.length=80;m.board[2]=10;m.board[3]=4;m.board[1]=-2;
   m.v[1]=.3f;m.v[4]=1.20f;m.wear[0]=.54f;m.wear[1]=.90f;
   m.branch[0]=1;m.updateLimbs();
   m.branch[2]-=90+atan2f(m.limbs[0][1],m.limbs[0][0])*57.29578f;
   job.radius=.30f;job.target=strstr(args,"fine")?250000:60000;job.sizePercent=100;
   swprintf_s(job.path,L"quality-%lu-%dx.stl",GetCurrentProcessId(),job.scale);
   output::run(job);
   std::ofstream log("quality-"+std::to_string(job.scale)+".partial");
   log<<"pitch "<<cfg.voxelPitch<<" layers "<<cfg.weatherLayers<<" grid "<<hull::S<<" faces "<<job.original<<" to "<<job.faces<<" "<<job.error;
   return job.progress==100?0:82;
  }
  if(!strncmp(args,"--sample ",9)){
   output::Job job{};job.scale=atoi(args+9);if(job.scale<1||job.scale>20)return 87;
   job.model.weather=1;job.model.damage[6]=1;job.model.damage[5]=2;
   job.model.trim[0]=strstr(args,"point")?2.f:strstr(args,"chop")?1.f:0.f;
   if(strstr(args,"both")){job.model.trim[0]=3;job.model.trim[4]=93;job.model.trim[1]=8;job.model.miscuts=.82f;job.model.misalignment=.58f;}
   job.model.radialChop=strstr(args,"radial")?1.f:0.f;
   job.radius=strstr(args,"fill")?1.1f:0;
   job.target=strstr(args,"raw")?0:targetFaces;
   swprintf_s(job.path,L"lignin-%dx%s%s.stl",job.scale,job.model.trim[0]==3?L"-both":job.model.trim[0]==2?L"-point":job.model.radialChop?L"-radial":job.model.trim[0]==1?L"-chop":L"",job.radius?L"-fill":L"");
   if(GetFileAttributesW(job.path)!=INVALID_FILE_ATTRIBUTES)return 88;
   output::run(job);return job.progress==100?0:82;
  }
  init();
  if(!strcmp(args,"--test-cuts")||!strcmp(args,"--test-compact")){
   if(!session::load(session::location(L"lignin.ini")))return 90;
   cfg.scars[0]=10;cfg.scars[6]=2;
   if(!strcmp(args,"--test-compact")){
    output::Job job{};job.model=cfg;job.sizePercent=100;job.scale=exportScale;job.target=60000;job.radius=fillRadius;
    wcscpy_s(job.path,L"stick-cuts-60k.stl");
    if(GetFileAttributesW(job.path)!=INVALID_FILE_ATTRIBUTES)return 88;
    output::run(job);return job.progress==100?0:82;
   }
   panel=8;shownCut=0;focusCut();render();hull::draw();snapshot("cuts-mixed.bmp");inspectCutExport();
   shownCut=1;focusCut();render();hull::draw();snapshot("cuts-next.bmp");shownCut=0;focusCut();
   cfg.scars[6]=0;render();hull::draw();snapshot("cuts-slope.bmp");
   cfg.scars[6]=1;render();hull::draw();snapshot("cuts-v.bmp");
   cfg.passes=0;render();hull::draw();snapshot("cuts-fresh.bmp");
   return 0;
  }

  if(!strcmp(args,"--test-width")){
   if(!session::load(session::location(L"lignin.ini")))return 90;
   cfg.detail=15;cfg.display=0;cfg.fit();cfg.v[0]=cfg.length*.5f;cfg.quality=3;panel=4;
   auto width=cfg.pitRadius;
   cfg.pitRadius=0;render();hull::draw();snapshot("width-before.bmp");
   auto original=hull::field;
   cfg.pitRadius=width;render();hull::draw();snapshot("width-after.bmp");
   size_t removed=0,added=0;
   for(size_t i=0;i<original.size();i++){
    removed+=original[i]<0 && hull::field[i]>=0;
    added+=original[i]>=0 && hull::field[i]<0;
   }
   std::ofstream("width.partial")<<"Removed samples "<<removed<<", added "<<added<<"\n";
   if(removed<=added)return 121;
   panel=6;render();hull::draw();snapshot("width-export.bmp");
   return 0;
  }
  if(!strncmp(args,"--test-wear",11)){
   if(!session::load(session::location(L"lignin.ini")))return 90;
   bool prior=strstr(args,"prior")!=nullptr;
   cfg.detail=1;cfg.display=0;cfg.trim[0]=0;cfg.branch[6]=.78f;cfg.branch[5]=.45f;
   cfg.hullZoom=std::clamp(.020f*cfg.length/cfg.scale(),1.f,12.f);
   cfg.hullX=0;cfg.hullY=std::min(.55f,1-1/cfg.hullZoom);
   panel=2;cfg.quality=3;cfg.weather=1;
   FILE* stats=nullptr;fopen_s(&stats,prior?"prior.partial":"wear.partial","w");
   if(!stats)return 98;
   std::vector<int> original;
   for(int passes:{0,14,60,120}){
    cfg.passes=float(passes);render();hull::draw();
    char name[64];sprintf_s(name,"%s-%d.bmp",prior?"prior":"wear",passes);snapshot(name);
    // Compare 360 radial profiles through the middle half of the same stick.
    std::vector<int> profiles;
    float pitch=.625f*cfg.transverse/cfg.quality;
    for(int z=hull::Z/4;z<3*hull::Z/4;z+=3)for(int a=0;a<360;a++){
     float theta=a*.01745329252f;
     int radius=0;
     for(int r=0;r<hull::S/2;r++){
      int x=int(hull::S*.5f+cosf(theta)*r),y=int(hull::S*.5f+sinf(theta)*r);
      if(hull::field[z*hull::A+y*hull::S+x]>=0)break;
      radius=r;
     }
     profiles.push_back(radius);
    }
    if(!passes)original=profiles;
    for(size_t j=0;j<profiles.size();j++)profiles[j]=original[j]-profiles[j];
    std::sort(profiles.begin(),profiles.end());
    fprintf(stats,"%d passes median %.3f p90 %.3f p99 %.3f mm\n",passes,pitch*profiles[profiles.size()/2],pitch*profiles[profiles.size()*9/10],pitch*profiles[profiles.size()*99/100]);
    fflush(stats);
   }
   fclose(stats);return 0;
  }

  if(!strcmp(args,"--test-section-mill")){
   if(!session::load(session::location(L"lignin.ini")))return 90;
   updateCuts();mill::Editor e;
   HWND dlg=CreateDialogParamW(h,MAKEINTRESOURCEW(MILL_DIALOG),nullptr,mill::proc,(LPARAM)&e);
   if(!dlg)return 150;
   SetDlgItemTextW(dlg,MILL_WIDTH,L"40.33");SetDlgItemTextW(dlg,MILL_DEPTH,L"15.93");
   SetDlgItemTextW(dlg,MILL_X,L"-1.22");SetDlgItemTextW(dlg,MILL_Y,L"14.57");
   SendMessageW(dlg,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,319),(LPARAM)GetDlgItem(dlg,MILL_HEIGHT));
   e.preview();ShowWindow(dlg,SW_SHOWNOACTIVATE);UpdateWindow(dlg);snapshot("mill-section.bmp",dlg);DestroyWindow(dlg);
   // Measure the change in one-sided first differences of all nine tensor
   // entries on a horizontal transect through the embedded branch.
   cfg.rotate(90);cfg.pivotX=0;cfg.v[0]=.319f*cfg.length;cfg.y=2;cfg.inspect=1;
   std::ofstream log("mill-tensor.partial");
   for(float h:{.1f,.05f,.025f,.0125f}){
    float prior[9]={},prev[9]={},peak=0,where=0;
    for(int k=0;k<=int(16/h);k++){
     cfg.x=3+k*h;probe.run(data,sizeof(data));
     for(int j=0;j<9;j++){
      float value=data[3+j/3][j%3];
      if(!std::isfinite(value))return 157;
      float delta=fabsf(value-2*prev[j]+prior[j])/h;
      if(k>1 && delta>peak){peak=delta;where=cfg.x;}
      prior[j]=prev[j];prev[j]=value;
     }
    }
    log<<h<<" mm   max slope change "<<peak<<" at "<<where<<" mm\n";
   }
   return 0;
  }
  if(!strcmp(args,"--test-miscuts")){
   cfg=Settings{};cfg.detail=1;cfg.quality=3;cfg.trim[0]=2;cfg.trim[4]=58;
   cfg.trim[5]=6;cfg.pointSeed=95;cfg.branch[0]=0;cfg.branch[6]=.31f;
   cfg.hullZoom=2.15f;cfg.hullY=.55f;cfg.cutWear=0;
   cfg.weather=1;cfg.passes=12;cfg.pitRadius=.32f;panel=7;editPoint=true;
   cfg.miscuts=.85f;cfg.updateLimbs();
   // Changing only the facet rotation inputs must not steer a strike.
   int offFacet=0;
   for(int seed=1;seed<=100;seed++){
    auto trial=cfg;trial.spots[3]=float(seed);trial.updateLimbs();
    for(int i=0;i<int(trial.trim[5]);i++)if(trial.slips[i][0]>0){
     auto d=trial.strikeDirs[i];float nearest=-1;
     for(int k=0;k<int(trial.trim[5]);k++){
      auto c=trial.facets[k];nearest=std::max(nearest,d[0]*c[0]+d[1]*c[1]);
     }
     if(nearest<.9659f)offFacet++;
    }
    auto changed=trial;changed.pointVariation=.05f;changed.updateLimbs();
    for(int i=0;i<int(trial.trim[5]);i++)
     if(memcmp(trial.strikeDirs[i],changed.strikeDirs[i],2*sizeof(float)))return 161;
   }
   if(offFacet<100)return 162;
   int steep=0,shortHits=0;
   for(int i=0;i<int(cfg.trim[5]);i++)if(cfg.slips[i][0]>0){
    auto h=cfg.slips[i];auto c=cfg.strikeDirs[i];
    if(h[3]<=0 || h[3]>=c[2] || h[2]*c[2]>=1 || h[1]>=c[3])return 145;
    if(c[3]>.59f*cfg.diameter*.5f){
     steep++;cfg.branch[5]=atan2f(cfg.facets[i][1],cfg.facets[i][0])+.72f;
    }else shortHits++;
   }
   if(!steep || !shortHits)return 146;
   cfg.miscuts=0;render();hull::draw();snapshot("point-clean.bmp");auto clean=hull::field;
   cfg.miscuts=.85f;render();hull::draw();snapshot("point-struck.bmp");auto struck=hull::field;
   cfg.cutWear=1;render();hull::draw();snapshot("point-worn.bmp");
   int removed=0,worn=0;
   for(size_t i=0;i<clean.size();i++){
    if(clean[i]>0 && struck[i]<0)return 147;
    if(clean[i]<0 && struck[i]>=0)removed++;
    if(struck[i]<0 && hull::field[i]>=0)worn++;
   }
   if(!removed || !worn)return 148;
   cfg.enabled=cfg.weather=0;hull::draw();auto fibres=hull::field;
   cfg.cutWear=0;hull::draw();
   if(hull::field==fibres)return 149;
   return 0;
  }
  if(!strcmp(args,"--test-session")){
   if(!session::load(session::location(L"lignin.ini")))return 90;
   cfg.detail=1;cfg.display=0;cfg.trim[0]=2;cfg.branch[6]=.67f;cfg.branch[5]=9.24f;
   cfg.hullZoom=std::clamp(.020f*cfg.length/cfg.scale(),1.f,12.f);
   cfg.hullX=0;cfg.hullY=std::min(.57f,1-1/cfg.hullZoom);
   panel=7;editPoint=true;render();hull::draw();snapshot("session-point.bmp");
   cfg.miscuts=.76f;cfg.misalignment=.62f;render();hull::draw();snapshot("session-miscuts.bmp");
   cfg.trim[0]=3;cfg.trim[4]=86;cfg.trim[2]=.87f;cfg.trim[3]=1;cfg.radialChop=0;
   render();hull::draw();snapshot("session-both.bmp");editPoint=false;
   cfg.trim[0]=1;cfg.radialChop=0;render();hull::draw();snapshot("session-chop.bmp");
   cfg.radialChop=1;render();hull::draw();snapshot("session-radial.bmp");
   return 0;
  }
  bool multi=!strcmp(args,"--test-planks");
  bool testDialog=multi || !strcmp(args,"--test-export-dialog");
  bool testSaw=!strcmp(args,"--test-sawmill");
  if(testing && !testDialog && !testSaw)return test();if(strstr(args,"--yz"))cfg.rotate(0);
  if(strstr(args,"--ends"))cfg.detail=1;
  if(!*args || strstr(args,"--fill")){cfg.detail=1;panel=5;cfg.quality=3;cfg.weather=1;cfg.passes=22;cfg.damage[6]=1;cfg.damage[5]=2;cfg.branch[6]=.78f;cfg.hullZoom=1.86f;cfg.hullY=.47f;fillRadius=0;cfg.v[0]=90;panel=2;}
  if(strstr(args,"--grain")){cfg.detail=1;panel=2;cfg.quality=3;cfg.weather=1;cfg.passes=14;cfg.branch[6]=.78f;cfg.hullZoom=1.86f;cfg.hullY=.47f;}
  if(strstr(args,"--split")){cfg.detail=1;panel=5;cfg.quality=3;cfg.weather=1;cfg.branch[6]=.85f;cfg.damage[6]=1;cfg.damage[5]=4;}
  if(strstr(args,"--cuts")){cfg.rotate(0);panel=1;cfg.quality=3;cfg.extension=1.1f;}
  if(strstr(args,"--side")){cfg.detail=15;cfg.weather=1;cfg.quality=3;cfg.display=1;panel=4;}
  if(!*args){
   session::load(session::location(L"defaults.ini"));
   session::load(session::location(L"lignin.ini"));
  }
  WNDCLASSA wc={};wc.hInstance=h;wc.lpszClassName="Lignin";wc.lpfnWndProc=events;wc.hCursor=LoadCursor(NULL,IDC_ARROW);
  RegisterClassA(&wc);
  RECT area;SystemParametersInfoA(SPI_GETWORKAREA,0,&area,0);
  float zoom=std::min({1.f,(area.right-area.left-32)/float(W),(area.bottom-area.top-62-GetSystemMetrics(SM_CYMENU))/float(H)});
  RECT r={0,0,LONG(W*zoom),LONG(H*zoom)};
  DWORD style=WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME|WS_MAXIMIZEBOX);
  HMENU menu=CreateMenu(),presets=CreatePopupMenu();
  AppendMenuW(presets,MF_STRING,MENU_SAVE,L"&Save preset as...");
  AppendMenuW(presets,MF_STRING,MENU_LOAD,L"&Load preset...");
  AppendMenuW(menu,MF_POPUP,(UINT_PTR)presets,L"&Presets");
  AppendMenuW(menu,MF_STRING,MENU_MILL,L"&Sawmill...");
  AppendMenuW(menu,MF_STRING,MENU_MAKER,L"&Maker...");
  AppendMenuW(menu,MF_STRING,MENU_TRUNK,L"&Restore trunk");
  AdjustWindowRect(&r,style,TRUE);
  auto win=CreateWindowA(wc.lpszClassName,"Lignin",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,menu,h,nullptr);
  if(!win)return 2;if(testSaw)return testMill(win);if(testDialog)return testExportDialog(win,multi);
  ShowWindow(win,SW_SHOW);
  MSG m;while(GetMessage(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessage(&m);}return 0;
 }catch(std::exception& e){if(!testing)MessageBoxA(nullptr,e.what(),"Lignin",MB_ICONERROR);return 1;}
}

#endif
