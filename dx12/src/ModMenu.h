#pragma once
#include "ModConfig.h"
#include "ModCalibration.h"
#include "WeaponGripConfig.h"
#include <vector>
#include <cstring>

namespace ModMenu {
inline constexpr unsigned Width=1440,Height=1040;
enum class Command {Left,Right,Both,Swing,Recenter,PoseCapture,ShaderCapture,ResetLeft,ResetRight,WeaponPrimary,WeaponSupport,WeaponReset,WeaponApplied};
using Apply=bool(*)(ModOptions::Key);using Action=bool(*)(Command);using Diagnostic=std::string(*)();
inline Apply apply{};inline Action action{};inline Diagnostic diagnostic{};
struct Repeat {int held{};uint64_t next{};int Step(int v,uint64_t now){if(!v){held=0;next=0;return 0;}if(v!=held){held=v;next=now+400;return v;}if(now>=next){next=now+180;return v;}return 0;}};
struct GateState {bool open{},release{},chord{};uint64_t generation{};};
inline std::mutex gateMutex,imageMutex;inline GateState gate;
inline std::vector<uint32_t> pixels;inline uint64_t imageRevision{},anchorGeneration{1};
inline std::atomic<bool> visible{};inline std::atomic<uint64_t> panelGeneration{1};
inline int group=-1,selected{},first{};inline bool acceptHeld{true},backHeld{true},wasHotkey{},lastRelease{};inline Repeat vertical,horizontal;inline uint64_t handled{},statusAt{};inline bool lastCalibration{};inline std::string notice,lastStatus;
inline GateState State(){std::lock_guard lock(gateMutex);return gate;}
inline void Open(bool on){std::lock_guard lock(gateMutex);gate.open=on;gate.release=true;++gate.generation;ModOptions::menuBlocked=true;}
inline void Toggle(){std::lock_guard lock(gateMutex);gate.open=!gate.open;gate.release=true;++gate.generation;ModOptions::menuBlocked=true;}
inline void Observe(const ControllerButtons& buttons,bool focused,bool vr,uint64_t now){
 std::lock_guard lock(gateMutex);const bool fresh=focused&&vr&&buttons.sampledMs&&now>=buttons.sampledMs&&now-buttons.sampledMs<=150;
 // B is already a delayed modifier for the native D-pad chord. Holding B
 // before clicking LS prevents an extra native B/sprint action on entry.
 const bool chord=fresh&&buttons.hand[1].active&&buttons.hand[0].active&&buttons.hand[1].secondary&&buttons.hand[0].stickClick;
 if(chord&&!gate.chord){gate.open=!gate.open;gate.release=true;++gate.generation;}gate.chord=chord;
 if(!fresh&&gate.open){gate.open=false;gate.release=true;++gate.generation;}
 // VR-off must return the real gamepad immediately; there is no active XR
 // controller frame from which a neutral release could otherwise arrive.
 if(!vr){gate.release=false;gate.chord=false;}else if(gate.release&&fresh&&ModCalibration::Neutral(buttons))gate.release=false;
 ModOptions::menuBlocked=gate.open||gate.release;
}
struct Row {std::string label,value,help;const ModOptions::Setting* setting{};int command{-1};};
inline std::vector<Row> Rows(){
 using namespace ModOptions;std::vector<Row> rows;
 if(group<0){for(int i=0;i<7;++i)rows.push_back({Groups[i],">","Open this category.",nullptr,100+i});rows.push_back({"Recenter headset and panel","Run","Recenter the tracked view and this panel.",nullptr,int(Command::Recenter)});rows.push_back({"Close settings","Close","Return to the game after releasing the controls.",nullptr,200});return rows;}
 if(group==1){rows.push_back({"Calibrate LEFT hand","Start","Release controls, hold any left-controller button to freeze, reposition, then release that same button to save.",nullptr,int(Command::Left)});rows.push_back({"Calibrate RIGHT hand","Start","Release controls, hold any right-controller button to freeze, reposition, then release that same button to save.",nullptr,int(Command::Right)});rows.push_back({"Calibrate BOTH hands","Start","Freeze and reposition each hand independently. Save by releasing its chosen button.",nullptr,int(Command::Both)});rows.push_back({"Reset LEFT hand offsets","Reset","Restore the left hand's unmodified tracked pose.",nullptr,int(Command::ResetLeft)});rows.push_back({"Reset RIGHT hand offsets","Reset","Restore the right hand's unmodified tracked pose.",nullptr,int(Command::ResetRight)});}
 if(group==3)rows.push_back({"Measure full-damage swing speed","5 seconds","Swing the drawn blade at your comfortable full-damage strength. Contact damage is disabled while measuring.",nullptr,int(Command::Swing)});
 if(group==2){rows.push_back({"Calibrate weapon: primary grip","Start","Freeze the drawn weapon, fit your live primary hand to its grip, release the same button. Saved for this weapon model.",nullptr,int(Command::WeaponPrimary)});rows.push_back({"Calibrate weapon: support grip","Start","Freeze the weapon, fit the other hand to the support grip, release the same button. Hand calibration stays unchanged.",nullptr,int(Command::WeaponSupport)});rows.push_back({"Reset this weapon's grip fits","Reset","Restore authored grip placement for this weapon model; keep hand calibration and other weapons' fits.",nullptr,int(Command::WeaponReset)});}
 for(const auto& row:Catalog)if(row.group==group){const float v=Get(row.key);std::string text;
  if(row.key==Key::BodyMode)text=v>=.5f?"Hidden / IK OFF":"Tracked / IK ON";
  else if(row.low==0&&row.high==1)text=v>=.5f?"ON":"OFF";
  else {char buffer[64];snprintf(buffer,sizeof(buffer),row.step<1?"%.2f":"%.0f",v);text=buffer;}
  rows.push_back({row.label,text,row.help,&row,-1});
 }
 if(group==6){rows.push_back({"Capture tracked weapon poses","Run","Save the existing bounded F4 diagnostic capture.",nullptr,int(Command::PoseCapture)});rows.push_back({"Capture rendering diagnostics","Run","Save the existing bounded F8 shader/render diagnostic capture.",nullptr,int(Command::ShaderCapture)});}
 return rows;
}
inline bool Change(ModOptions::Key key,float value){if(!ModConfig::Save(key,value)){notice="Could not save. The previous setting is retained.";return false;}const bool applied=!apply||apply(key);notice=applied?"Saved and applied.":"Saved. This native feature is unavailable in the current session.";if(key==ModOptions::Key::PanelDistance||key==ModOptions::Key::PanelWidth)++panelGeneration;return true;}
inline void Select(const Row& row,int direction){
 if(row.setting){const auto& s=*row.setting;const float current=ModOptions::Get(s.key);const float value=s.low==0&&s.high==1?(current>=.5f?0.f:1.f):std::round((current+s.step*direction)/s.step)*s.step;Change(s.key,value);if(s.key==ModOptions::Key::Vr&&!ModOptions::On(s.key))Open(false);return;}
 if(row.command>=100&&row.command<107){group=row.command-100;selected=first=0;notice.clear();return;}if(row.command==200){Open(false);return;}
 const auto command=Command(row.command);
 if(command==Command::ResetLeft||command==Command::ResetRight){std::array<float,6> zero{};auto changes=ModCalibration::Changes(command==Command::ResetRight,zero);if(ModConfig::SaveMany(changes)){notice="Hand offsets reset.";if(apply)apply(changes[0].first);}else notice="Could not save. Previous hand offsets retained.";return;}
 if(action&&action(command)){if(command==Command::Left||command==Command::Right||command==Command::Both||command==Command::Swing||command==Command::WeaponPrimary||command==Command::WeaponSupport)Open(false);else notice="Done.";}else notice="Draw a supported weapon with motion controls and tracked arms enabled for grip fitting; use melee for swing measurement.";
}
inline void Paint(const std::vector<Row>& rows,bool calibration){
 HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO bitmap{};bitmap.bmiHeader={sizeof(BITMAPINFOHEADER),LONG(Width),-LONG(Height),1,32,BI_RGB};void* bits{};auto surface=CreateDIBSection(dc,&bitmap,DIB_RGB_COLORS,&bits,nullptr,0);if(!dc||!surface||!bits){if(surface)DeleteObject(surface);if(dc)DeleteDC(dc);return;}
 auto prior=SelectObject(dc,surface);SetBkMode(dc,TRANSPARENT);
 auto fill=[&](RECT r,COLORREF color){auto brush=CreateSolidBrush(color);FillRect(dc,&r,brush);DeleteObject(brush);};
 auto text=[&](const std::string& value,RECT r,int size,COLORREF color,UINT format=DT_LEFT|DT_VCENTER|DT_SINGLELINE){auto font=CreateFontW(-size,0,0,0,size>=40?FW_SEMIBOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto old=SelectObject(dc,font);SetTextColor(dc,color);DrawTextA(dc,value.c_str(),int(value.size()),&r,format|DT_NOPREFIX);SelectObject(dc,old);DeleteObject(font);};
 fill({0,0,LONG(Width),LONG(Height)},RGB(15,21,24));fill({0,0,LONG(Width),10},RGB(225,200,92));text("DYING LIGHT 2 VR",{52,24,1380,85},48,RGB(244,242,230));
 text(calibration?"Calibration":group<0?"Mod settings":ModOptions::Groups[group],{52,92,1380,145},32,RGB(225,207,126));
 if(calibration){text(WeaponCalibration::Active()?WeaponCalibration::Status():ModCalibration::Status(),{65,240,1375,650},39,RGB(235,240,244),DT_LEFT|DT_WORDBREAK);text("Keep the headset on. Calibration cancels if tracking, gameplay or equipment changes.",{65,710,1375,835},29,RGB(185,202,210),DT_LEFT|DT_WORDBREAK);}
 else {
  text("Stick: select / adjust     A: confirm     B: back",{52,151,1380,191},27,RGB(188,200,205));
  first=std::clamp(selected<first?selected:selected>=first+11?selected-10:first,0,std::max(0,int(rows.size())-11));
  for(int i=first;i<std::min(int(rows.size()),first+11);++i){int top=211+(i-first)*53;if(i==selected)fill({38,top,1402,top+51},RGB(65,65,41));text(rows[i].label,{56,top,1020,top+51},30,RGB(235,240,244));text(rows[i].value,{1010,top,1380,top+51},27,i==selected?RGB(249,231,141):RGB(170,186,192),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
  if(!rows.empty()){text(std::to_string(selected+1)+" / "+std::to_string(rows.size()),{55,803,1380,840},25,RGB(145,164,170),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);text(rows[selected].help,{55,844,1380,930},27,RGB(203,215,220),DT_LEFT|DT_WORDBREAK);}
 }
 auto footer=calibration?"Hold B + click left stick, or Ctrl+F7, to cancel and open settings.":State().release?"Release buttons, grips and sticks to navigate.":notice.empty()?"Changes save to DyingLight2VR.ini. World remains live. Hold B + click left stick, or Ctrl+F7, to close.":notice;
 text(footer,{55,946,1380,1018},25,RGB(225,207,126),DT_LEFT|DT_WORDBREAK);auto data=static_cast<uint32_t*>(bits);for(size_t i=0;i<size_t(Width)*Height;++i)data[i]|=0xff000000;
 {std::lock_guard lock(imageMutex);pixels.assign(data,data+size_t(Width)*Height);++imageRevision;}
 SelectObject(dc,prior);DeleteObject(surface);DeleteDC(dc);
}
inline bool Image(std::vector<uint32_t>& out,uint64_t& revision,uint64_t& anchor){if(!visible.load())return false;std::lock_guard lock(imageMutex);if(pixels.empty())return false;if(revision!=imageRevision){out=pixels;revision=imageRevision;}anchor=panelGeneration.load();return true;}
inline int Axis(float value){return std::isfinite(value)&&fabsf(value)>=.6f?(value>0?1:-1):0;}
inline void Tick(const ControllerButtons& buttons,bool focused,bool vr,uint64_t now,bool hotkey){
 if(hotkey&&!wasHotkey)Toggle();wasHotkey=hotkey;Observe(buttons,focused,vr,now);auto state=State();bool redraw=false;
 if(lastRelease!=state.release){lastRelease=state.release;redraw=true;}
 if(state.generation!=handled){handled=state.generation;acceptHeld=backHeld=true;vertical={};horizontal={};group=-1;selected=first=0;notice.clear();++panelGeneration;if(state.open){ModCalibration::Cancel("Calibration cancelled: settings opened.");WeaponCalibration::Cancel("Weapon calibration cancelled: settings opened.");}redraw=true;}
 // Saving runs only here on the worker, never in the native render callback.
 ModCalibration::Save save;while(ModCalibration::TakeSave(save)){std::array<float,6> p;const bool ok=ModCalibration::Parameters(save.pose,p)&&ModConfig::SaveMany(ModCalibration::Changes(save.hand,p));ModCalibration::Complete(save,ok);if(ok&&apply)apply(save.hand?ModOptions::Key::RightX:ModOptions::Key::LeftX);}
 WeaponCalibration::Save gripSave;while(WeaponCalibration::TakeSave(gripSave)){WeaponGripConfig::Save(gripSave);if(WeaponCalibration::AwaitingApply()&&action)action(Command::WeaponApplied);}
 WeaponCalibration::Tick(buttons,focused,vr,now);
 if(ModCalibration::swing&&now>=ModCalibration::swingEnd){const float peak=ModCalibration::swingPeak.load();char status[180];if(peak>=.5f&&Change(ModOptions::Key::FullSpeed,std::clamp(peak*.8f,.5f,8.f)))snprintf(status,sizeof(status),"Saved. Full native damage at %.2f m/s.",ModOptions::Get(ModOptions::Key::FullSpeed));else strcpy_s(status,"No usable blade swing was recorded; previous setting kept.");ModCalibration::FinishSwing(status);}
 ModCalibration::ObserveNeutral(buttons);const bool calibration=(ModCalibration::Active()||WeaponCalibration::Active())&&!state.open;const bool show=state.open||calibration;if(visible.exchange(show)!=show){++panelGeneration;redraw=true;}
 if(!show)return;
 if(calibration){const auto status=WeaponCalibration::Active()?WeaponCalibration::Status():ModCalibration::Status();if(status!=lastStatus){lastStatus=status;redraw=true;}if(redraw)Paint({},true);return;}
 if(state.release){if(redraw)Paint(Rows(),false);return;}
 const bool confirm=buttons.hand[1].active&&buttons.hand[1].primary,back=buttons.hand[1].active&&buttons.hand[1].secondary;const bool accept=confirm&&!acceptHeld,cancel=back&&!backHeld;acceptHeld=confirm;backHeld=back;
 auto rows=Rows();if(rows.empty())return;
 if(cancel){if(group<0)Open(false);else{group=-1;selected=first=0;notice.clear();}redraw=true;}
 else {int x=0,y=0;for(const auto& h:buttons.hand)if(h.active){if(!y)y=-Axis(h.y);if(!x)x=Axis(h.x);}if(y)x=0;if(int step=vertical.Step(y,now)){selected=(selected+step+int(rows.size()))%int(rows.size());redraw=true;}const int step=horizontal.Step(x,now);if(accept||(step&&rows[selected].setting)){Select(rows[selected],step?step:1);redraw=true;}}
 if(group==6&&diagnostic&&now>=statusAt){statusAt=now+1000;auto status=diagnostic();if(status!=lastStatus){lastStatus=status;notice=status;redraw=true;}}
 if(redraw&&State().open)Paint(Rows(),false);
}
}
