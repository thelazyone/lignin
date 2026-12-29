#pragma once
#include "maker_view.hpp"
#include <commctrl.h>
#include <shellapi.h>
#include <future>
namespace maker {
using Str=std::wstring;
enum {Open=1,Add,Preset,Fit,Export,Seed,Roll,Apply,Scale,Reset,Status,Pick,Progress,ScaleLabel,Link=100,Slider=200,Value=300};
constexpr int cw=1174,ch=672,left=870,top=74;
constexpr int minimum[]={50,0,0,0,0,40,100,0},maximum[]={100,120,200,45,24,600,1600,100};
const wchar_t* labels[]={L"Coverage",L"Peel passes",L"Ring erosion",L"Fibre wear",L"Cuts",L"Cut depth",L"Cut length",L"Size variation"};
Str valueText(int i,int v){
 if(i==Coverage||i==Spread)return std::to_wstring(v)+L"%";
 if(i==Peels||i==Cuts)return std::to_wstring(v);
 wchar_t s[32];swprintf_s(s,L"%.2f mm",v*.01);return s;
}
struct App {
 HWND win{};
 HFONT font{};
 std::vector<Part> parts;
 Camera cam;
 View views[2];
 Settings base=cfg;
 Values global=defaults(base);
 int selected=-1,percent=15;
 int drag=0,moved=0,px=0,py=0;
 bool repaint=true;
 std::mt19937 rng{std::random_device{}()};
 std::future<Soup> pending;
 int index=-1;
 std::vector<Soup> final;
 Path output;
 std::vector<Path> inputs;
 ULONGLONG resume=0;
 bool exporting()const{return !output.empty();}
 HWND item(int id){return GetDlgItem(win,id);}
 void say(Str msg){SetWindowTextW(item(Status),msg.c_str());}
 void redraw(){repaint=true;InvalidateRect(win,nullptr,FALSE);}
 void control(const wchar_t* type,const wchar_t* text,int id,int x,int y,int w,int h,DWORD style=0){
  HWND c=CreateWindowExW(0,type,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,win,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
  SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);
 }
 void button(const wchar_t* text,int id,int x,int y,int w){
  control(L"BUTTON",text,id,x,y,w,30,WS_TABSTOP|BS_PUSHBUTTON);
 }
 void initUI(HWND handle){
  win=handle;
  font=CreateFontW(-16,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  button(L"Open STL...",Open,12,10,106);button(L"Add STL...",Add,124,10,94);
  button(L"Load preset...",Preset,228,10,128);button(L"Fit views",Fit,366,10,100);
  control(L"STATIC",L"Input scale",0,497,16,80,22);
  control(TRACKBAR_CLASSW,L"",Scale,579,12,187,27,TBS_NOTICKS|WS_TABSTOP);
  SendMessageW(item(Scale),TBM_SETRANGE,TRUE,MAKELONG(1,100));SendMessageW(item(Scale),TBM_SETPOS,TRUE,percent);
  control(L"STATIC",L"15%",ScaleLabel,778,16,69,22);
  button(L"Export assembly STL...",Export,left,10,288);
  control(L"STATIC",L"Source",0,12,48,180,22);
  control(L"STATIC",L"Weathered preview",0,438,48,210,22);
  control(L"COMBOBOX",L"",Pick,left,50,288,300,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
  control(L"STATIC",L"Seed",0,left,92,42,24);
  control(L"EDIT",L"",Seed,left+43,89,61,26,ES_NUMBER|WS_BORDER|ES_CENTER|WS_TABSTOP);
  SendMessageW(item(Seed),EM_SETLIMITTEXT,4,0);
  button(L"Set",Apply,left+110,86,54);button(L"Reroll",Roll,left+170,86,118);
  control(L"STATIC",L"Checked settings are shared by all parts.",0,left,130,300,23);
  control(L"STATIC",L"Uncheck to edit only this part.",0,left,151,300,23);
  for(int i=0;i<ParamCount;i++){
   int y=183+54*i;
   control(L"BUTTON",labels[i],Link+i,left,y,176,22,BS_AUTOCHECKBOX|WS_TABSTOP);
   control(L"STATIC",L"",Value+i,left+180,y,104,22,SS_RIGHT);
   control(TRACKBAR_CLASSW,L"",Slider+i,left-4,y+22,298,27,TBS_NOTICKS|WS_TABSTOP);
   SendMessageW(item(Slider+i),TBM_SETRANGE,TRUE,MAKELONG(minimum[i],maximum[i]));
  }
  button(L"Link all settings for this part",Reset,left,625,288);
  control(L"STATIC",L"Open or drop a closed STL to start.",Status,12,637,613,25,SS_ENDELLIPSIS);
  control(PROGRESS_CLASSW,L"",Progress,628,640,226,14,PBS_SMOOTH);
  DragAcceptFiles(win,TRUE);SetTimer(win,1,55,nullptr);sync();
 }
 void sync(){
  bool has=selected>=0;Part* p=has?&parts[selected]:nullptr;
  for(int id:{Roll,Apply,Seed,Pick,Reset,Export})EnableWindow(item(id),has&&!exporting());
  for(int id:{Open,Add,Scale,Preset})EnableWindow(item(id),!exporting());
  SendMessageW(item(Pick),CB_SETCURSEL,selected,0);
  if(p)SetDlgItemInt(win,Seed,p->seed,FALSE);
  auto vals=p?p->values(global):global;
  for(int i=0;i<ParamCount;i++){
   EnableWindow(item(Link+i),has&&!exporting());EnableWindow(item(Slider+i),!exporting());
   CheckDlgButton(win,Link+i,!p||!p->custom[i]?BST_CHECKED:BST_UNCHECKED);
   SendMessageW(item(Slider+i),TBM_SETPOS,TRUE,vals[i]);
   SetWindowTextW(item(Value+i),valueText(i,vals[i]).c_str());
  }
  redraw();
 }
 int randomSeed(){
  int n;
  do n=1000+rng()%9000;while(std::any_of(parts.begin(),parts.end(),[&](auto& p){return p.seed==n;}));
  return n;
 }
 void importFiles(const std::vector<Path>& paths,bool add){
  if(exporting()||paths.empty())return;
  std::vector<Part> loaded;
  for(auto& path:paths)for(auto& mesh:readParts(path)){
   Part p;p.frame=fit(mesh);p.source=std::move(mesh);loaded.push_back(std::move(p));
  }
  if(loaded.size()+(add?parts.size():0)>512)throw std::runtime_error("Limit of 512 pieces per assembly.");
  if(!add){parts.clear();inputs.clear();index=-1;SendMessageW(item(Pick),CB_RESETCONTENT,0,0);}
  inputs.insert(inputs.end(),paths.begin(),paths.end());
  selected=int(parts.size());
  for(auto& p:loaded){
   p.seed=randomSeed();parts.push_back(std::move(p));
   auto s=parts.back().frame.size;
   wchar_t text[100];swprintf_s(text,L"Part %d     %.2f x %.2f x %.2f mm",int(parts.size()),s.z,s.x,s.y);
   SendMessageW(item(Pick),CB_ADDSTRING,0,(LPARAM)text);
  }
  cam.fitAll(parts);sync();say(L"Preparing "+std::to_wstring(parts.size())+L" parts...");
 }
 void dialog(int action){
  wchar_t file[16384]={};OPENFILENAMEW of{sizeof(of)};
  of.hwndOwner=win;of.lpstrFile=file;of.nMaxFile=16384;of.lpstrDefExt=L"stl";
  of.lpstrFilter=L"STL files\0*.stl\0\0";of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
  if(action==Export){
   of.Flags|=OFN_OVERWRITEPROMPT;
   if(!GetSaveFileNameW(&of))return;
   for(auto& path:inputs)if(std::filesystem::exists(file)&&std::filesystem::equivalent(path,file))
    throw std::runtime_error("Choose a different file to preserve your original STL.");
   output=file;final.clear();index=-1;sync();say(L"Preparing high resolution export...");
  }else{
   of.Flags|=OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST;if(!GetOpenFileNameW(&of))return;
   std::vector<Path> list;
   for(auto s=file+wcslen(file)+1;*s;s+=wcslen(s)+1)list.push_back(Path(file)/s);
   if(list.empty())list.emplace_back(file);
   importFiles(list,action==Add);
  }
 }
 void dirty(int param=-1){
  for(auto& p:parts)if(param<0||!p.custom[param])p.dirty=true;
  resume=GetTickCount64()+220;
 }
 void slide(int id){
  if(exporting())return;
  int v=int(SendMessageW(item(id),TBM_GETPOS,0,0));
  if(id==Scale){percent=v;SetWindowTextW(item(ScaleLabel),(std::to_wstring(v)+L"%").c_str());dirty();return;}
  int i=id-Slider;if(i<0||i>=ParamCount)return;
  SetWindowTextW(item(Value+i),valueText(i,v).c_str());
  if(selected>=0&&parts[selected].custom[i]){
   auto& p=parts[selected];p.local[i]=v;p.dirty=true;resume=GetTickCount64()+220;
  }else{global[i]=v;dirty(i);}
 }
 void command(int id,int event){
  if(id==Fit){cam.fitAll(parts);redraw();return;}
  if(exporting())return;
  if(id==Open||id==Add||id==Export){dialog(id);return;}
  if(id==Preset){
   if(pending.valid()){say(L"Wait for the current preview to finish before changing presets.");return;}
   KillTimer(win,1);
   bool loaded=session::choosePreset(win,false);
   SetTimer(win,1,55,nullptr);
   if(loaded){base=cfg;global=defaults(base);dirty();sync();say(L"Preset loaded.");}
   return;
  }
  if(selected<0)return;
  if(id==Pick&&event==CBN_SELCHANGE){selected=int(SendMessageW(item(Pick),CB_GETCURSEL,0,0));sync();return;}
  auto& p=parts[selected];
  if(id==Roll||id==Apply){
   int v=id==Roll?randomSeed():GetDlgItemInt(win,Seed,nullptr,FALSE);
   if(v<1||v>9999){say(L"Enter a seed from 1 to 9999.");return;}
   p.seed=v;p.dirty=true;
  }else if(id==Reset){p.custom={};p.dirty=true;}
  else if(id>=Link&&id<Link+ParamCount){
   int i=id-Link;p.custom[i]=!IsDlgButtonChecked(win,id);
   if(p.custom[i])p.local[i]=global[i];else p.dirty=true;
  }else return;
  sync();
 }
 void tick(){
  if(pending.valid()){
   if(pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
   auto soup=pending.get();
   if(index>=0){
    if(exporting())final.push_back(std::move(soup));
    else if(!parts[index].dirty){parts[index].result=std::move(soup);redraw();}
   }
   index=-1;
   if(exporting()&&final.size()==parts.size()){
    save(output,final);say(L"Saved "+output.filename().wstring());
    output.clear();final.clear();sync();SendMessageW(item(Progress),PBM_SETPOS,100,0);return;
   }
   if(!exporting()&&!parts.empty())say(std::to_wstring(parts.size())+L" parts    Click to select    Drag to orbit    Right-drag to pan    Scroll to zoom");
  }
  if(parts.empty()||GetTickCount64()<resume)return;
  int done=0;
  if(exporting())index=done=int(final.size());
  else{
   index=-1;
   for(int i=0;i<int(parts.size());i++)if(!parts[i].dirty)done++;else if(i==selected||index<0)index=i;
  }
  SendMessageW(item(Progress),PBM_SETPOS,100*done/parts.size(),0);
  if(index<0)return;
  bool full=exporting();
  auto& p=parts[index];if(!full)p.dirty=false;
  say(Str(full?L"Exporting":L"Previewing")+L" part "+std::to_wstring(index+1)+L" of "+std::to_wstring(parts.size())+L"    Seed "+std::to_wstring(p.seed));
  pending=std::async(std::launch::async,[part=Part{p.source,{},p.frame,p.seed},s=base,v=p.values(global),scale=percent,full]{
   return generate(part,s,v,scale,full);
  });
 }
 void paint(HDC dc){
  if(repaint)for(int i=0;i<2;i++)views[i].draw(parts,cam,selected,i!=0);
  repaint=false;
  for(int i=0;i<2;i++)views[i].paint(dc,12+426*i,top);
 }
 LRESULT dispatch(UINT msg,WPARAM wp,LPARAM lp){
  int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
  switch(msg){
   case WM_COMMAND:command(LOWORD(wp),HIWORD(wp));return 0;
   case WM_HSCROLL:if(lp)slide(GetDlgCtrlID((HWND)lp));return 0;
   case WM_TIMER:tick();return 0;
   case WM_DROPFILES:{
    HDROP drop=(HDROP)wp;std::vector<Path> paths;
    for(UINT i=0;i<DragQueryFileW(drop,0xffffffff,nullptr,0);i++){
     wchar_t name[32768];DragQueryFileW(drop,i,name,32768);paths.emplace_back(name);
    }
    DragFinish(drop);importFiles(paths,false);return 0;
   }
   case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);paint(dc);EndPaint(win,&ps);return 0;}
   case WM_MOUSEWHEEL:{
    POINT p{x,y};ScreenToClient(win,&p);if(p.x>=left||p.y<top)return 0;
    float z=std::clamp(cam.zoom*powf(1.16f,GET_WHEEL_DELTA_WPARAM(wp)/120.f),.25f,40.f);
    float k=1-z/cam.zoom;
    cam.panX+=k*((p.x-12)%426-vw*.5f-cam.panX);cam.panY+=k*(p.y-top-vh*.5f-cam.panY);
    cam.zoom=z;redraw();return 0;
   }
   case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
    if(x>=12&&x<854&&y>=top&&y<top+vh){
     drag=msg==WM_LBUTTONDOWN?1:2;px=x;py=y;moved=0;SetCapture(win);
    }return 0;
   case WM_CAPTURECHANGED:drag=0;return 0;
   case WM_MOUSEMOVE:
    if(drag){
     int dx=x-px,dy=y-py;moved+=abs(dx)+abs(dy);px=x;py=y;
     if(drag==1){cam.yaw+=dx*.009f;cam.pitch-=dy*.009f;}
     else{cam.panX+=dx;cam.panY+=dy;}
     redraw();
    }return 0;
   case WM_LBUTTONUP:case WM_RBUTTONUP:
    if(drag==1&&moved<4&&!exporting()&&x>=12&&x<854&&y>=top&&y<top+vh){
     int i=(x-12)/426,u=(x-12)%426;
     if(u<vw&&!views[i].ids.empty()){
      int pick=views[i].ids[(y-top)*vw+u];if(pick>=0){selected=pick;sync();}
     }
    }
    ReleaseCapture();return 0;
   case WM_CLOSE:
    if(exporting()&&MessageBoxW(win,L"Cancel this export and close Maker?",L"Lignin Maker",MB_YESNO)!=IDYES)return 0;
    DestroyWindow(win);return 0;
   case WM_DESTROY:KillTimer(win,1);DeleteObject(font);PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(win,msg,wp,lp);
 }
} app;
LRESULT CALLBACK procedure(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(!app.win)return DefWindowProcW(h,msg,wp,lp);
 try{return app.dispatch(msg,wp,lp);}
 catch(const std::exception& e){
  if(msg==WM_TIMER){
   if(!app.exporting()&&app.index>=0){app.parts[app.index].result.clear();app.redraw();}
   app.output.clear();app.final.clear();app.index=-1;app.sync();app.say(L"Generation failed.");
  }
  MessageBoxA(h,e.what(),"Lignin Maker",MB_ICONWARNING);return 0;
 }
}
int test(){
 std::ofstream log("maker-test.partial");
 try{
  Soup box;
  V z=unit({1,2,3}),x=unit(cross(z,{1,0,0})),y=cross(z,x);
  V a[8];for(int i=0;i<8;i++)a[i]=x*float(i&1)+y*float(i&2)+z*float(i&4);
  for(int j:{0,1,2,1,3,2,0,1,4,0,2,4,3,5,7,3,6,7})box.push_back(a[j]);
  auto axis=fit(box).z;if(fabs(dot(axis,z))<.99999)return 1;
  Settings settings{};
  for(int seed=1000;seed<1040;seed++){
   settings.spots[3]=float(seed);
   Soup footprint={{-2,-1,0},{2,-1,0},{-2,1,0},{2,1,0},{2,-1,0},{-2,1,0}};
   for(int coverage:{50,95,100}){
    auto stock=place(footprint,{4,2,10},coverage,settings);
    int inside=0;
    for(int y=0;y<100;y++)for(int x=0;x<200;x++)
     inside+=len(stock.offset+V{(x-99.5f)*.02f,(y-49.5f)*.02f,0})<=stock.radius;
    if(inside<200*coverage)return 7;
   }
  }
  auto parts=readParts("maker-input.stl");log<<parts.size()<<" parts\n";
  auto base=cfg;auto global=defaults(base);std::vector<Soup> out;
  int i=0;
  for(auto& p:parts){
   Part part;part.source=p;part.frame=fit(p);part.seed=1204+234*i++;
   V d=part.frame.size;log<<d.x<<" "<<d.y<<" "<<d.z<<" axis "<<part.frame.z.z<<std::endl;
   if(fabs(part.frame.z.z)<.999)return 2;
   part.custom[Cuts]=true;part.local[Cuts]=i==1?10:0;
   auto params=part.values(global);
   if(params[Cuts]!=(i==1?10:0)||params[Peels]!=global[Peels])return 3;
   out.push_back(generate(part,base,params,15,true));
   V lo=out.back()[0],hi=lo;
   for(V q:out.back()){lo=low(lo,q);hi=high(hi,q);}
   log<<out.back().size()/3<<" triangles, size "<<hi.x-lo.x<<" "<<hi.y-lo.y<<" "<<hi.z-lo.z<<std::endl;
   if(len((lo+hi)*.5f-part.frame.origin)>.6f)return 4;
  }
  save("maker-test.stl",out);
  return parts.size()==4?0:5;
 }catch(std::exception& e){log<<e.what();return 6;}
}
int checkUI(){
 app.rng.seed(79);app.importFiles({L"maker-input.stl"},false);
 auto drain=[](){
  for(int n=0;n<2000;n++){
   app.tick();if(!app.pending.valid()&&!app.exporting())return true;Sleep(20);
  }
  return false;
 };
 if(!drain())return 10;
 if(GetDlgItemInt(app.win,Seed,nullptr,FALSE)!=app.parts[0].seed ||
    SendMessageW(app.item(Pick),CB_GETCOUNT,0,0)!=app.parts.size())return 15;
 HDC dc=GetDC(app.win);app.paint(dc);ReleaseDC(app.win,dc);
 auto& ids=app.views[1].ids;
 auto pick=std::find(ids.begin(),ids.end(),2)-ids.begin();if(pick>=int(ids.size()))return 11;
 LPARAM pos=MAKELPARAM(438+pick%vw,top+pick/vw);
 SendMessageW(app.win,WM_LBUTTONDOWN,0,pos);SendMessageW(app.win,WM_LBUTTONUP,0,pos);
 if(app.selected!=2)return 12;
 int before=app.parts[2].seed,other=app.parts[0].seed;
 auto first=app.parts[0].result;
 SendMessageW(app.item(Roll),BM_CLICK,0,0);
 SendMessageW(app.item(Link+Cuts),BM_CLICK,0,0);
 SendMessageW(app.item(Slider+Cuts),TBM_SETPOS,TRUE,14);app.slide(Slider+Cuts);
 app.resume=0;
 if(!drain()||app.parts[2].seed==before||app.parts[0].seed!=other||
    app.parts[2].values(app.global)[Cuts]!=14||app.parts[0].values(app.global)[Cuts]!=app.global[Cuts]||
    first.size()!=app.parts[0].result.size()||memcmp(first.data(),app.parts[0].result.data(),first.size()*sizeof(V)))return 13;
 dc=GetDC(app.win);HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,cw,ch);
 auto old=SelectObject(mem,bmp);
 RECT client{0,0,cw,ch};FillRect(mem,&client,GetSysColorBrush(COLOR_BTNFACE));
 for(HWND c=GetWindow(app.win,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
  RECT r;GetWindowRect(c,&r);MapWindowPoints(nullptr,app.win,(POINT*)&r,2);
  int state=SaveDC(mem);SetViewportOrgEx(mem,r.left,r.top,nullptr);
  IntersectClipRect(mem,0,0,r.right-r.left,r.bottom-r.top);
  SendMessageW(c,WM_PRINT,(WPARAM)mem,PRF_CLIENT|PRF_CHILDREN|PRF_NONCLIENT|PRF_ERASEBKGND);
  // Some native controls skip text when printing a hidden window.
  if(c==app.item(Pick)||c==app.item(Seed)){
   wchar_t text[128]={};GetWindowTextW(c,text,128);
   RECT label{4,3,r.right-r.left-(c==app.item(Pick)?22:4),r.bottom-r.top-3};
   FillRect(mem,&label,GetSysColorBrush(COLOR_BTNFACE));SelectObject(mem,app.font);
   SetBkMode(mem,TRANSPARENT);DrawTextW(mem,text,-1,&label,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
  }
  RestoreDC(mem,state);
 }
 app.paint(mem);
 SelectObject(mem,old);
 BITMAPINFO b{};auto& h=b.bmiHeader;h.biSize=sizeof(h);h.biWidth=cw;h.biHeight=ch;h.biPlanes=1;h.biBitCount=32;
 std::vector<unsigned> pic(cw*ch);
 GetDIBits(mem,bmp,0,ch,pic.data(),&b,DIB_RGB_COLORS);
 BITMAPFILEHEADER f{};f.bfType=0x4d42;f.bfOffBits=sizeof(f)+sizeof(h);f.bfSize=f.bfOffBits+cw*ch*4;
 std::ofstream out("maker-ui.bmp",std::ios::binary);
 out.write((char*)&f,sizeof(f));out.write((char*)&h,sizeof(h));out.write((char*)pic.data(),cw*ch*4);
 DeleteObject(bmp);DeleteDC(mem);ReleaseDC(app.win,dc);
 app.output=L"maker-assembly.stl";app.sync();
 if(!drain())return 14;
 if(readParts("maker-assembly.stl").size()!=app.parts.size())return 16;
 return 0;
}
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR args,int){
 using namespace maker;
 bool testing=strstr(args,"--test")!=nullptr;
 try{
  SetProcessDPIAware();
  INITCOMMONCONTROLSEX c{sizeof(c),ICC_BAR_CLASSES|ICC_PROGRESS_CLASS};InitCommonControlsEx(&c);
  initMaker();session::load(session::location(L"lignin.ini"));
  if(!strcmp(args,"--test"))return maker::test();
  app.base=cfg;app.global=defaults(cfg);
  WNDCLASSW wc{};wc.hInstance=h;wc.lpfnWndProc=procedure;wc.lpszClassName=L"LigninMaker";
  wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
  RegisterClassW(&wc);RECT r{0,0,cw,ch};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
  AdjustWindowRect(&r,style,FALSE);
  HWND win=CreateWindowW(wc.lpszClassName,L"Lignin Maker",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,h,nullptr);
  if(!win)return 9;
  app.initUI(win);
  if(testing)return checkUI();
  ShowWindow(win,SW_SHOW);
  int n;auto argv=CommandLineToArgvW(GetCommandLineW(),&n);
  std::vector<Path> paths;for(int i=1;i<n;i++)paths.emplace_back(argv[i]);LocalFree(argv);
  try{app.importFiles(paths,false);}catch(const std::exception& e){MessageBoxA(win,e.what(),"Lignin Maker",MB_ICONWARNING);}
  MSG msg;
  while(GetMessageW(&msg,nullptr,0,0)>0){
   if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN&&GetFocus()==app.item(Seed)){app.command(Apply,0);continue;}
   if(!IsDialogMessageW(win,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  }
  if(app.pending.valid())app.pending.wait();
  return 0;
 }catch(std::exception& e){
  if(testing)std::ofstream("maker-ui.partial")<<e.what();else MessageBoxA(nullptr,e.what(),"Lignin Maker",MB_ICONERROR);
  return 8;
 }
}
