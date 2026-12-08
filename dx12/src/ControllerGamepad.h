#pragma once
#include <windows.h>
#include <Xinput.h>
#include <algorithm>
#include <cstring>
#include "ControllerButtons.h"
#include "ModOptions.h"

// Stateful gestures run on native gamepad polls, never on a second XR loop.
class ControllerGamepad {
 bool ready[2]{},grip[2]{},bDown{},bUsed{},stickBlocked{},menuDown{},menuLong{};
 int dpadX{},dpadY{},rightVertical{};bool motionMode{};uint64_t bUntil{},backUntil{},startUntil{},menuAt{};
 static bool Neutral(const ControllerButtons::Hand& h){return !h.primary&&!h.secondary&&!h.stickClick&&!h.menu&&h.trigger<.1f&&h.squeeze<.25f&&h.x*h.x+h.y*h.y<.25f*.25f;}
 static SHORT Axis(float value){return SHORT(std::lround(std::clamp(value,-1.f,1.f)*32767));}
 static BYTE Trigger(float value){return value<.04f?0:BYTE(std::lround(std::clamp(value,0.f,1.f)*255));}
 static int DpadAxis(float value,int previous){if(value>.6f)return 1;if(value<-.6f)return -1;if(previous>0&&value>.35f)return 1;if(previous<0&&value<-.35f)return -1;return 0;}
 static bool Valid(const ControllerButtons::Hand& h){return std::isfinite(h.trigger)&&std::isfinite(h.squeeze)&&std::isfinite(h.x)&&std::isfinite(h.y);}
public:
 void Reset(){*this={};}
 XINPUT_GAMEPAD Update(const ControllerButtons& buttons,bool focused,bool vr,uint64_t now){
  XINPUT_GAMEPAD out{};
  if(!ModOptions::On(ModOptions::Key::Buttons)||!focused||!vr||!buttons.sampledMs||now<buttons.sampledMs||now-buttons.sampledMs>150){Reset();return out;}
  if(motionMode!=buttons.motionMode){Reset();motionMode=buttons.motionMode;}
  ControllerButtons::Hand hand[2];
  for(unsigned h=0;h<2;++h){
   const auto& source=buttons.hand[h];
   if(!source.active||!Valid(source)){ready[h]=false;grip[h]=false;continue;}
   if(!ready[h]){if(!Neutral(source))continue;ready[h]=true;}
   hand[h]=source;
   grip[h]=source.squeeze>(grip[h]?.45f:.55f);
  }
  auto& left=hand[0];auto& right=hand[1];
  if(!ready[1]||!right.secondaryAvailable){bDown=false;bUsed=false;bUntil=0;dpadX=dpadY=0;}
  if(!ready[0]||!left.menuAvailable){menuDown=false;menuLong=false;backUntil=startUntil=0;if(bDown&&!ready[0])bUsed=true;}
  if(left.primary)out.wButtons|=XINPUT_GAMEPAD_X;
  if(left.secondary)out.wButtons|=XINPUT_GAMEPAD_Y;
  if(right.primary)out.wButtons|=XINPUT_GAMEPAD_A;
  if(!motionMode&&grip[0]||motionMode&&buttons.physicalBlock&&(ready[0]||ready[1]))out.wButtons|=XINPUT_GAMEPAD_LEFT_SHOULDER;
  if(!motionMode&&grip[1])out.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;
  out.bLeftTrigger=Trigger(left.trigger);out.bRightTrigger=Trigger(right.trigger);
  out.sThumbRX=Axis(right.x*(motionMode?ModOptions::Get(ModOptions::Key::TurnScale):1.f));
  if(!motionMode){out.sThumbRY=Axis(right.y);}
  else{rightVertical=ready[1]?DpadAxis(right.y,rightVertical):0;if(rightVertical>0)out.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;}
  if(right.stickClick)out.wButtons|=XINPUT_GAMEPAD_RIGHT_THUMB;
  const bool modifier=ready[1]&&right.secondaryAvailable&&right.secondary;
  if(motionMode&&rightVertical<0&&!modifier)out.wButtons|=XINPUT_GAMEPAD_B;
  if(modifier){
   if(!bDown){bUsed=false;bUntil=0;}bDown=true;
   dpadX=DpadAxis(left.x,dpadX);dpadY=DpadAxis(left.y,dpadY);
   if(dpadX||dpadY)bUsed=true;
   if(dpadX>0)out.wButtons|=XINPUT_GAMEPAD_DPAD_RIGHT;if(dpadX<0)out.wButtons|=XINPUT_GAMEPAD_DPAD_LEFT;
   if(dpadY>0)out.wButtons|=XINPUT_GAMEPAD_DPAD_UP;if(dpadY<0)out.wButtons|=XINPUT_GAMEPAD_DPAD_DOWN;
   stickBlocked=true;
  }else{
   if(bDown){if(!bUsed)bUntil=now+80;bDown=false;}dpadX=dpadY=0;
   if(left.x*left.x+left.y*left.y<.25f*.25f)stickBlocked=false;
   if(!stickBlocked){out.sThumbLX=Axis(left.x);out.sThumbLY=Axis(left.y);if(left.stickClick)out.wButtons|=XINPUT_GAMEPAD_LEFT_THUMB;}
   if(now<bUntil)out.wButtons|=XINPUT_GAMEPAD_B;
  }
  if(left.menu&&left.menuAvailable){
   if(!menuDown){menuAt=now;menuLong=false;menuDown=true;}
   if(!menuLong&&now-menuAt>=1000){startUntil=now+80;menuLong=true;}
  }else if(menuDown){
   if(!menuLong){if(now-menuAt>=1000)startUntil=now+80;else backUntil=now+80;}
   menuDown=false;menuLong=false;
  }
  if(now<backUntil)out.wButtons|=XINPUT_GAMEPAD_BACK;
  if(now<startUntil)out.wButtons|=XINPUT_GAMEPAD_START;
  return out;
 }
 static void Merge(XINPUT_GAMEPAD& native,const XINPUT_GAMEPAD& vr){
  native.wButtons|=vr.wButtons;native.bLeftTrigger=std::max(native.bLeftTrigger,vr.bLeftTrigger);native.bRightTrigger=std::max(native.bRightTrigger,vr.bRightTrigger);
  auto stick=[](SHORT& x,SHORT& y,SHORT a,SHORT b){if(int64_t(a)*a+int64_t(b)*b>int64_t(x)*x+int64_t(y)*y){x=a;y=b;}};
  stick(native.sThumbLX,native.sThumbLY,vr.sThumbLX,vr.sThumbLY);stick(native.sThumbRX,native.sThumbRY,vr.sThumbRX,vr.sThumbRY);
 }
};
