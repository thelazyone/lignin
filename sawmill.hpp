#pragma once
namespace mill {
constexpr float rad=.01745329252f;
constexpr int ids[]={MILL_X,MILL_Y,MILL_WIDTH,MILL_DEPTH,MILL_ANGLE};
struct XY {float x,y;};
struct Editor {
 Settings model=cfg;
 std::vector<Plank> boards=sawPlan;
 int index=sawIndex;
 void store(){boards[index]=Plank(model);}
 void select(int i){
  index=i;boards[i].apply(model);
  auto menu=GetDlgItem(dlg,MILL_CHOICE);
  SendMessageW(menu,CB_RESETCONTENT,0,0);
  for(int j=0;j<int(boards.size());j++){
   auto label=L"Plank "+std::to_wstring(j+1)+L" of "+std::to_wstring(boards.size());
   SendMessageW(menu,CB_ADDSTRING,0,(LPARAM)label.c_str());
  }
  SendMessageW(menu,CB_SETCURSEL,i,0);
  EnableWindow(GetDlgItem(dlg,MILL_DELETE),boards.size()>1);
  sync();schedule();
 }
 void append(){
  store();boards.emplace_back(model);select(int(boards.size())-1);
 }
 std::vector<unsigned> section=std::vector<unsigned>(N*N);
 HWND dlg=nullptr;
 int drag=0,knot=-1;
 float focus=-1;
 bool syncing=false,valid=false;
 XY anchor={},start={};
 float span()const{return 30*model.spanScale();}
 float angle()const{return model.sawAngle*rad;}
 XY rotate(XY p,float a)const{return {p.x*cosf(a)-p.y*sinf(a),p.x*sinf(a)+p.y*cosf(a)};}
 RECT bounds()const{
  RECT r;GetWindowRect(GetDlgItem(dlg,MILL_SECTION),&r);
  MapWindowPoints(nullptr,dlg,(POINT*)&r,2);return r;
 }
 XY world(POINT p)const{
  auto r=bounds();float s=span()/std::min(r.right-r.left,r.bottom-r.top);
  return {(p.x-.5f*(r.left+r.right))*s,(.5f*(r.bottom+r.top)-p.y)*s};
 }
 void status(const wchar_t* text){SetDlgItemTextW(dlg,MILL_STATUS,text);}
 void slice(){
  // Only render the parent growth field. Moving the section costs one
  // pixel shader pass and never runs the weather simulation.
  Settings saved=cfg;cfg=model;
  cfg.v[0]=cfg.length*GetScrollPos(GetDlgItem(dlg,MILL_HEIGHT),SB_CTL)/1000.f;
  cfg.rotate(90);cfg.pivotX=0;cfg.fit();cfg.outline=cfg.mode=cfg.overlay=0;
  cfg.weather=cfg.enabled=cfg.sawn=0;cfg.inspect=-1;cfg.size=N;
  static Target map;if(!map.tex)map.init(N,N,DXGI_FORMAT_B8G8R8A8_UNORM);
  ctx->PSSetShader(ps.Get(),nullptr,0);map.run(section.data(),4*N);
  wchar_t text[64];swprintf_s(text,L"Height %.1f / %.1f mm",cfg.v[0],cfg.length);
  SetDlgItemTextW(dlg,MILL_SLICE,text);
  cfg=saved;
  InvalidateRect(GetDlgItem(dlg,MILL_SECTION),nullptr,FALSE);
 }
 void draw(DRAWITEMSTRUCT& item){
  bool cross=item.CtlID==MILL_SECTION;
  auto r=item.rcItem;auto dc=item.hDC;
  int w=cross?N:hull::B,h=cross?N:hull::Ht;
  int width=std::min(int(r.right),int(r.bottom)*w/h),height=width*h/w;
  int x=(r.right-width)/2,y=(r.bottom-height)/2;
  FillRect(dc,&r,GetSysColorBrush(COLOR_3DFACE));
  BITMAPINFO b=bitmap();b.bmiHeader.biWidth=w;b.bmiHeader.biHeight=-h;
  SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
  StretchDIBits(dc,x,y,width,height,0,0,w,h,cross?section.data():hull::color,&b,DIB_RGB_COLORS,SRCCOPY);
  if(!cross)return;
  for(int pass=0;pass<int(boards.size());pass++){
  bool active=pass==int(boards.size())-1;
  auto board=active?Plank(model):boards[pass>=index?pass+1:pass];
  POINT corners[4];
  for(int j=0;j<4;j++){
   XY v=rotate({(j==0||j==3?-.5f:.5f)*board.width,(j<2?-.5f:.5f)*board.depth},board.angle*rad);
   corners[j]={lroundf(x+width*(.5f+(v.x+board.x)/span())),lroundf(y+height*(.5f-(v.y+board.y)/span()))};
  }
  int state=SaveDC(dc);IntersectClipRect(dc,x,y,x+width,y+height);
  SelectObject(dc,GetStockObject(NULL_BRUSH));
  for(int i:{4,2}){
   auto pen=CreatePen(PS_SOLID,i,i==4?RGB(255,255,255):active?RGB(0,95,115):RGB(147,92,42));
   auto old=SelectObject(dc,pen);Polygon(dc,corners,4);SelectObject(dc,old);DeleteObject(pen);
  }
  RestoreDC(dc,state);
  }
 }
 void findKnot(bool align){
  int count=int(model.branch[0]);if(!count)return;
  if(!align || knot<0)knot=(knot+1)%count;
  auto root=model.roots[knot],axis=model.limbs[knot];
  float len=hypotf(axis[0],axis[1]),reach=.275f*model.diameter;
  float t=std::clamp((root[2]+axis[2]*reach/len)/model.length,0.f,1.f);
  SetScrollPos(GetDlgItem(dlg,MILL_HEIGHT),SB_CTL,int(roundf(t*1000)),TRUE);
  focus=t*model.length;slice();
  if(align){
   // Put the front plane through the branch axis at the selected height.
   model.sawAngle=atan2f(axis[0],-axis[1])/rad;
   for(int i=0;i<2;i++)model.board[i]=root[i]+axis[i]*(reach-.5f*model.board[3])/len;
   sync();schedule();
  }
 }
 void sync(){
  syncing=true;
  for(int j=0;j<5;j++){
   wchar_t text[48];swprintf_s(text,L"%.2f",j==4?model.sawAngle:model.board[j]);
   SetDlgItemTextW(dlg,ids[j],text);
  }
  syncing=false;
  InvalidateRect(GetDlgItem(dlg,MILL_SECTION),nullptr,FALSE);
 }
 bool read(){
  float v[5];
  for(int j=0;j<5;j++){
   wchar_t text[64]={},*end=nullptr;GetDlgItemTextW(dlg,ids[j],text,64);
   for(auto& c:text)if(c==L',')c=L'.';
   v[j]=wcstof(text,&end);
   if(end==text || *end || !std::isfinite(v[j]) || (j<2?abs(v[j])>60:j==4?abs(v[j])>180:v[j]<.5f||v[j]>120))
    return false;
  }
  std::copy_n(v,4,model.board);model.sawAngle=v[4];return true;
 }
 void schedule(){
  KillTimer(dlg,1);valid=false;
  if(!read()){status(L"Use 0.5 to 120 mm dimensions, offsets within 60 mm and angles from -180 to 180.");return;}
  InvalidateRect(GetDlgItem(dlg,MILL_SECTION),nullptr,FALSE);
  status(L"Updating plank...");SetTimer(dlg,1,300,nullptr);
 }
 bool preview(){
  KillTimer(dlg,1);if(valid)return true;
  if(!read())return false;
  Settings saved=cfg;cfg=model;
  cfg.hullZoom=1;cfg.hullX=cfg.hullY=0;cfg.branch[7]=0;cfg.branch[5]=angle()+.22f;cfg.branch[6]=.24f;
  hull::draw();cfg=saved;
  valid=!hull::triangles.empty();
  InvalidateRect(GetDlgItem(dlg,MILL_STOCK),nullptr,FALSE);
  status(valid?L"Cut runs the full length. Apply to inspect the sawn face and export.":L"No wood left. Move or enlarge the rectangle.");
  return valid;
 }
 void move(XY q){
  auto p=model.board;
  if(drag==1){
   auto v=rotate({q.x-anchor.x,q.y-anchor.y},-angle());
   p[0]=(q.x+anchor.x)*.5f;p[1]=(q.y+anchor.y)*.5f;
   p[2]=std::clamp(abs(v.x),.5f,120.f);p[3]=std::clamp(abs(v.y),.5f,120.f);
  }else{
   p[0]=std::clamp(start.x+q.x-anchor.x,-60.f,60.f);
   p[1]=std::clamp(start.y+q.y-anchor.y,-60.f,60.f);
  }
  valid=false;sync();
 }
};
INT_PTR CALLBACK proc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
 auto e=(Editor*)GetWindowLongPtrW(dlg,DWLP_USER);
 if(msg==WM_INITDIALOG){
  e=(Editor*)lp;e->dlg=dlg;
  SetWindowLongPtrW(dlg,DWLP_USER,lp);
  if(!e->model.sawn){
   auto p=e->model.board;p[0]=p[1]=0;p[2]=cfg.diameter*.78f;p[3]=cfg.diameter*.25f;
   e->model.sawAngle=0;
  }
  e->model.sawn=1;
  for(int id:{MILL_KNOT,MILL_ALIGN})EnableWindow(GetDlgItem(dlg,id),cfg.branch[0]>0);
  auto slider=GetDlgItem(dlg,MILL_HEIGHT);
  SetScrollRange(slider,SB_CTL,0,1000,FALSE);SetScrollPos(slider,SB_CTL,1000,TRUE);
  if(e->boards.empty())e->boards.emplace_back(e->model);
  e->select(e->index);e->slice();return TRUE;
 }
 if(!e)return FALSE;
 switch(msg){
 case WM_DRAWITEM:e->draw(*(DRAWITEMSTRUCT*)lp);return TRUE;
 case WM_TIMER:if(wp==1)e->preview();return TRUE;
 case WM_HSCROLL:{
  auto slider=(HWND)lp;int n=GetScrollPos(slider,SB_CTL);
  switch(LOWORD(wp)){
   case SB_THUMBTRACK:case SB_THUMBPOSITION:n=HIWORD(wp);break;
   case SB_LINELEFT:n-=5;break;case SB_LINERIGHT:n+=5;break;
   case SB_PAGELEFT:n-=100;break;case SB_PAGERIGHT:n+=100;break;
   default:return TRUE;
  }
  e->focus=std::clamp(n,0,1000)*cfg.length/1000.f;
  SetScrollPos(slider,SB_CTL,std::clamp(n,0,1000),TRUE);e->slice();return TRUE;
 }
 case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:{
  POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};auto bounds=e->bounds();
  if(!PtInRect(&bounds,p))return FALSE;
  if(msg==WM_LBUTTONDOWN && (wp&MK_CONTROL))e->append();
  KillTimer(dlg,1);e->anchor=e->world(p);e->start={e->model.board[0],e->model.board[1]};
  e->drag=msg==WM_LBUTTONDOWN?1:2;SetCapture(dlg);return TRUE;
 }
 case WM_MOUSEMOVE:case WM_LBUTTONUP:case WM_RBUTTONUP:
  if(!e->drag)return FALSE;
  e->move(e->world({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}));
  if(msg!=WM_MOUSEMOVE){e->drag=0;ReleaseCapture();e->schedule();}
  return TRUE;
 case WM_CAPTURECHANGED:if(e->drag){e->drag=0;e->schedule();}return TRUE;
 case WM_CLOSE:EndDialog(dlg,IDCANCEL);return TRUE;
 case WM_COMMAND:
  if(e->syncing)return TRUE;
  if(HIWORD(wp)==EN_CHANGE){e->schedule();return TRUE;}
  switch(LOWORD(wp)){
  case MILL_CHOICE:
   if(HIWORD(wp)==CBN_SELCHANGE){
    int i=int(SendDlgItemMessageW(dlg,MILL_CHOICE,CB_GETCURSEL,0,0));
    if(i>=0){e->store();e->select(i);}
   }
   return TRUE;
  case MILL_ADD:e->append();return TRUE;
  case MILL_DELETE:
   if(e->boards.size()>1){
    e->boards.erase(e->boards.begin()+e->index);
    e->select(std::min(e->index,int(e->boards.size())-1));
   }
   return TRUE;
  case MILL_EXPORT:{
   if(!e->preview() || output::active)return TRUE;
   e->store();Settings parent=cfg;cfg=e->model;
   cfg.branch[5]=e->angle()+.22f;
   output::batch(dlg,e->boards);cfg=parent;
   e->valid=false;e->preview();return TRUE;
  }
  case MILL_KNOT:case MILL_ALIGN:e->findKnot(LOWORD(wp)==MILL_ALIGN);return TRUE;
  case MILL_CENTER:e->model.board[0]=e->model.board[1]=0;break;
  case MILL_LIVE:e->model.board[2]=2*e->span();break;
  case MILL_REMOVE:case IDCANCEL:EndDialog(dlg,LOWORD(wp));return TRUE;
  case IDOK:if(e->preview())EndDialog(dlg,IDOK);return TRUE;
  default:return FALSE;
  }
  e->sync();e->schedule();return TRUE;
 }
 return FALSE;
}
void open(HWND win){
 updateCuts();
 Editor e;
 auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(MILL_DIALOG),win,proc,(LPARAM)&e);
 if(result==-1)MessageBoxW(win,L"Could not open Sawmill.",L"Lignin",MB_ICONERROR);
 if(result==MILL_REMOVE)cfg.sawn=0;
 if(result==IDOK){
  e.store();sawPlan=e.boards;sawIndex=e.index;
  cfg=e.model;cfg.detail=15;cfg.display=0;cfg.fit();cfg.v[0]=e.focus<0?.5f*cfg.length:e.focus;
  cfg.hullX=cfg.hullY=0;cfg.hullZoom=1;cfg.branch[5]=e.angle()+.22f;cfg.branch[6]=.24f;panel=2;
 }
}
}
