#pragma once
#include <shobjidl.h>
#include "batch_ids.h"
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"uuid.lib")

namespace output {
struct BatchForm {
 Series request;
 Estimate cost;
 std::vector<unsigned> preview;
};
void browseFolder(HWND dlg){
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 ComPtr<IFileOpenDialog> picker;
 HRESULT hr=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker));
 if(SUCCEEDED(hr)){
  picker->SetTitle(L"Choose a folder for the STL files");
  picker->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR);
  hr=picker->Show(dlg);
  ComPtr<IShellItem> item;
  if(SUCCEEDED(hr))hr=picker->GetResult(&item);
  PWSTR folder=nullptr;
  if(SUCCEEDED(hr))hr=item->GetDisplayName(SIGDN_FILESYSPATH,&folder);
  if(folder){SetDlgItemTextW(dlg,BATCH_FOLDER,folder);CoTaskMemFree(folder);}
 }
 picker.Reset();
 if(SUCCEEDED(init))CoUninitialize();
 if(FAILED(hr) && hr!=HRESULT_FROM_WIN32(ERROR_CANCELLED))
  MessageBoxW(dlg,L"Enter the folder path directly.",L"Cannot open folder picker",MB_ICONWARNING);
}
constexpr int levels[]={1,3,5,10,15,20};
constexpr int levelCount=sizeof(levels)/sizeof(levels[0]);
void refreshBatch(HWND dlg,BatchForm& form){
 auto& b=form.request;
 b.first=GetDlgItemInt(dlg,FIRST_SEED,nullptr,FALSE);
 b.count=GetDlgItemInt(dlg,SEED_COUNT,nullptr,FALSE);
 wchar_t folder[MAX_PATH]={},text[256],fill[64]={};
 GetDlgItemTextW(dlg,BATCH_FOLDER,folder,MAX_PATH);b.folder=folder;
 int index=int(SendDlgItemMessageW(dlg,SAMPLE_LEVEL,CB_GETCURSEL,0,0));
 b.sizePercent=float(GetDlgItemInt(dlg,STL_SIZE,nullptr,FALSE));
 BOOL numeric=FALSE;b.target=GetDlgItemInt(dlg,FACE_TARGET,&numeric,FALSE);
 GetDlgItemTextW(dlg,FILL_MM,fill,64);
 for(auto& c:fill)if(c==L',')c=L'.';
 wchar_t* end=nullptr;b.radius=wcstof(fill,&end);
 const wchar_t* error=!b.valid()?L"Choose consecutive seeds between 1 and 100.":
  index<0 || index>=levelCount?L"Select a sampling resolution.":
  b.sizePercent<1 || b.sizePercent>1000?L"Choose an output size from 1 to 1000 percent.":
  end==fill || *end || !std::isfinite(b.radius) || b.radius<0 || b.radius>2.5f?L"Fill must be between 0 and 2.5 mm.":
  !numeric || (b.target && b.target<10000) || b.target>2000000?L"Use 10,000 to 2,000,000 triangles, or 0 for the original mesh.":nullptr;
 EnableWindow(GetDlgItem(dlg,IDOK),!error && !b.folder.empty());
 SetDlgItemTextW(dlg,EXPORT_STATUS,error?error:b.folder.empty()?L"Choose an output folder to enable export.":L"Ready to export. Existing files will be protected.");
 if(error){
  for(int id:{SEED_RANGE,BATCH_TOTAL,BATCH_NAMES})SetDlgItemTextW(dlg,id,L"");
  return;
 }
 b.scale=levels[index];
 form.cost=estimate(b.scale,b.radius,b.target);
 if(!b.boards.empty())swprintf_s(text,L"%d planks x %d = %d STLs",b.stride(),b.count,b.total());
 else if(b.count==1)swprintf_s(text,L"One STL for seed %d",b.first);
 else swprintf_s(text,L"Seeds %d to %d",b.first,b.first+b.count-1);
 SetDlgItemTextW(dlg,SEED_RANGE,text);
 auto names=b.filename(0);
 if(b.total()>1)names+=L"   ...   "+b.filename(b.total()-1);
 SetDlgItemTextW(dlg,BATCH_NAMES,names.c_str());
 int seconds=int(ceil(form.cost.seconds*b.total()));
 swprintf_s(text,L"%.1f MB    ~%d min %02d s    %.1f GB    Wear %.3f mm",form.cost.mb*b.total(),seconds/60,seconds%60,form.cost.ram/1000,wearPitch(b.scale));
 SetDlgItemTextW(dlg,BATCH_TOTAL,text);
}
bool beginSeries(HWND win,const Series& request);
void progress(HWND dlg){
 const wchar_t* stages[]={L"Starting",L"Sampling and meshing",L"Filling",L"Meshing",L"Decimating",L"Writing STL",L"Refining fibres",L"Smoothing"};
 wchar_t line[256];
 swprintf_s(line,L"File %d of %d    Seed %d    %s    %s    %d%% overall",series.done+1,series.total(),
  series.seedAt(series.done),series.boards.empty()?L"":(L"Plank "+std::to_wstring(1+series.done%series.stride())).c_str(),active->cancel?L"Cancelling":stages[std::clamp(int(active->stage),0,7)],percent());
 SetDlgItemTextW(dlg,EXPORT_STATUS,line);
 InvalidateRect(GetDlgItem(dlg,EXPORT_BAR),nullptr,FALSE);
}
INT_PTR CALLBACK batchProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
 auto form=(BatchForm*)GetWindowLongPtrW(dlg,DWLP_USER);
 if(msg==WM_INITDIALOG){
  form=(BatchForm*)lp;
  auto& b=form->request;
  for(int id:{FIRST_SEED,SEED_COUNT})SendDlgItemMessageW(dlg,id,EM_SETLIMITTEXT,3,0);
  SendDlgItemMessageW(dlg,FILL_MM,EM_SETLIMITTEXT,12,0);
  SendDlgItemMessageW(dlg,BATCH_FOLDER,EM_SETLIMITTEXT,MAX_PATH-1,0);
  SetDlgItemInt(dlg,FIRST_SEED,b.first,FALSE);SetDlgItemInt(dlg,SEED_COUNT,b.count,FALSE);
  SetDlgItemTextW(dlg,BATCH_FOLDER,b.folder.c_str());
  SetDlgItemInt(dlg,STL_SIZE,UINT(b.sizePercent),FALSE);
  SetDlgItemInt(dlg,FACE_TARGET,b.target,FALSE);
  wchar_t text[128];
  swprintf_s(text,L"%.2f",b.radius);SetDlgItemTextW(dlg,FILL_MM,text);
  if(!b.boards.empty())SetWindowTextW(dlg,L"Lignin - Export planks");
  swprintf_s(text,L"Current model    Seed %.0f",b.model.spots[3]);SetDlgItemTextW(dlg,MODEL_CAPTION,text);
  for(int i=0;i<levelCount;i++){
   swprintf_s(text,L"%dx",levels[i]);SendDlgItemMessageW(dlg,SAMPLE_LEVEL,CB_ADDSTRING,0,(LPARAM)text);
   if(b.scale==levels[i])SendDlgItemMessageW(dlg,SAMPLE_LEVEL,CB_SETCURSEL,i,0);
  }
  SetWindowLongPtrW(dlg,DWLP_USER,lp);
  refreshBatch(dlg,*form);
  return TRUE;
 }
 if(!form)return FALSE;
 if(msg==WM_DRAWITEM){
  auto& item=*(DRAWITEMSTRUCT*)lp;RECT r=item.rcItem;
  FillRect(item.hDC,&r,GetSysColorBrush(COLOR_3DFACE));
  if(wp==EXPORT_BAR){
   FillRect(item.hDC,&r,GetSysColorBrush(COLOR_3DSHADOW));
   r.right=r.right*percent()/100;FillRect(item.hDC,&r,GetSysColorBrush(COLOR_HIGHLIGHT));
  }else if(wp==MODEL_PREVIEW){
   BITMAPINFO info={};auto& h=info.bmiHeader;h.biSize=sizeof(h);h.biWidth=hull::B;
   h.biHeight=-hull::Ht;h.biPlanes=1;h.biBitCount=32;
   int w=std::min(int(r.right),int(r.bottom)*hull::B/hull::Ht),height=w*hull::Ht/hull::B;
   SetStretchBltMode(item.hDC,HALFTONE);SetBrushOrgEx(item.hDC,0,0,nullptr);
   StretchDIBits(item.hDC,(r.right-w)/2,(r.bottom-height)/2,w,height,0,0,hull::B,hull::Ht,form->preview.empty()?hull::color:form->preview.data(),&info,DIB_RGB_COLORS,SRCCOPY);
  }
  return TRUE;
 }
 if(msg==WM_TIMER && wp==1 && active){
  if(WaitForSingleObject(process,0)==WAIT_OBJECT_0){
   KillTimer(dlg,1);auto result=advance(dlg);
   if(!result.empty()){
    SetDlgItemTextW(dlg,EXPORT_STATUS,result.c_str());
    MessageBoxW(dlg,result.c_str(),L"STL export",MB_OK|MB_ICONINFORMATION);
    EndDialog(dlg,IDOK);return TRUE;
   }
  }
  if(active)progress(dlg);
  return TRUE;
 }
 if(msg==WM_CLOSE){SendMessageW(dlg,WM_COMMAND,IDCANCEL,0);return TRUE;}
 if(msg!=WM_COMMAND)return FALSE;
 if(LOWORD(wp)==IDCANCEL){
  if(active){InterlockedExchange(&active->cancel,1);progress(dlg);}
  else EndDialog(dlg,IDCANCEL);
  return TRUE;
 }
 if(active)return TRUE;
 if(HIWORD(wp)==EN_CHANGE || HIWORD(wp)==CBN_SELCHANGE){refreshBatch(dlg,*form);return TRUE;}
 switch(LOWORD(wp)){
 case COMPACT_MESH:SetDlgItemInt(dlg,FACE_TARGET,60000,FALSE);return TRUE;
 case BATCH_BROWSE:browseFolder(dlg);return TRUE;
 case IDOK:{
  refreshBatch(dlg,*form);
  if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))return TRUE;
  auto& b=form->request;
  if(!beginSeries(dlg,b)){
   auto error=b.validate();
   if(!error.empty())MessageBoxW(dlg,error.c_str(),L"STL export",MB_ICONWARNING);
   return TRUE;
  }
  exportScale=b.scale;fillRadius=b.radius;targetFaces=b.target;stlPercent=b.sizePercent;
  for(int id:{FIRST_SEED,SEED_COUNT,BATCH_FOLDER,BATCH_BROWSE,SAMPLE_LEVEL,FACE_TARGET,STL_SIZE,FILL_MM,COMPACT_MESH,IDOK})
   EnableWindow(GetDlgItem(dlg,id),FALSE);
  SetDlgItemTextW(dlg,IDCANCEL,L"Cancel export");progress(dlg);
  return TRUE;
 }
 }
 return FALSE;
}
bool beginSeries(HWND win,const Series& request){
 if(active || !request.validate().empty())return false;
 series=request;series.done=0;
 auto path=series.path(0);launch(win,path.c_str());
 if(!active)series={};
 return active!=nullptr;
}
void batch(HWND win,const std::vector<Plank>& boards={}){
 BatchForm form;
 auto& b=form.request;
 b.boards=boards;b.sizePercent=stlPercent;b.model=cfg;b.scale=exportScale;b.radius=fillRadius;b.target=targetFaces;
 b.first=int(cfg.spots[3]);b.count=boards.empty()?std::min(5,101-b.first):1;
 // Fit the whole stock without changing the saved editor camera.
 cfg.hullZoom=1;cfg.hullX=cfg.hullY=0;cfg.branch[6]=.32f;cfg.branch[7]=0;
 hull::draw();
 form.preview.assign(hull::color,hull::color+hull::B*hull::Ht);
 cfg=b.model;hull::draw();
 auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(BATCH_DIALOG),win,batchProc,(LPARAM)&form);
 if(result==-1)MessageBoxW(win,L"Cannot open the export dialog.",L"Lignin",MB_ICONERROR);
}
}

