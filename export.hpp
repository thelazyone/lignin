#pragma once
#include "simplify.hpp"
#include <filesystem>
// The worker owns a separate D3D context and a snapshot of the editor settings.
namespace output {
struct Job {
 Settings model;
 float sizePercent=10;
 float radius;
 int scale;
 wchar_t path[MAX_PATH];
 volatile LONG progress,cancel;
 unsigned faces,target,original;
 volatile LONG stage;
 bool protectExisting;
 char error[256];
};
HANDLE mapping=nullptr,process=nullptr;
Job* active=nullptr;
// A batch freezes one settings snapshot and launches one worker per file.
struct Series {
 Settings model;
 float sizePercent=10;
 float radius=0;
 int scale=1,first=1,count=0,done=0;
 unsigned target=0;
 std::wstring folder;
 std::vector<Plank> boards;
 int stride()const{return std::max(1,int(boards.size()));}
 int total()const{return count*stride();}
 int seedAt(int index)const{return first+index/stride();}
 bool valid()const{return first>=1 && first<=100 && count>=1 && count<=101-first;}
 std::wstring filename(int index)const{
  wchar_t file[96];
  if(boards.empty())swprintf_s(file,L"Lignin-%03d-%dx.stl",seedAt(index),scale);
  else swprintf_s(file,L"Lignin-%03d-plank%02d-%dx.stl",seedAt(index),index%stride()+1,scale);
  return file;
 }
 std::wstring path(int index)const{
  return (std::filesystem::path(folder)/filename(index)).wstring();
 }
 std::wstring validate()const{
  if(!valid())return L"Choose a range between seed 1 and seed 100.";
  DWORD attr=GetFileAttributesW(folder.c_str());
  if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY))
   return L"Choose an existing output folder.";
  for(int i=0;i<total();i++){
   auto file=path(i);
   if(file.size()+24>=MAX_PATH)return L"Choose a shorter output path.";
   if(GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES)
    return filename(i)+L" already exists. Choose another folder or seed range.";
   if(GetLastError()!=ERROR_FILE_NOT_FOUND)return L"Cannot check the output folder.";
  }
  return {};
 }
} series;
int percent(){
 if(!active)return 0;
 return series.count?(100*series.done+active->progress)/series.total():active->progress;
}

