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
 float v[6]={46,1.35f,65,.68f,2.f,.8f};
 float mode=0,overlay=0,x=5,y=3,size=N,inspect=0;
 float angle=90,pivotX=0,rightX=1,rightZ=0;
 float branch[8]={2,3.2f,90,30,3.6f,1.08f,.32f,0};
 float roots[4][4]={},limbs[4][4]={};
 float warp[2]={.55f,.42f},length=100,diameter=20;
 float wear[4]={.23f,.95f,.23f,1.22f},outline=1,enabled=1,weather=0,detail=0;
 float surface[4]={.57f,32,0,1};
 float detailZoom=1,panX=0,panY=0,display=0;
 float hullZoom=1,hullX=0,hullY=0,quality=1;
 float spots[4]={1.85f,12,1,7};
 float cuts[4][4]={},extension=3,transverse=1,manual=0,tip=.38f;
 float stubSpan(int i)const{
  float dot=0;for(int j=0;j<3;j++)dot+=limbs[i][j]*cuts[i][j];
  return (2.5f*roots[i][3]+1.6f*surface[0]+2*abs(surface[2]))/std::max(.4f,dot);
 }
 void fit(){detailZoom=1;panX=panY=0;}
 float damage[8]={.93f,.84f,.42f,1.7f,-48,1,0,0};
 float strain=.96f,passes=10,iteration=0,sideWear=2.4f;
 float coreDensity=5,firstSlice=0,axialScale=1,atlasSize=384;
 float faults[4][4]={};
 float scale() const {return diameter/20;}
 float spanScale() const {return std::max(.62f,scale());}
 void updateLimbs(){
  transverse=std::max(.62f,scale()*(1+.07f*std::max(0.f,extension-3)));
  constexpr float heights[]={40,52,68,21}, offsets[]={0,180,95,-64}, scales[]={1,.82f,.9f,.73f};
  for(int i=0;i<4;i++){
   float h=heights[i]*length/100,a=(branch[2]+offsets[i])*.01745329252f,e=branch[3]*.01745329252f;
   roots[i][0]=v[1]*(sinf(.054f*h-1.6f)+.13f*sinf(.14f*h));
   roots[i][1]=v[1]*.62f*cosf(.069f*h+.2f);
   roots[i][2]=h;roots[i][3]=branch[1]*scales[i]*scale();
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
static_assert(sizeof(Settings)==544);
const char* damageLabels[]={"Pit size variation","Pit depth","Propagation","Rim opening","Angle bias","Fault searches"};
const float damageMin[]={0,0,0,0,-180,1},damageMax[]={1,1.8f,1,3.5f,180,4};
int panel=2;
float fillRadius=0;
int exportScale=5;
const char* surfaceLabels[]={"Surface variation","Drift length","Radial offset"};
const float surfaceMin[]={0,14,-.48f},surfaceMax[]={.95f,80,.48f};
const char* wearLabels[]={"End erosion","Ring resistance","Fibre wear","Sheltering"};
const float wearMax[]={2,1,.45f,2};
const char* spotNames[]={"Spot spacing","Spot length","Localisation","Seed"};
const float spotMin[]={1,3,0,1},spotMax[]={5,30,1,100};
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
} image,probe,closeup,heights,cutTarget,faultTarget,atlas[2];
ComPtr<ID3D11PixelShader> faultPS,peelPS;
ComPtr<ID3D11ShaderResourceView> maps[2];
ComPtr<ID3D11SamplerState> linearClamp;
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
 if(cfg.weather && cfg.passes && cfg.wear[2]){
  ctx->PSSetShader(peelPS.Get(),nullptr,0);
  ID3D11ShaderResourceView* none=nullptr;
  ctx->PSSetShaderResources(2,1,&none);
  for(int j=0;j<=int(cfg.passes);j++){
   cfg.iteration=float(j);
   atlas[j%2].run(nullptr,0);
   ctx->OMSetRenderTargets(0,nullptr,nullptr);
   ctx->PSSetShaderResources(2,1,maps[j%2].GetAddressOf());
  }
  cfg.iteration=0;
 }
}
void updateCuts(){
 cfg.updateLimbs();
 static Settings prev;
 Settings key=cfg;
 memset(key.cuts,0,sizeof(key.cuts));
 memset(key.faults,0,sizeof(key.faults));
 key.detailZoom=key.panX=key.panY=key.hullX=key.hullY=key.hullZoom=0;
 key.detail=key.display=key.x=key.y=key.v[0]=key.pivotX=key.angle=key.rightX=key.rightZ=0;
 key.branch[5]=key.branch[6]=key.branch[7]=0;
 static float saved[4][4]={};
 static float faults[4][4]={};
 static bool valid=false;
 if(!valid || memcmp(&key,&prev,sizeof(key))){
  ctx->PSSetShader(cutPS.Get(),nullptr,0);
  cutTarget.run(saved,sizeof(saved));
  memcpy(cfg.cuts,saved,sizeof(saved));
  updateDamage();
  memcpy(faults,cfg.faults,sizeof(faults));
  ctx->PSSetShader(ps.Get(),nullptr,0);
  prev=key;valid=true;
 }
 memcpy(cfg.cuts,saved,sizeof(saved));
 memcpy(cfg.faults,faults,sizeof(faults));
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
 cutTarget.init(4,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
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
 extra(L"fault.cso","faultPS",faultPS);extra(L"peel.cso","peelPS",peelPS);
 faultTarget.init(64,4,DXGI_FORMAT_R32G32B32A32_FLOAT);
 for(int i=0;i<2;i++){
  atlas[i].init(int(cfg.atlasSize),int(2*cfg.atlasSize),DXGI_FORMAT_R32G32B32A32_FLOAT,true);
  check(dev->CreateShaderResourceView(atlas[i].tex.Get(),nullptr,&maps[i]));
 }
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
#include "export.hpp"
void sample(){updateCuts();cfg.inspect=1;probe.run(data,sizeof(data));cfg.inspect=0;}
void render(){
 sample();
 // Resolve four samples per pixel in all views. Keep relief separate so
 // shading and comparisons do not retrace the surface.
 static unsigned hi[4*N*N];
 cfg.size=2*N;
 if(cfg.detail){
  static Settings previous;
  Settings key=cfg;key.display=0;key.surface[3]=0;key.hullX=key.hullY=key.hullZoom=0;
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
const char* labels[]={"Slice height","Bend","Twist","Irregularity","Ring spacing","Hard band","Medium warp","Fine warp"};
const char* units[]={" mm"," mm"," deg",""," mm","","",""};
const float low[]={0,0,-180,0,.35f,.1f,0,0},high[]={100,2.4f,180,1,4,.90f,1,1};
const char* sideLabels[]={"Branch count","Radius","Azimuth","Elevation","Junction blend","Cut length"};
const char* sideUnits[]={""," mm"," deg"," deg"," mm"," mm"};
const float sideLow[]={0,1,-180,10,.5f,0},sideHigh[]={4,4.5f,180,55,5,7};
void box(HDC d,int x,int y,int w,int h,COLORREF c){
 RECT r{x,y,x+w,y+h};SetDCBrushColor(d,c);FillRect(d,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void text(HDC d,int x,int y,const char* s,int sz=17,COLORREF color=green,const char* face="Segoe UI"){
 auto f=CreateFontA(-sz,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);
 auto old=SelectObject(d,f);SetTextColor(d,color);TextOutA(d,x,y,s,(int)strlen(s));SelectObject(d,old);DeleteObject(f);
}
BITMAPINFO bitmap(){BITMAPINFO b={};auto& h=b.bmiHeader;h.biSize=sizeof(h);h.biWidth=N;h.biHeight=-N;h.biPlanes=1;h.biBitCount=32;return b;}
void paint(HDC d){
 SetBkMode(d,TRANSPARENT);box(d,0,0,W,H,paper);
 auto tab=[&](int x,int w,const char* name,bool active){
  box(d,x,14,w,36,active?green:white);text(d,x+9,21,name,16,active?white:green);
 };
 tab(16,76,"Section",!cfg.detail);tab(96,57,"Ends",cfg.detail>0&&cfg.detail<7);tab(157,55,"Side",cfg.detail==7);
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
 else if(cfg.detail==7)text(d,235,21,"Front surface     Move Slice height to follow the stem",16);
 else{
  tab(228,54,"Top",cfg.detail==1);tab(286,75,"Bottom",cfg.detail==2);
  for(int i=0;i<cfg.branch[0];i++){
   sprintf_s(str,"Stub %d",i+1);tab(368+i*82,78,str,cfg.detail==3+i);
  }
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
  float span=cfg.detail>=3&&cfg.detail<7?cfg.stubSpan(int(cfg.detail)-3):30*cfg.spanScale();
  sprintf_s(str,"%.2f mm across     %.1fx",span/cfg.detailZoom,cfg.detailZoom);text(d,18,799,str,16,muted);
  text(d,270,799,"Wheel to zoom     Drag to pan",16,muted);
  if(cfg.display==1){
   box(d,375,76,2,720,white);box(d,30,89,80,28,green);box(d,641,89,80,28,green);
   text(d,46,92,"Before",16,white);text(d,658,92,"After",16,white);
  }
  if(cfg.display==2||cfg.display==3){
   box(d,35,733,232,48,white);
   for(int i=0;i<212;i++){int v=240-i;box(d,45+i,742,1,9,RGB(v,v,v));}
   text(d,45,755,cfg.display==3?"Hard":"0",15);sprintf_s(str,"%.3f mm",cfg.detail==7?cfg.damage[1]+cfg.sideWear*cfg.wear[2]+.32f*cfg.wear[0]:cfg.enabled*cfg.wear[0]+(cfg.detail<=2?cfg.weather*std::min(.18f*cfg.length,1.6f*cfg.passes*cfg.wear[2]):0));text(d,180,755,cfg.display==3?"Weak":str,15);
  }
 }
 text(d,748,19,"3D hull",21);
 box(d,866,14,101,36,cfg.branch[7]?green:white);
 text(d,878,21,"Slice line",16,cfg.branch[7]?white:green);
 box(d,976,14,71,36,white);text(d,990,21,"Home",16);
 b.bmiHeader.biWidth=hull::B;b.bmiHeader.biHeight=-hull::Ht;
 SetStretchBltMode(d,HALFTONE);SetBrushOrgEx(d,0,0,nullptr);
 StretchDIBits(d,773,76,250,600,0,0,hull::B,hull::Ht,hull::color,&b,DIB_RGB_COLORS,SRCCOPY);
 auto measure=[&](int y,const char* label,float value,float fraction){
  text(d,760,y,label,16);sprintf_s(str,"%.1f mm",value);text(d,954,y,str,16,green,"Consolas");
  box(d,765,y+30,268,2,RGB(195,195,195));box(d,765,y+30,int(268*fraction),2,green);
  box(d,760+int(268*fraction),y+25,11,12,green);
 };
 measure(688,"Length",cfg.length,(cfg.length-30)/170);
 measure(743,"Nominal diameter",cfg.diameter,(cfg.diameter-8)/32);
 text(d,760,799,"Drag to rotate",16,muted);
 sprintf_s(str,"%u triangles",unsigned(hull::triangles.size()/3));text(d,922,799,str,14,muted);
 SetViewportOrgEx(d,310,0,nullptr);
 box(d,751,76,333,742,white);
 auto button=[&](int x,int y,int w,const char* s,bool on){box(d,x,y,w,34,on?green:paper);text(d,x+12,y+6,s,16,on?white:green);};
 if(!cfg.detail){button(768,92,145,"Growth rings",!cfg.mode);button(918,92,145,"Fibre tilt",cfg.mode!=0);}
 else {button(768,92,60,"Fit",false);button(834,92,85,"Zoom in",false);button(925,92,138,"Pits and splits",panel==5);}
 bool branches=panel==1;
 button(768,186,55,"Stem",panel==0);button(827,186,82,"Branches",branches);button(913,186,73,"Erosion",panel==2);button(990,186,76,"Surface",panel==3);
 for(int i=0;i<(panel>=2?1:branches?7:8);i++){
  int y=i?225+(i-1)*(branches?42:37):133;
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
  for(int i=0;i<4;i++){
   int y=228+i*45;
   text(d,770,y,wearLabels[i]);
   sprintf_s(str,i%2?"%.2f":"%.2f mm",cfg.wear[i]);text(d,965,y,str,16,green,"Consolas");
   int dx=int(286*cfg.wear[i]/wearMax[i]);
   box(d,774,y+30,286,2,RGB(195,195,195));box(d,774,y+30,dx,2,green);box(d,769+dx,y+25,11,12,green);
  }
  button(768,413,134,cfg.enabled?"Erosion on":"Erosion off",cfg.enabled!=0);
  button(907,413,156,cfg.weather?"Weathering on":"Weathering off",cfg.weather!=0);
  if(!cfg.detail)button(768,451,142,"Original edge",cfg.outline!=0);
  button(cfg.detail?768:918,451,cfg.detail?295:145,"Weak spots",false);
 }
 if(panel==4){
  for(int i=0;i<4;i++){
   int y=228+i*45;
   text(d,770,y,spotNames[i]);sprintf_s(str,i<2?"%.2f mm":i==2?"%.2f":"%.0f",cfg.spots[i]);text(d,965,y,str,16,green,"Consolas");
   int dx=int(286*(cfg.spots[i]-spotMin[i])/(spotMax[i]-spotMin[i]));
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
   text(d,770,y,labels[k]);sprintf_s(str,j?"%.0f %%":"%.2f mm",cfg.v[k]*(j?100:1));text(d,965,y,str,16,green,"Consolas");
   int dx=int(286*(cfg.v[k]-low[k])/(high[k]-low[k]));
   box(d,774,y+30,286,2,RGB(195,195,195));box(d,774,y+30,dx,2,green);box(d,769+dx,y+25,11,12,green);
  }
  }button(769,625,142,"Preview hull",cfg.quality==1);button(918,625,145,"Fine hull",cfg.quality==3);
  float step=.625f*cfg.transverse/cfg.quality;
  sprintf_s(str,"%.3f mm XY    %.1f samples per ring",step,cfg.v[4]/step);text(d,769,667,str,14,muted,"Consolas");
 }
  if(panel==6){
   auto line=[&](int y,const char* label,float t,const char* value){
    text(d,770,y,label,16);text(d,971,y,value,16,green,"Consolas");
    box(d,774,y+27,286,2,RGB(195,195,195));box(d,774,y+27,int(286*t),2,green);box(d,769+int(286*t),y+22,11,12,green);
   };
   sprintf_s(str,"%.1f x",cfg.coreDensity);
   line(233,"Core ring density",(cfg.coreDensity-1)/7,str);
   text(d,770,279,"STL export",19);
   const int levels[]={1,3,5,10};
   for(int i=0;i<4;i++){sprintf_s(str,"%d x",levels[i]);button(768+i*75,310,68,str,exportScale==levels[i]);}
   if(fillRadius)sprintf_s(str,"%.2f mm",fillRadius);else strcpy_s(str,"Off");
   line(360,"Export fill radius",fillRadius/2.5f,str);
   text(d,770,406,"Fill runs only during export",15,muted);
   auto cost=output::estimate(exportScale,fillRadius);
   sprintf_s(str,"%d x %d x %d samples",72*exportScale,72*exportScale,160*exportScale+4);
   text(d,770,446,str,16,green,"Consolas");
   sprintf_s(str,"XY %.3f mm    Z %.3f mm",.625f*cfg.transverse/exportScale,.00625f*cfg.length/exportScale);
   text(d,770,471,str,16,green,"Consolas");
   text(d,770,509,"Estimated cost",18);
   sprintf_s(str,"%.0f MB STL    %.1f GB RAM",cost.mb,cost.ram/1000);text(d,770,536,str,16,green,"Consolas");
   sprintf_s(str,"About %.0f seconds",ceil(cost.seconds));text(d,770,561,str,16,muted);
   if(output::active)sprintf_s(str,"Cancel export      %ld %%",output::active->progress);
   else strcpy_s(str,"Save binary STL...");
   button(768,601,295,str,true);
   text(d,770,650,"Resolution is relative to Preview hull",15,muted);
   button(769,682,142,"Preview hull",cfg.quality==1);button(918,682,145,"Fine hull",cfg.quality==3);
  }
  for(int j=cfg.detail && panel!=6?0:1;j<2;j++){
   int y=685+42*j;
   text(d,770,y,j?"Seed":"Side fibre wear",16);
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
 switch(msg){
 case WM_TIMER:output::poll(win);return 0;
 case WM_CLOSE:if(output::active){MessageBoxA(win,"Export is running. Finish or cancel it in the export panel first.","Heartwood",MB_OK);return 0;}break;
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
    if(x>=96&&x<=153){cfg.detail=1;if(panel!=5)panel=2;}
    if(x>=157&&x<=212){cfg.detail=7;if(panel!=5)panel=2;}
    if(!cfg.detail){
     if(x>=228&&x<=285)cfg.rotate(90);
     if(x>=293&&x<=350)cfg.rotate(0);
     if(x>=382&&x<=726)drag=7;
    }else if(cfg.detail<7){
     if(x>=228&&x<=282)cfg.detail=1;
     if(x>=286&&x<=361)cfg.detail=2;
     if(x>=368&&x<368+82*cfg.branch[0])cfg.detail=float(3+(x-368)/82);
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
     if(y>=310&&y<=344){const int levels[]={1,3,5,10};exportScale=levels[std::clamp((x-768)/75,0,3)];}
     if(y>=601&&y<=635){
      if(output::active)InterlockedExchange(&output::active->cancel,1);else output::start(win);
      InvalidateRect(win,nullptr,FALSE);return 0;
     }
     if(y>=682&&y<=716)cfg.quality=x<916?1.f:3.f;
    }
    if(!cfg.detail&&panel!=6&&y>=518&&y<=552)cfg.overlay=float(std::min(3,(x-765)/74));
    if(y>=777&&y<=811){if(x<852){cfg=Settings{};panel=2;fillRadius=0;}else panel=6;}
    if(y>=186&&y<=220)panel=x<825?0:x<911?1:x<988?2:3;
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
     for(int i=0;i<4;i++)if(abs(y-259-45*i)<15)drag=14+i;
     if(y>=413&&y<=447){
      if(x<905)cfg.enabled=1-cfg.enabled;else cfg.weather=1-cfg.weather;
     }
     if(y>=451&&y<=485){
      if(!cfg.detail&&x<915)cfg.outline=1-cfg.outline;
      else {panel=4;cfg.detail=7;cfg.weather=1;}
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
     int cy=branches?260+42*(i-1):252+37*(i-1);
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
   cfg.spots[i]=spotMin[i]+(spotMax[i]-spotMin[i])*std::clamp((x-1084)/286.f,0.f,1.f);
   if(i==3)cfg.spots[i]=roundf(cfg.spots[i]);
  }else if(drag>=18){
   int i=drag-18;
   cfg.surface[i]=surfaceMin[i]+(surfaceMax[i]-surfaceMin[i])*std::clamp((x-1084)/286.f,0.f,1.f);
  }else if(drag>=14){
   cfg.wear[drag-14]=wearMax[drag-14]*std::clamp((x-1084)/286.f,0.f,1.f);
  }else if(drag==12){
   float len=roundf(30+170*std::clamp((x-765)/268.f,0.f,1.f));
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
   if(cfg.detail<7 && cfg.detail>cfg.branch[0]+2)cfg.detail=1;
  }else if(drag>=0)cfg.v[drag]=low[drag]+(high[drag]-low[drag])*std::clamp((x-1084)/286.f,0.f,1.f);
  if(drag!=9&&drag!=22)dirty=true;
  if(drag!=6&&drag!=21)hullDirty=true;
  InvalidateRect(win,nullptr,FALSE);return 0;}
 }
 return DefWindowProcA(win,msg,wp,lp);
}
int test(){
 render();
 hull::draw();
 if(hull::color[hull::Ht/2*hull::B+hull::B/2]==hull::color[0])return 20;
 auto snapshot=[](const char* path){
  BITMAPINFO info=bitmap();info.bmiHeader.biWidth=W;info.bmiHeader.biHeight=-H;
  auto dc=CreateCompatibleDC(nullptr);void* raw=nullptr;
  auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&raw,nullptr,0);
  auto old=SelectObject(dc,bmp);paint(dc);GdiFlush();
  BITMAPFILEHEADER f={};f.bfType=0x4D42;f.bfOffBits=sizeof(f)+sizeof(info.bmiHeader);f.bfSize=f.bfOffBits+W*H*4;
  FILE* fp=nullptr;fopen_s(&fp,path,"wb");
  if(fp){fwrite(&f,sizeof(f),1,fp);fwrite(&info.bmiHeader,sizeof(info.bmiHeader),1,fp);fwrite(raw,W*4,H,fp);fclose(fp);}
  SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
 };
 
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
 cfg=Settings{};cfg.detail=7;cfg.weather=1;hull::draw();render();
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
   for(int i=0;i<3;i++)for(int j=0;j<3;j++){
    float dot=0,av=0;
    for(int k=0;k<3;k++){dot+=data[i][k]*data[j][k];av+=data[3+j][k]*data[i][k];}
    if(!(fabs(dot-(i==j))<.001 && fabs(av-data[i][j]/(1<<i))<.001))return 15;
   }
  }
 }
 cfg=Settings{};cfg.v[0]=3;cfg.branch[0]=0;sample();
 float farField[6][4];memcpy(farField,data,sizeof(data));cfg.branch[0]=4;sample();
 if(memcmp(farField,data,sizeof(data)))return 16;
 cfg=Settings{};cfg.x=cfg.y=cfg.v[1]=0;sample();if(data[0][3]>.0001)return 8;
 
 cfg=Settings{};cfg.detail=7;cfg.weather=1;cfg.quality=3;cfg.display=1;panel=4;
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
 cfg.v[4]=.35f;cfg.display=0;zoomAt(false,3,.1f,.08f);hull::draw();render();snapshot("narrow.bmp");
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
 cfg.damage[6]=0;cfg.detail=7;cfg.display=1;render();hull::draw();snapshot("pits.bmp");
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
 cfg.passes=14;cfg.wear[0]=0;panel=2;render();hull::draw();snapshot("zero-end.bmp");
 auto edgeOnly=hull::field;
 cfg.passes=0;hull::draw();
 int rim=0;
 for(int i=0;i<int(edgeOnly.size());i++){
  int x=i%hull::S-hull::S/2,y=i/hull::S%hull::S-hull::S/2;
  if(x*x+y*y<18*18 && fabsf(edgeOnly[i]-hull::field[i])>.0001f)return 60;
  if(edgeOnly[i]>=0 && hull::field[i]<0)rim++;
 }
 if(!rim)return 61;
 cfg.wear[0]=.23f;cfg.detail=7;cfg.hullZoom=1;cfg.hullY=0;cfg.branch[6]=.31f;
 cfg.damage[1]=0;cfg.sideWear=0;hull::draw();auto plain=hull::field;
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
 cfg.spots[3]=37;render();hull::draw();if(hull::field==beforeFill)return 65;
 cfg.spots[3]=7;render();hull::draw();if(hull::field!=beforeFill)return 66;
 fillRadius=0;panel=6;snapshot("export-panel.bmp");
 cfg.coreDensity=1;hull::draw();if(hull::field==beforeFill)return 67;
 return 0;
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR args,int){
 bool testing=strstr(args,"--test")!=nullptr;
 try{
  if(!strncmp(args,"--worker ",9))return output::worker(args+9);
  if(!strcmp(args,"--test-worker")){
   const wchar_t* file=L"worker-test.stl";
   if(GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES)return 88;
   cfg.weather=1;cfg.damage[6]=1;cfg.damage[5]=2;cfg.passes=14;exportScale=5;
   output::launch(nullptr,file);if(!output::active)return 89;
   if(WaitForSingleObject(output::process,180000)!=WAIT_OBJECT_0)return 90;
   bool done=output::active->progress==100;
   output::release();return done?0:91;
  }
  if(!strncmp(args,"--sample ",9)){
   output::Job job{};job.scale=atoi(args+9);if(job.scale<1||job.scale>10)return 87;
   job.model.weather=1;job.model.damage[6]=1;job.model.damage[5]=2;
   job.radius=strstr(args,"fill")?1.1f:0;
   swprintf_s(job.path,L"wood-%dx%s.stl",job.scale,job.radius?L"-fill":L"");
   if(GetFileAttributesW(job.path)!=INVALID_FILE_ATTRIBUTES)return 88;
   output::run(job);return job.progress==100?0:82;
  }
  init();if(testing)return test();if(strstr(args,"--yz"))cfg.rotate(0);
  if(strstr(args,"--ends"))cfg.detail=1;
  if(!*args || strstr(args,"--fill")){cfg.detail=1;panel=5;cfg.quality=3;cfg.weather=1;cfg.passes=14;cfg.damage[6]=1;cfg.damage[5]=2;cfg.branch[6]=.78f;cfg.hullZoom=1.86f;cfg.hullY=.47f;fillRadius=0;cfg.v[0]=90;panel=6;}
  if(strstr(args,"--grain")){cfg.detail=1;panel=2;cfg.quality=3;cfg.weather=1;cfg.passes=14;cfg.branch[6]=.78f;cfg.hullZoom=1.86f;cfg.hullY=.47f;}
  if(strstr(args,"--split")){cfg.detail=1;panel=5;cfg.quality=3;cfg.weather=1;cfg.branch[6]=.85f;cfg.damage[6]=1;cfg.damage[5]=4;}
  if(strstr(args,"--cuts")){cfg.rotate(0);panel=1;cfg.quality=3;cfg.extension=1.1f;}
  if(strstr(args,"--side")){cfg.detail=7;cfg.weather=1;cfg.quality=3;cfg.display=1;panel=4;}
  WNDCLASSA wc={};wc.hInstance=h;wc.lpszClassName="Heartwood";wc.lpfnWndProc=events;wc.hCursor=LoadCursor(NULL,IDC_ARROW);
  RegisterClassA(&wc);
  RECT area;SystemParametersInfoA(SPI_GETWORKAREA,0,&area,0);
  float zoom=std::min({1.f,(area.right-area.left-32)/float(W),(area.bottom-area.top-62)/float(H)});
  RECT r={0,0,LONG(W*zoom),LONG(H*zoom)};
  DWORD style=WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME|WS_MAXIMIZEBOX);
  AdjustWindowRect(&r,style,FALSE);
  auto win=CreateWindowA(wc.lpszClassName,"Heartwood - Wear inspection",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,h,nullptr);
  if(!win)return 2;ShowWindow(win,SW_SHOW);
  MSG m;while(GetMessage(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessage(&m);}return 0;
 }catch(std::exception& e){if(!testing)MessageBoxA(nullptr,e.what(),"Heartwood",MB_ICONERROR);return 1;}
}

























