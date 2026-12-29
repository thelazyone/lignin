// Marching cubes with face connectivity generated from the corner signs.
// Only crossing cells emit triangles. Shared faces use the same centre test.
#include <vector>
#include <functional>
namespace hull {
constexpr int B=600,Ht=1440;
int intervals(int scale){return 160*scale+std::max(0,int(ceilf(cfg.length*1.6f))-160);}
int Z=164,baseLayer=0;
double gridSeconds=0;
int S=72,A=72*72;
constexpr float pitch=.625f;
struct V {
 float x,y,z;
 V operator+(V a)const{return {x+a.x,y+a.y,z+a.z};}
 V operator-(V a)const{return {x-a.x,y-a.y,z-a.z};}
 V operator*(float t)const{return {x*t,y*t,z*t};}
};
struct Vertex {V p,n;};
std::vector<float> field;
unsigned color[B*Ht];
std::vector<Vertex> triangles;
V grad(int i){return {(field[i+1]-field[i-1])*cfg.quality/cfg.transverse,(field[i+S]-field[i-S])*cfg.quality/cfg.transverse,(field[i+A]-field[i-A ])*100*cfg.axialScale/cfg.length};}
void extract(int first=1,int stop=-1){
 if(stop<0)stop=Z-2;
 const int offsets[]={0,1,S+1,S,A,A+1,A+S+1,A+S};
 constexpr int edges[][2]={{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
 constexpr int faces[][5]={{0,1,2,3,0},{4,5,6,7,4},{0,9,4,8,0},{1,10,5,9,1},{2,11,6,10,2},{3,8,7,11,3}};
 triangles.clear();
 for(int z=first;z<stop;z++)for(int y=1;y<S-2;y++)for(int x=1;x<S-2;x++){
  int base=z*A+y*S+x;
  int mask=0;float f[8];
  for(int j=0;j<8;j++){
   f[j]=field[base+offsets[j]];
   if(f[j]<0)mask|=1<<j;
  }
  if(mask==0||mask==255)continue;
  Vertex v[12];int adj[12][2],degree[12]={};bool used[12]={},hit[12]={};
  for(int e=0;e<12;e++){
   int a=edges[e][0],b=edges[e][1];
   if((f[a]<0)==(f[b]<0))continue;
   hit[e]=true;
   if(offsets[a]>offsets[b])std::swap(a,b);
   // Keep shared edge vertices distinct even after binary STL float rounding.
   float t=std::clamp(f[a]/(f[a]-f[b]),.001f,.999f);
   auto point=[&](int i){int o=offsets[i];return V{(x+o%S-(S-1)*.5f)*cfg.transverse/cfg.quality,(y+(o/S)%S-(S-1)*.5f)*cfg.transverse/cfg.quality,(baseLayer+z+o/A-1.5f)*cfg.length/(100*cfg.axialScale)}*pitch;};
   v[e]={point(a)+(point(b)-point(a))*t,grad(base+offsets[a])*(1-t)+grad(base+offsets[b])*t};
  }
  auto link=[&](int i,int j){adj[i][degree[i]++]=j;adj[j][degree[j]++]=i;};
  bool ambiguous=false;
  for(auto& face:faces){
   int ids[4],n=0;
   for(int j=0;j<4;j++)if(hit[face[j]])ids[n++]=face[j];
   if(n==2)link(ids[0],ids[1]);
   if(n==4){
    ambiguous=true;
    double sum=0;
    for(int j=0;j<4;j++)sum+=f[edges[ids[j]][0]]+double(f[edges[ids[j]][1]]);
    int k=((sum<0)==(f[face[4]]<0))?0:1;
    link(ids[k],ids[k+1]);link(ids[k+2],ids[(k+3)%4]);
   }
  }
  for(int start=0;start<12;start++)if(hit[start]&&!used[start]){
   int prev=-1,j=start;
   // Orient each loop from its first face segment. The polygon goes
   // into the cube and its normal points from negative to positive.
   int nextEdge=adj[start][0];
   V inward{};
   const V directions[]={{0,0,1},{0,0,-1},{0,1,0},{-1,0,0},{0,-1,0},{1,0,0}};
   for(int fidx=0;fidx<6;fidx++){
    int matches=0;
    for(int q=0;q<4;q++)matches+=faces[fidx][q]==start||faces[fidx][q]==nextEdge;
    if(matches==2){inward=directions[fidx];break;}
   }
   V e=v[nextEdge].p-v[start].p;
   V normal={e.y*inward.z-e.z*inward.y,e.z*inward.x-e.x*inward.z,e.x*inward.y-e.y*inward.x};
   int lo=edges[start][0],hi=edges[start][1];
   if(offsets[lo]>offsets[hi])std::swap(lo,hi);
   int axis=offsets[hi]-offsets[lo];
   bool reverse=((axis==1?normal.x:axis==S?normal.y:normal.z)<0)==(f[lo]<0);
   int loop[12],num=0;
   do {
    loop[num++]=j;used[j]=true;
    int next=adj[j][adj[j][0]==prev];
    if(!ambiguous && prev>=0 && next!=start){
     triangles.push_back(v[start]);triangles.push_back(v[reverse?next:j]);triangles.push_back(v[reverse?j:next]);
    }
    prev=j;j=next;
   }while(j!=start);
   // A diagonal on an ambiguous shared face can appear in both cells.
   // Keep all non-boundary edges strictly inside their originating cell.
   if(ambiguous){
    Vertex centre{};
    for(int q=0;q<num;q++){
     centre.p=centre.p+v[loop[q]].p*(1.f/num);
     centre.n=centre.n+v[loop[q]].n*(1.f/num);
    }
    for(int q=0;q<num;q++){
     int u=loop[q],w=loop[(q+1)%num];
     triangles.push_back(centre);triangles.push_back(v[reverse?w:u]);triangles.push_back(v[reverse?u:w]);
    }
   }
  }
 }
}
Target grid,frame;
ComPtr<ID3D11VertexShader> vertex;
ComPtr<ID3D11PixelShader> fragment;
ComPtr<ID3D11ShaderResourceView> vertices;
ComPtr<ID3D11DepthStencilView> depth;
ComPtr<ID3D11RasterizerState> raster;
void init(const std::wstring& path){
 frame.init(B,Ht,DXGI_FORMAT_B8G8R8A8_UNORM);
 for(int i=0;i<2;i++){
  ComPtr<ID3DBlob> code,err;
  HRESULT hr=D3DCompileFromFile(path.c_str(),nullptr,nullptr,i?"hullPS":"hullVS",i?"ps_5_0":"vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&err);
  if(FAILED(hr))throw std::runtime_error(err?(char*)err->GetBufferPointer():"Hull compilation failed");
  if(i) check(dev->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&fragment));
  else check(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&vertex));
 }
 auto d=frame.d;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;d.Format=DXGI_FORMAT_D32_FLOAT;d.Usage=D3D11_USAGE_DEFAULT;d.CPUAccessFlags=0;
 ComPtr<ID3D11Texture2D> t;check(dev->CreateTexture2D(&d,nullptr,&t));check(dev->CreateDepthStencilView(t.Get(),nullptr,&depth));
 D3D11_RASTERIZER_DESC rs={};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
 check(dev->CreateRasterizerState(&rs,&raster));
}
// Separable squared Euclidean distance transform. Store the lower envelope
// of one parabola per finite site. Voxel pitches are physical millimetres.
using FillProgress=std::function<void(float)>;
void distanceTransform(std::vector<float>& d,int nx,int ny,int nz,float xy,float dz,const FillProgress& report,float base){
 const int dim[]={nx,ny,nz},stride[]={1,nx,nx*ny};
 for(int axis=0;axis<3;axis++){
  int a=(axis+1)%3,b=(axis+2)%3,n=dim[axis],s=stride[axis];
  float step=axis==2?dz:xy,w=step*step;
  std::vector<float> start(n),cost(n);
  std::vector<int> site(n);
  for(int j=0;j<dim[a];j++)for(int k=0;k<dim[b];k++){
   if(report && k==0 && j%16==0)report(base+.1f*(axis+float(j)/dim[a]));
   float* row=d.data()+j*stride[a]+k*stride[b];
   int last=-1;
   for(int i=0;i<n;i++){
    float val=row[i*s],cross=-1e9f;
    if(val>=1e8f)continue;
    while(last>=0){
     int q=site[last];
     cross=.5f*(i+q+(val-cost[last])/(w*(i-q)));
     if(cross>start[last])break;
     last--;
    }
    ++last;site[last]=i;cost[last]=val;start[last]=last?cross:-1e9f;
   }
   if(last<0)continue;
   int t=0;
   for(int i=0;i<n;i++){
    while(t<last && start[t+1]<i)t++;
    int delta=i-site[t];row[i*s]=cost[t]+w*delta*delta;
   }
  }
 }
}
int filledSamples=0;
void fillConcavities(float radius,const FillProgress& report={}){
 filledSamples=0;
 if(radius<=0)return;
 float xy=pitch*cfg.transverse/cfg.quality,dz=pitch*cfg.length/(100*cfg.axialScale);
 int x0=S,x1=0,y0=S,y1=0;
 for(int i=0;i<A*Z;i++)if(field[i]<0){
  int x=i%S,y=(i/S)%S;
  x0=std::min(x,x0);x1=std::max(x,x1);y0=std::min(y,y0);y1=std::max(y,y1);
 }
 if(x1<x0)return;
 int pad=int(ceilf(radius/xy))+2,pz=int(ceilf(radius/dz))+2;
 int nx=x1-x0+1+2*pad,ny=y1-y0+1+2*pad,nz=Z+2*pz,area=nx*ny;
 auto index=[&](int x,int y,int z){return (z+pz)*area+(y-y0+pad)*nx+x-x0+pad;};
 const float inf=1e9f;
 if(int64_t(area)*nz>INT_MAX)throw std::runtime_error("Fill grid too large. Reduce the fill radius or resolution.");
 std::vector<float> d(area*nz,inf);
 for(int z=0;z<Z;z++)for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)
  if(field[z*A+y*S+x]<0)d[index(x,y,z)]=0;
 distanceTransform(d,nx,ny,nz,xy,dz,report,.06f);
 // The entire padded boundary is connected to open air. Flood only ball
 // centres reachable from it, excluding sealed pockets and narrow necks.
 std::deque<int> queue;
 auto visit=[&](int i){if(d[i]>radius*radius){d[i]=-1;queue.push_back(i);}};
 visit(0);
 size_t visited=0;
 while(!queue.empty()){
  if(report && (++visited%262144)==0)report(.36f+.28f*float(visited)/d.size());
  int i=queue.front(),x=i%nx,y=i/nx%ny;queue.pop_front();
  if(x)visit(i-1);if(x+1<nx)visit(i+1);
  if(y)visit(i-nx);if(y+1<ny)visit(i+nx);
  if(i>=area)visit(i-area);if(i+area<int(d.size()))visit(i+area);
 }
 for(float& v:d)v=v<0?0:inf;
 distanceTransform(d,nx,ny,nz,xy,dz,report,.65f);
 // Leave a shallow witness groove and a sampling allowance. Never carve
 // away existing wood or move the outer surface outside the original bounds.
 float reach=radius+std::max(.34f,std::max(xy,dz));
 for(int z=1;z<Z-1;z++)for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
  float& v=field[z*A+y*S+x];
  float dist=d[index(x,y,z)];
  if(dist<=reach*reach)continue;
  if(v>=0)filledSamples++;
  v=std::min(v,reach-sqrtf(dist));
 }
}
int builds=0;
void update(){

 float key[]={cfg.v[1],cfg.v[2],cfg.v[3],cfg.branch[0],cfg.branch[1],cfg.branch[2],cfg.branch[3],cfg.branch[4],cfg.warp[0],cfg.warp[1],cfg.length,cfg.diameter,
              cfg.wear[0],cfg.wear[1],cfg.wear[2],cfg.wear[3],cfg.enabled,cfg.v[4],cfg.v[5],cfg.weather,
              cfg.surface[0],cfg.surface[1],cfg.surface[2],cfg.quality,cfg.spots[0],cfg.spots[1],cfg.spots[2],cfg.spots[3],cfg.extension,
              cfg.damage[0],cfg.damage[1],cfg.damage[2],cfg.damage[3],cfg.damage[4],cfg.damage[5],cfg.damage[6],cfg.damage[7],cfg.strain,cfg.passes,cfg.manual,cfg.tip,cfg.sideWear,cfg.coreDensity,
              cfg.trim[0],cfg.trim[1],cfg.trim[2],cfg.trim[3],cfg.trim[4],cfg.trim[5],cfg.trim[6],cfg.trim[7],cfg.cutWear,cfg.radialChop,cfg.miscuts,cfg.misalignment,cfg.pointSeed,cfg.pointVariation,
              cfg.scars[0],cfg.scars[1],cfg.scars[2],cfg.scars[3],cfg.scars[4],cfg.scars[5],cfg.scars[6],cfg.pitRadius,
              cfg.sawn,cfg.sawAngle,cfg.board[0],cfg.board[1],cfg.board[2],cfg.board[3]};
 static float last[sizeof(key)/sizeof(float)]={};
 bool same=builds && !memcmp(last,key,sizeof(key));
 if(same)return;
 int layers=intervals(1);
 cfg.axialScale=layers/160.f;
 if(S!=72*int(cfg.quality)||Z!=layers+4||field.empty()){
  Z=layers+4;
  S=72*int(cfg.quality);A=S*S;field.resize(A*Z);
  grid.init(72*S,Z*int(cfg.quality),DXGI_FORMAT_R32_FLOAT);
 }
 updateCuts();cfg.inspect=2;
 auto start=std::chrono::steady_clock::now();
 grid.run(field.data(),72*S*4);cfg.inspect=0;
 gridSeconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
 extract();
 if(triangles.empty()){
  // A cut may miss the wood after a seed or diameter change.
  vertices.Reset();memcpy(last,key,sizeof(key));builds++;return;
 }
 D3D11_BUFFER_DESC b={};b.ByteWidth=UINT(triangles.size()*sizeof(Vertex));b.StructureByteStride=sizeof(Vertex);
 b.BindFlags=D3D11_BIND_SHADER_RESOURCE;b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.Usage=D3D11_USAGE_IMMUTABLE;
 D3D11_SUBRESOURCE_DATA src={triangles.data(),0,0};
 ComPtr<ID3D11Buffer> buffer;
 check(dev->CreateBuffer(&b,&src,&buffer));
 D3D11_SHADER_RESOURCE_VIEW_DESC view={};view.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;view.Buffer.NumElements=UINT(triangles.size());
 check(dev->CreateShaderResourceView(buffer.Get(),&view,vertices.ReleaseAndGetAddressOf()));
 memcpy(last,key,sizeof(key));builds++;
}
void draw(){
 update();
 if(triangles.empty()){std::fill_n(color,B*Ht,0xffeeeeee);return;}
 ctx->VSSetShader(vertex.Get(),nullptr,0);ctx->PSSetShader(fragment.Get(),nullptr,0);
 ctx->VSSetConstantBuffers(0,1,buf.GetAddressOf());ctx->VSSetShaderResources(0,1,vertices.GetAddressOf());
 ctx->RSSetState(raster.Get());
 const float bg[]={.92f,.92f,.92f,1};
 ctx->ClearRenderTargetView(frame.view.Get(),bg);ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
 frame.run(color,B*4,UINT(triangles.size()),depth.Get());
 ctx->RSSetState(nullptr);
 ID3D11ShaderResourceView* empty=nullptr;ctx->VSSetShaderResources(0,1,&empty);
 ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
}
}