// Crop symmetric empty margins without moving the zero crossing lattice.
int gridWidth(int k){
 int full=72*k;
 if(!cfg.sawn)return full;
 float a=cfg.sawAngle*.01745329252f,c=fabsf(cosf(a)),s=fabsf(sinf(a));
 float x=2*fabsf(cfg.board[0])+cfg.board[2]*c+cfg.board[3]*s;
 float y=2*fabsf(cfg.board[1])+cfg.board[2]*s+cfg.board[3]*c;
 return std::min(full,8*int(ceilf(std::max(x,y)*k/(5*cfg.transverse)))+8);
}
struct Estimate { double samples,seconds,mb,ram; };
Estimate estimate(int k,float radius,unsigned target=targetFaces){
 double s=gridWidth(k),z=hull::intervals(k)+4,n=s*s*z;
 double ratio=n/std::max<size_t>(1,hull::field.size());
 // Count-based first approximation, scaled separately for caps and walls.
 double triangles=0;
 for(size_t i=0;i<hull::triangles.size();i+=3){
  auto normal=hull::triangles[i].n;
  double nz=abs(normal.z)/sqrt(1e-16+normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
  triangles+=k/cfg.quality*((1-nz)*(z-4)/hull::intervals(1)+nz*k/cfg.quality);
 }
 double ram=210+4*s*s*70/1e6;
 if(radius>0){
  double pad=2*(ceil(radius*k/(.625*cfg.transverse))+2);
  double extra=2*(ceil(radius*(z-4)/cfg.length)+2);
  double halo=2*(ceil((2*radius+.34)*(z-4)/cfg.length)+4)+3;
  double band=std::min(z,halo+std::max(48.,120000000/(s*s)));
  ram+=4*(s*s*(band+halo)+(s+pad)*(s+pad)*(band+extra))/1e6;
 }
 double outputFaces=target?std::min(triangles,double(target)):triangles;
 if(target)ram+=triangles*210./1e6;
 if(cfg.weather && cfg.passes && cfg.wear[2]){
  double width=8*ceil(45*cfg.transverse/(8*wearPitch(k)));
  ram+=8*std::min(134217728.,width*width*(cfg.length/ wearPitch(k)+36))/1e6;
 }
 return {n,1+ratio*hull::gridSeconds+n*(radius>0?2.0e-7:1.2e-8)+triangles*1e-7+(triangles-outputFaces)*4e-6,outputFaces*50/1e6,ram};
}
void checkJob(Job& job,int value){
 if(job.cancel)throw std::runtime_error("Export cancelled.");
 InterlockedExchange(&job.progress,value);
}
void writeBytes(FILE* file,const void* bytes,size_t size){
 if(fwrite(bytes,1,size,file)!=size)throw std::runtime_error("Cannot write STL. Check free disk space.");
}
void emit(FILE* file,Job& job){
 using namespace hull;
 for(size_t i=0;i<triangles.size();i+=3){
  V a=triangles[i].p,b=triangles[i+1].p,c=triangles[i+2].p;
  V u=b-a,v=c-a;
  V n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
  float length=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
  if(length==0)continue;
  if(!std::isfinite(length))throw std::runtime_error("Non-finite mesh coordinate.");
  const float s=job.sizePercent/100.f;
  V record[]={n*(1/length),a*s,b*s,c*s};
  static_assert(sizeof(record)==48);
  unsigned short tag=0;
  writeBytes(file,record,48);writeBytes(file,&tag,2);
  job.faces++;
 }
}
void generate(FILE* file,Job& job){
 using namespace hull;
 simplify::Mesh mesh;
 auto batch=[&](){if(job.target)mesh.append();else emit(file,job);};
 checkJob(job,1);
 // Sampling, weathering and fill use different physical footprints.
 // Align weather bands to a common lattice and discard their boundary halo.
 cfg.exportPitch=cfg.weather && cfg.passes && cfg.wear[2] && job.scale>=5?wearPitch(job.scale):0;
 updateCuts();
 cfg.inspect=3;
 S=gridWidth(job.scale);A=S*S;cfg.size=float(S);
 int total=intervals(job.scale)+4;
 float dz=cfg.length/(total-4);
 int weatherEnd=-1;
 if(cfg.exportPitch){
  int w=8*int(ceilf(45*cfg.transverse/(8*cfg.exportPitch)));
  int capacity=std::min(2048,4*(134217728/(w*w*4)));
  cfg.weatherLayers=float(std::min(capacity,4*int(ceilf(cfg.length/(4*cfg.exportPitch)))+32));
 }
 grid.init(8*S,2*S,DXGI_FORMAT_R32_FLOAT);
 std::vector<float> tile(16*A);
 bool fill=job.radius>0;
 // Retain original samples on both sides of each fill boundary. Reuse
 // the actual crossing plane so even narrow closed pockets weld exactly.
 int halo=fill?int(ceilf((2*job.radius+.34f)/dz))+4:0;
 int keep=3+2*halo;
 int capacity=fill?std::min(total,keep+16*std::max(3,120000000/(16*A))):19;
 if(int64_t(capacity)*A>INT_MAX)throw std::runtime_error("Fill band too large. Reduce the fill radius or sampling level.");
 field.resize(size_t(A)*capacity);
 std::vector<float> overlap,join;
 int finish=job.target?54:95;
 int offset=0;
 baseLayer=0;
 for(int first=0;first<total;first+=16){
  int layers=std::min(16,total-first);
  int progress=2+(finish-2)*first/total;
  checkJob(job,progress);
  if(cfg.exportPitch && first>=weatherEnd){
   job.stage=6;
   int depth=int(cfg.weatherLayers);
   int margin=std::min(depth/3,32+int(cfg.passes)*4);
   int start=int(floorf((first-1.5f)*dz/cfg.exportPitch))-margin;
   if(depth>=cfg.length/cfg.exportPitch+16)start=-8;
   cfg.weatherCentre=(start+depth/2)*cfg.exportPitch;
   weatherEnd=depth>=cfg.length/cfg.exportPitch+16?total:
       int((start+depth-margin)*cfg.exportPitch/dz)-16;
   // Filter ring hardness at the simulation pitch, not the finer extraction pitch.
   cfg.inspect=0;ageStock();cfg.inspect=3;
   checkJob(job,progress);
  }
  job.stage=1;
  cfg.firstSlice=float(first);
  grid.run(tile.data(),8*S*4);
  for(int j=0;j<layers;j++)for(int y=0;y<S;y++){
   float* src=tile.data()+((j/8*S+y)*8+j%8)*S;
   float* line=field.data()+(offset+j)*A+y*S;
   memcpy(line,src,S*sizeof(float));
   if(line[1]<0 || line[S-2]<0 || ((y==1||y==S-2)&&*std::min_element(line,line+S)<0))
    throw std::runtime_error("Wood reaches the grid boundary. Shorten branch cuts or reduce branch size.");
  }
  offset+=layers;
  bool last=first+layers==total;
  if(!last && (capacity==total || offset+16<=capacity))continue;
  Z=offset;
  int begin=baseLayer?halo+1:1,stop=Z-2-(last?0:halo);
  if(!last)overlap.assign(field.begin()+(Z-keep)*A,field.begin()+Z*A);
  if(fill){
   job.stage=2;
   fillConcavities(job.radius,[&](float){checkJob(job,progress);});
   if(!join.empty())std::copy(join.begin(),join.end(),field.begin()+begin*A);
   if(!last)join.assign(field.begin()+stop*A,field.begin()+(stop+1)*A);
  }
  job.stage=3;
  for(int layer=begin;layer<stop;layer+=16){
   checkJob(job,progress);
   extract(layer,std::min(layer+16,stop));batch();
  }
  if(!last){
   std::copy(overlap.begin(),overlap.end(),field.begin());
   baseLayer+=Z-keep;offset=keep;
  }
 }
 if(job.target){
  std::vector<float>{}.swap(overlap);std::vector<float>{}.swap(join);
  std::vector<float>{}.swap(field);
  job.stage=4;job.original=unsigned(mesh.faces.size());checkJob(job,finish);
  mesh.reduce(job.target,[&](unsigned initial,unsigned left){
   checkJob(job,finish+int(38.*(initial-left)/(initial-job.target)));
  });
  job.stage=7;checkJob(job,94);
  // A positive relaxation followed by a smaller reverse step reduces
  // grid faceting without repeatedly shrinking the whole surface.
  std::vector<simplify::Quadric>{}.swap(mesh.planes);
  float limit=.32f*std::min(.24f,std::max(dz,.625f*cfg.transverse/job.scale));
  mesh.smooth(.48f,limit);checkJob(job,95);
  mesh.smooth(-.21f,limit*.6f);checkJob(job,96);
  job.stage=5;triangles.clear();
  for(auto face:mesh.faces){
   for(auto i:face.v)triangles.push_back({mesh.points[i],{}});
   if(triangles.size()>=3*32768){
    emit(file,job);triangles.clear();checkJob(job,96+int(3.*job.faces/mesh.faces.size()));
   }
  }
  emit(file,job);
 }
 if(!job.target)job.stage=5;
 if(!job.faces)throw std::runtime_error("Empty export.");
 checkJob(job,99);
}
void run(Job& job){
 std::wstring temp=std::wstring(job.path)+L"."+std::to_wstring(GetCurrentProcessId())+L".partial";
 FILE* file=nullptr;
 bool created=false;
 try{
  cfg=job.model;cfg.quality=float(job.scale);cfg.axialScale=hull::intervals(job.scale)/160.f;

  init();
  if(_wfopen_s(&file,temp.c_str(),L"wbx"))throw std::runtime_error("Could not create temporary file beside the requested STL.");
  created=true;
  char header[84]="Lignin | millimetres";
  writeBytes(file,header,sizeof(header));
  generate(file,job);
  if(_fseeki64(file,80,SEEK_SET))throw std::runtime_error("Cannot finish STL header.");
  writeBytes(file,&job.faces,4);
  int error=fclose(file);file=nullptr;
  if(job.cancel)throw std::runtime_error("Export cancelled.");
  DWORD flags=MOVEFILE_WRITE_THROUGH|(job.protectExisting?0:MOVEFILE_REPLACE_EXISTING);
  if(error || !MoveFileExW(temp.c_str(),job.path,flags))
   throw std::runtime_error("Cannot save the finished STL.");
  InterlockedExchange(&job.progress,100);
 }catch(std::exception& e){
  if(file)fclose(file);
  if(created)DeleteFileW(temp.c_str());
  strncpy_s(job.error,e.what(),_TRUNCATE);
 }
}
int worker(const char* name){
 HANDLE map=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
 if(!map)return 80;
 auto job=(Job*)MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Job));
 if(!job)return 81;
 run(*job);
 int result=job->progress==100?0:82;
 UnmapViewOfFile(job);CloseHandle(map);return result;
}
void release(){
 if(active)UnmapViewOfFile(active);
 if(mapping)CloseHandle(mapping);
 if(process)CloseHandle(process);
 process=mapping=nullptr;active=nullptr;
}
void launch(HWND win,const wchar_t* path);
void start(HWND win){
 wchar_t path[MAX_PATH];swprintf_s(path,L"Lignin-%d-%dx.stl",int(cfg.spots[3]),exportScale);
 OPENFILENAMEW dialog={sizeof(dialog)};
 dialog.hwndOwner=win;dialog.lpstrFilter=L"Binary STL (*.stl)\0*.stl\0\0";dialog.lpstrFile=path;
 dialog.nMaxFile=MAX_PATH;dialog.lpstrDefExt=L"stl";dialog.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
 if(!GetSaveFileNameW(&dialog))return;
 launch(win,path);
}
void launch(HWND win,const wchar_t* path){
 char name[96];sprintf_s(name,"Local\\Lignin-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
 mapping=CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Job),name);
 if(mapping && GetLastError()!=ERROR_ALREADY_EXISTS)active=(Job*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(Job));
 if(active){
  new(active) Job{};
  if(series.count){
   active->sizePercent=series.sizePercent;active->model=series.model;active->model.spots[3]=float(series.seedAt(series.done));
   if(!series.boards.empty())series.boards[series.done%series.stride()].apply(active->model);
   active->radius=series.radius;active->scale=series.scale;active->target=series.target;
   active->protectExisting=true;
  }else{
   active->sizePercent=stlPercent;active->model=cfg;active->radius=fillRadius;active->scale=exportScale;active->target=targetFaces;
  }
  wcscpy_s(active->path,path);
  wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
  std::wstring cmd=L"\""+std::wstring(exe)+L"\" --worker "+std::wstring(name,name+strlen(name));
  STARTUPINFOW startup={sizeof(startup)};PROCESS_INFORMATION pi={};
  if(CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,BELOW_NORMAL_PRIORITY_CLASS,nullptr,nullptr,&startup,&pi)){
   process=pi.hProcess;CloseHandle(pi.hThread);if(win)SetTimer(win,1,300,nullptr);return;
  }
 }
 release();if(win)MessageBoxA(win,"Cannot start export process.","Lignin",MB_ICONERROR);
}
// Called only after the current process has exited. A cancellation at
// the file boundary must stop the queue even if the last rename succeeded.
std::wstring advance(HWND win){
 bool ok=active->progress==100,cancelled=active->cancel!=0;
 if(ok)++series.done;
 std::string err=active->error;
 release();
 if(ok && !cancelled && series.done<series.total()){
  auto next=series.path(series.done);
  launch(win,next.c_str());
  if(active)return {};
  err="Cannot start the next export worker.";
 }
 bool complete=series.done==series.total();
 std::wstring msg=complete?L"Batch complete. ":cancelled?L"Batch cancelled. ":L"Batch stopped. ";
 msg+=std::to_wstring(series.done)+L" of "+std::to_wstring(series.total())+L" files saved in\n"+series.folder;
 if(!complete && !cancelled){
  msg+=L"\n\nSeed "+std::to_wstring(series.seedAt(series.done))+L" failed for "+series.filename(series.done)+L". ";
  msg+=err.empty()?L"The worker stopped unexpectedly.":std::wstring(err.begin(),err.end());
 }
 series={};
 return msg;
}
void poll(HWND win){
 if(!active)return;
 if(WaitForSingleObject(process,0)==WAIT_OBJECT_0){
  KillTimer(win,1);
  if(series.count){
   auto msg=advance(win);
   if(!msg.empty())MessageBoxW(win,msg.c_str(),L"Batch STL export",MB_OK|MB_ICONINFORMATION);
  }else{
   bool ok=active->progress==100;
   char msg[512];
   if(ok && active->target)sprintf_s(msg,"Saved %u triangles from %u original triangles.",active->faces,active->original);
   else if(ok)sprintf_s(msg,"Saved %u triangles in millimetres.",active->faces);
   else strcpy_s(msg,*active->error?active->error:"The export worker stopped unexpectedly.");
   release();
   MessageBoxA(win,msg,"Lignin STL",ok?MB_ICONINFORMATION:MB_ICONWARNING);
  }
 }
 InvalidateRect(win,nullptr,FALSE);
}
}
