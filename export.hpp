#pragma once
// The worker owns a separate D3D context and a snapshot of the editor settings.
namespace output {
struct Job {
 Settings model;
 float radius;
 int scale;
 wchar_t path[MAX_PATH];
 volatile LONG progress,cancel;
 unsigned faces;
 char error[256];
};
HANDLE mapping=nullptr,process=nullptr;
Job* active=nullptr;
struct Estimate { double samples,seconds,mb,ram; };
Estimate estimate(int k,float radius){
 double s=72.*k,z=160.*k+4,n=s*s*z;
 double ratio=n/std::max<size_t>(1,hull::field.size());
 // Count-based first approximation, scaled separately for caps and walls.
 double triangles=0;
 for(size_t i=0;i<hull::triangles.size();i+=3){
  auto normal=hull::triangles[i].n;
  double nz=abs(normal.z)/sqrt(1e-16+normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
  triangles+=k*k/cfg.quality*(1-nz+nz/cfg.quality);
 }
 double ram=210+4*s*s*70/1e6;
 if(radius>0){
  double pad=2*(ceil(radius*k/(.625*cfg.transverse))+2);
  double extra=2*(ceil(radius*k/(.00625*cfg.length))+2);
  ram+=4*(n+(s+pad)*(s+pad)*(z+extra))/1e6;
 }
 return {n,1+ratio*hull::gridSeconds+n*(radius>0?2.0e-7:1.2e-8)+triangles*1e-7,triangles*50/1e6,ram};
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
  V record[]={n*(1/length),a,b,c};
  static_assert(sizeof(record)==48);
  unsigned short tag=0;
  writeBytes(file,record,48);writeBytes(file,&tag,2);
  job.faces++;
 }
}
void generate(FILE* file,Job& job){
 using namespace hull;
 checkJob(job,1);
 updateCuts();
 cfg.inspect=3;
 S=72*job.scale;A=S*S;
 int total=160*job.scale+4;
 grid.init(8*S,2*S,DXGI_FORMAT_R32_FLOAT);
 std::vector<float> tile(16*A);
 bool fill=job.radius>0;
 Z=fill?total:19;
 field.resize(size_t(A)*Z);
 // Keep the previous three planes for gradients and shared boundary cells.
 for(int first=0;first<total;first+=16){
  int layers=std::min(16,total-first);
  checkJob(job,2+(fill?45:96)*first/total);
  cfg.firstSlice=float(first);
  grid.run(tile.data(),8*S*4);
  int offset=fill?first:first?3:0;
  for(int j=0;j<layers;j++)for(int y=0;y<S;y++){
   float* src=tile.data()+((j/8*S+y)*8+j%8)*S;
   float* line=field.data()+(offset+j)*A+y*S;
   memcpy(line,src,S*sizeof(float));
   if(line[1]<0 || line[S-2]<0 || ((y==1||y==S-2)&&*std::min_element(line,line+S)<0))
    throw std::runtime_error("Wood reaches the grid boundary. Shorten branch cuts or reduce branch size.");
  }
  if(!fill){
   baseLayer=first-offset;
   Z=offset+layers;
   extract();emit(file,job);
   if(first+layers<total)memmove(field.data(),field.data()+(Z-3)*A,3*A*sizeof(float));
  }
 }
 if(fill){
  checkJob(job,48);
  fillConcavities(job.radius);
  for(int first=1;first<total-2;first+=16){
   checkJob(job,77+21*first/total);
   extract(first,std::min(first+16,total-2));emit(file,job);
  }
 }
 if(!job.faces)throw std::runtime_error("Empty export.");
 checkJob(job,99);
}
void run(Job& job){
 std::wstring temp=std::wstring(job.path)+L"."+std::to_wstring(GetCurrentProcessId())+L".partial";
 FILE* file=nullptr;
 bool created=false;
 try{
  cfg=job.model;cfg.quality=cfg.axialScale=float(job.scale);
  cfg.atlasSize=job.scale>=5?768.f:384.f;
  init();
  if(_wfopen_s(&file,temp.c_str(),L"wbx"))throw std::runtime_error("Could not create temporary file beside the requested STL.");
  created=true;
  char header[84]="Heartwood | millimetres";
  writeBytes(file,header,sizeof(header));
  generate(file,job);
  if(_fseeki64(file,80,SEEK_SET))throw std::runtime_error("Cannot finish STL header.");
  writeBytes(file,&job.faces,4);
  int error=fclose(file);file=nullptr;
  if(error || !MoveFileExW(temp.c_str(),job.path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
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
 wchar_t path[MAX_PATH];swprintf_s(path,L"Heartwood-%d-%dx.stl",int(cfg.spots[3]),exportScale);
 OPENFILENAMEW dialog={sizeof(dialog)};
 dialog.hwndOwner=win;dialog.lpstrFilter=L"Binary STL (*.stl)\0*.stl\0\0";dialog.lpstrFile=path;
 dialog.nMaxFile=MAX_PATH;dialog.lpstrDefExt=L"stl";dialog.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
 if(!GetSaveFileNameW(&dialog))return;
 launch(win,path);
}
void launch(HWND win,const wchar_t* path){
 char name[96];sprintf_s(name,"Local\\Heartwood-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
 mapping=CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Job),name);
 if(mapping && GetLastError()!=ERROR_ALREADY_EXISTS)active=(Job*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(Job));
 if(active){
  new(active) Job{};active->model=cfg;active->radius=fillRadius;active->scale=exportScale;wcscpy_s(active->path,path);
  wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
  std::wstring cmd=L"\""+std::wstring(exe)+L"\" --worker "+std::wstring(name,name+strlen(name));
  STARTUPINFOW startup={sizeof(startup)};PROCESS_INFORMATION pi={};
  if(CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,BELOW_NORMAL_PRIORITY_CLASS,nullptr,nullptr,&startup,&pi)){
   process=pi.hProcess;CloseHandle(pi.hThread);if(win)SetTimer(win,1,300,nullptr);return;
  }
 }
 release();if(win)MessageBoxA(win,"Cannot start export process.","Heartwood",MB_ICONERROR);
}
void poll(HWND win){
 if(!active)return;
 if(WaitForSingleObject(process,0)==WAIT_OBJECT_0){
  KillTimer(win,1);
  bool ok=active->progress==100;
  char msg[512];
  if(ok)sprintf_s(msg,"Saved %u triangles in millimetres.",active->faces);
  else strcpy_s(msg,*active->error?active->error:"The export worker stopped unexpectedly.");
  release();
  MessageBoxA(win,msg,"Heartwood STL",ok?MB_ICONINFORMATION:MB_ICONWARNING);
 }
 InvalidateRect(win,nullptr,FALSE);
}
}

