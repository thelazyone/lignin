#pragma once
#include <unordered_map>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iomanip>

// Only authored parameters and the view are persistent. Derived GPU buffers,
// branch roots, cut normals and faults are rebuilt from those parameters.
namespace session {
namespace fs=std::filesystem;
fs::path location(const wchar_t* name){
 wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
 return fs::path(exe).parent_path()/name;
}
template<class Visit> void each(Visit visit){
 auto& c=cfg;
 auto param=[&](const char* name,float& v,float min,float max,bool integer=false){
  float t=v;visit(name,t);
  if(std::isfinite(t) && t>=min && t<=max)v=integer?roundf(t):t;
 };
 auto flag=[&](const char* name,float& v){param(name,v,0,1,true);};
 param("length_mm",c.length,30,500);param("diameter_mm",c.diameter,8,40);
 flag("sawn",c.sawn);
 param("board_x_mm",c.board[0],-60,60);param("board_y_mm",c.board[1],-60,60);
 param("board_width_mm",c.board[2],.5f,120);param("board_thickness_mm",c.board[3],.5f,120);
 param("saw_angle",c.sawAngle,-180,180);
 float count=float(sawPlan.size()),selected=float(sawIndex);
 param("plank_count",count,0,10000,true);
 param("plank_selected",selected,0,std::max(0.f,count-1),true);
 sawPlan.resize(size_t(count),Plank(c));sawIndex=std::clamp(int(selected),0,std::max(0,int(count)-1));
 for(size_t i=0;i<sawPlan.size();i++){
  auto& p=sawPlan[i];auto prefix="plank_"+std::to_string(i+1)+"_";
  param((prefix+"x").c_str(),p.x,-60,60);param((prefix+"y").c_str(),p.y,-60,60);
  param((prefix+"width").c_str(),p.width,.5f,120);param((prefix+"depth").c_str(),p.depth,.5f,120);
  param((prefix+"angle").c_str(),p.angle,-180,180);
 }
 param("seed",c.spots[3],1,100,true);
 param("bend",c.v[1],0,2.4f);param("twist",c.v[2],-180,180);
 param("irregularity",c.v[3],0,1);param("soft_gap_mm",c.v[4],.02f,4);
 param("hard_width_mm",c.v[5],.2f,3);param("core_density",c.coreDensity,1,8);
 param("medium_warp",c.warp[0],0,1);param("fine_warp",c.warp[1],0,1);
 param("branches",c.branch[0],0,12,true);param("branch_radius",c.branch[1],1,4.5f);
 param("azimuth",c.branch[2],-180,180);param("elevation",c.branch[3],10,55);
 param("blend",c.branch[4],.5f,5);param("cut_length",c.extension,0,7);
 const char* tr[]={"trim_mode","chop_depth_mm","bite_width","hits","tip_angle","facets","trim_variation","trim_seed"};
 for(int i=0;i<8;i++)param(tr[i],c.trim[i],trimMin[i],trimMax[i],i!=1 && i!=2 && i!=6);
 const char* scars[]={"side_cut_count","side_cut_depth_mm","side_cut_run_mm","side_cut_tilt","side_cut_variation","side_cut_seed"};
 for(int i=0;i<6;i++)param(scars[i],c.scars[i],scarMin[i],scarMax[i],i==0||i==3||i==5);
 param("side_cut_style",c.scars[6],0,2,true);
 float chosen=float(shownCut);param("selected_cut",chosen,0,23,true);shownCut=int(chosen);
 param("miscuts",c.miscuts,0,1);param("misalignment",c.misalignment,0,1);
 param("point_seed",c.pointSeed,1,100,true);param("point_variation",c.pointVariation,0,1);
 float page=editPoint?1.f:0.f;flag("edit_point",page);editPoint=page>0;
 flag("radial_chop",c.radialChop);param("cut_wear",c.cutWear,0,1);flag("erosion",c.enabled);flag("weathering",c.weather);
 const char* wear[]={"end_erosion","ring_resistance","fibre_wear","sheltering"};
 for(int i=0;i<4;i++)param(wear[i],c.wear[i],0,wearMax[i]);
 param("side_wear",c.sideWear,0,5);param("peel_passes",c.passes,0,120,true);
 const char* surface[]={"surface_variation","drift_length","radial_offset"};
 const char* spots[]={"spot_spacing","spot_length","localisation"};
 for(int i=0;i<3;i++){
  param(surface[i],c.surface[i],surfaceMin[i],surfaceMax[i]);
  param(spots[i],c.spots[i],spotMin[i],spotMax[i]);
 }
 param("pit_widening_mm",c.pitRadius,spotMin[3],spotMax[3]);
 const char* damage[]={"pit_variation","pit_depth","propagation","opening","split_angle","fault_count"};
 for(int i=0;i<6;i++)param(damage[i],c.damage[i],damageMin[i],damageMax[i],i>=4);
 flag("splits",c.damage[6]);flag("bottom_split",c.damage[7]);flag("manual",c.manual);
 param("manual_tip",c.tip,0,1);param("strain",c.strain,0,1.6f);
 param("slice_height",c.v[0],0,500);param("rotation",c.angle,-90,90);
 param("pivot_x",c.pivotX,-100,100);param("probe_x",c.x,-100,100);param("probe_y",c.y,-100,100);
 flag("tilt",c.mode);flag("outline",c.outline);flag("grain",c.surface[3]);flag("trace",c.branch[7]);
 param("overlay",c.overlay,0,3,true);param("view",c.detail,0,15,true);param("display",c.display,0,3,true);
 param("detail_zoom",c.detailZoom,1,12);param("pan_x",c.panX,-2,2);param("pan_y",c.panY,-2,2);
 param("hull_zoom",c.hullZoom,1,12);param("hull_x",c.hullX,-2,2);param("hull_y",c.hullY,-2,2);
 param("yaw",c.branch[5],-100000,100000);param("camera_elevation",c.branch[6],-1.56f,1.56f);
 float fine=c.quality==3?1.f:0.f;flag("fine_hull",fine);c.quality=fine?3.f:1.f;
 float tab=float(panel),scale=float(exportScale),target=float(targetFaces);
 param("panel",tab,0,8,true);panel=int(tab);
 param("export_scale",scale,1,20,true);for(int k:output::levels)if(k==scale)exportScale=k;
 param("stl_percent",stlPercent,1,1000,true);
 param("target_triangles",target,0,2000000,true);targetFaces=unsigned(target);
 param("export_fill_radius",fillRadius,0,2.5f);
}
bool save(const fs::path& path){
 auto tmp=path;tmp+=L"."+std::to_wstring(GetCurrentProcessId())+L".partial";
 std::ofstream out(tmp);
 if(!out)return false;
 out<<"# Lignin settings. trim_mode 0 flat, 1 chop, 2 point, 3 both.\n"<<std::setprecision(9);
 each([&](const char* name,float& value){out<<name<<'='<<value<<'\n';});
 out.close();
 if(out && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
 DeleteFileW(tmp.c_str());return false;
}
bool load(const fs::path& path,bool preset=false){
 std::ifstream in(path);if(!in)return false;
 std::unordered_map<std::string,float> entries;
 std::string line;
 while(std::getline(in,line)){
  auto split=line.find('=');
  if(split==std::string::npos || line[0]=='#')continue;
  std::istringstream input(line.substr(split+1));float value;
  if(input>>value)entries[line.substr(0,split)]=value;
 }
 if(preset){
  if(!entries.count("length_mm") || !entries.count("diameter_mm") || !entries.count("seed"))return false;
  sawPlan.clear();sawIndex=0;cfg=Settings{};shownCut=0;editPoint=false;panel=2;fillRadius=0;exportScale=5;stlPercent=10;targetFaces=250000;
 }
 each([&](const char* key,float& value){auto it=entries.find(key);if(it!=entries.end())value=it->second;});
 if(!entries.count("point_seed"))cfg.pointSeed=cfg.trim[7];
 if(!entries.count("point_variation"))cfg.pointVariation=cfg.trim[6];
 if(!entries.count("edit_point"))editPoint=cfg.trim[0]>=2;
 cfg.v[0]=std::min(cfg.v[0],cfg.length);
 if(cfg.detail<15 && cfg.detail>cfg.branch[0]+2)cfg.detail=1;
 cfg.rotate(cfg.angle);return true;
}
bool choosePreset(HWND win,bool writing){
 auto dir=location(L"Presets");std::error_code ec;
 fs::create_directories(dir,ec);
 if(ec){MessageBoxW(win,L"Cannot create the Presets folder beside Lignin.",L"Lignin",MB_ICONERROR);return false;}
 wchar_t file[MAX_PATH]={};
 OPENFILENAMEW dialog={sizeof(dialog)};
 dialog.hwndOwner=win;dialog.lpstrInitialDir=dir.c_str();dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
 dialog.lpstrTitle=writing?L"Save preset as":L"Load preset";
 dialog.lpstrFilter=L"Lignin presets (*.lignin)\0*.lignin\0\0";dialog.lpstrDefExt=L"lignin";
 dialog.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY|(writing?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 if(!(writing?GetSaveFileNameW(&dialog):GetOpenFileNameW(&dialog)))return false;
 bool ok=writing?save(file):load(file,true);
 if(!ok)MessageBoxW(win,writing?L"Could not save this preset.":L"Could not load a Lignin preset from this file.",L"Lignin",MB_ICONERROR);
 return ok;
}
void reset(){
 sawPlan.clear();sawIndex=0;cfg=Settings{};shownCut=0;editPoint=false;panel=2;fillRadius=0;exportScale=5;stlPercent=10;targetFaces=250000;
 load(location(L"defaults.ini"));
}
}
