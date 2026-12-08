#pragma once
#include "ModOptions.h"
#include "ArmIkMath.h"
#include "ControllerButtons.h"
#include <string>
#include <cstdio>

namespace ModCalibration {
using ArmIkMath::M;using ArmIkMath::V;
inline constexpr float Radians=.017453292519943295f;
inline M Pose(const std::array<float,6>& p){
 const float x=p[3]*Radians,y=p[4]*Radians,z=p[5]*Radians,cx=cosf(x),sx=sinf(x),cy=cosf(y),sy=sinf(y),cz=cosf(z),sz=sinf(z);
 M m=ArmIkMath::Identity();m.v[0]=cy*cz+sy*sx*sz;m.v[1]=-cy*sz+sy*sx*cz;m.v[2]=sy*cx;
 m.v[4]=cx*sz;m.v[5]=cx*cz;m.v[6]=-sx;m.v[8]=-sy*cz+cy*sx*sz;m.v[9]=sy*sz+cy*sx*cz;m.v[10]=cy*cx;
 ArmIkMath::Position(m,{p[0]*.01f,p[1]*.01f,p[2]*.01f});return m;
}
inline bool Parameters(const M& input,std::array<float,6>& p){
 M m;if(!ArmIkMath::Rigid(input,m)||ArmIkMath::Length(ArmIkMath::Pos(m))>.5f)return false;
 const float pitch=asinf(std::clamp(-m.v[6],-1.f,1.f)),c=cosf(pitch);
 const float yaw=fabsf(c)>.0001f?atan2f(m.v[2],m.v[10]):atan2f(-m.v[8],m.v[0]);
 const float roll=fabsf(c)>.0001f?atan2f(m.v[4],m.v[5]):0;
 p={m.v[3]*100,m.v[7]*100,m.v[11]*100,pitch/Radians,yaw/Radians,roll/Radians};
 return fabsf(p[0])<=30&&fabsf(p[1])<=30&&fabsf(p[2])<=30;
}
inline std::array<ModOptions::Change,6> Changes(unsigned hand,const std::array<float,6>& p){std::array<ModOptions::Change,6> out;const auto first=hand?ModOptions::Key::RightX:ModOptions::Key::LeftX;for(unsigned i=0;i<6;++i)out[i]={ModOptions::Key(size_t(first)+i),p[i]};return out;}
inline ModOptions::Key handKey(unsigned h){return h?ModOptions::Key::RightX:ModOptions::Key::LeftX;}
inline M Profile(unsigned hand,const std::array<float,ModOptions::Count>& values){std::array<float,6> p;const auto first=hand?ModOptions::Key::RightX:ModOptions::Key::LeftX;for(unsigned i=0;i<6;++i)p[i]=values[size_t(first)+i];return Pose(p);}
inline unsigned Buttons(const ControllerButtons::Hand& b){return unsigned(b.primary)|unsigned(b.secondary)<<1|unsigned(b.stickClick)<<2|unsigned(b.menu)<<3|unsigned(b.trigger>=.65f)<<4|unsigned(b.squeeze>=.65f)<<5;}
inline bool Neutral(const ControllerButtons& b){for(const auto& h:b.hand)if(h.active&&(h.primary||h.secondary||h.stickClick||h.menu||h.trigger>.15f||h.squeeze>.15f||fabsf(h.x)>.25f||fabsf(h.y)>.25f))return false;return true;}
enum class Phase {Neutral,Armed,Holding,Saving,Done};
struct Hand {Phase phase{Phase::Neutral};unsigned button{};M grip,aim,result;bool issued{};};
struct Save {unsigned hand{};uint64_t generation{};M pose;};
inline std::mutex mutex;inline Hand hands[2];inline unsigned mask{};inline uint64_t generation{},sequence{},player{},weapon{};inline bool cooldown{};inline std::string notice;
inline std::atomic<bool> swing{};inline std::atomic<uint64_t> swingEnd{};inline std::atomic<float> swingPeak{};
inline bool Active(){return ModOptions::calibrationBusy.load();}
inline void ObserveNeutral(const ControllerButtons& buttons){std::lock_guard lock(mutex);if(cooldown&&!mask&&!swing&&Neutral(buttons)){cooldown=false;ModOptions::calibrationBusy=false;}}
inline void Request(unsigned selected){std::lock_guard lock(mutex);hands[0]={};hands[1]={};mask=selected&3;cooldown=false;player=weapon=sequence=0;++generation;notice="Release the controls, then hold a button on the chosen hand to freeze it.";ModOptions::calibrationBusy=mask!=0;}
inline void Cancel(const char* reason){std::lock_guard lock(mutex);if(!mask&&!swing&&!ModOptions::calibrationBusy)return;mask=0;swing=false;cooldown=true;++generation;notice=reason;ModOptions::calibrationBusy=true;}
inline void RequestSwing(uint64_t now){std::lock_guard lock(mutex);mask=0;cooldown=false;player=weapon=sequence=0;++generation;swingPeak=0;swingEnd=now+5000;swing=true;notice="Swing the drawn blade at your comfortable full-damage speed for five seconds. Damage is disabled while measuring.";ModOptions::calibrationBusy=true;}
inline void ObserveSwing(float speed){if(!swing||!std::isfinite(speed)||speed<0||speed>20)return;auto prior=swingPeak.load();while(speed>prior&&!swingPeak.compare_exchange_weak(prior,speed)){};}
inline void FinishSwing(const char* text){std::lock_guard lock(mutex);swing=false;cooldown=true;notice=text;}
inline std::string Status(){std::lock_guard lock(mutex);std::string text=notice;if(mask)for(unsigned h=0;h<2;++h)if(mask&(1u<<h)){text+=h?"  RIGHT: ":"  LEFT: ";switch(hands[h].phase){case Phase::Neutral:text+="release controls";break;case Phase::Armed:text+="hold any button to freeze";break;case Phase::Holding:text+="reposition, release the SAME button to save";break;case Phase::Saving:text+="saving";break;case Phase::Done:text+="saved";break;}}return text;}
inline void Frame(bool allowed,uintptr_t currentPlayer,uintptr_t currentWeapon,uint64_t sample,const ControllerButtons& buttons,M* grips,M* aims,const bool* valid,M* liveGrips=nullptr){
 const auto values=ModOptions::Snapshot();M raw[2]{grips[0],grips[1]};
 for(unsigned h=0;h<2;++h)if(valid[h]){const auto first=handKey(h);bool changed=false;for(unsigned i=0;i<6;++i)changed=changed||values[size_t(first)+i]!=0;if(!changed)continue;const M desired=ArmIkMath::Compose(raw[h],Profile(h,values));const M delta=ArmIkMath::Compose(desired,ArmIkMath::InverseRigid(raw[h]));grips[h]=desired;aims[h]=ArmIkMath::Compose(delta,aims[h]);}
 // Physical grip anchors use the saved position fit while tracking remains
 // live. The guided preview may freeze the virtual hand below this point.
 if(liveGrips)for(unsigned h=0;h<2;++h)liveGrips[h]=grips[h];
 std::lock_guard lock(mutex);
 if(cooldown){if(Neutral(buttons)){cooldown=false;ModOptions::calibrationBusy=false;}return;}
 if(!mask&&!swing)return;
 bool usable=allowed&&currentPlayer&&sample;
 if(mask)for(unsigned h=0;h<2;++h)if(mask&(1u<<h))usable=usable&&valid[h];
 if(!usable||(player&&(player!=currentPlayer||weapon!=currentWeapon))){mask=0;swing=false;cooldown=true;++generation;notice="Calibration cancelled: tracking, gameplay or equipment changed. Release controls to return.";return;}
 if(!player){player=currentPlayer;weapon=currentWeapon;}
 if(swing)return;
 const bool fresh=sample!=sequence;sequence=sample;
 for(unsigned h=0;h<2;++h)if(mask&(1u<<h)){
  auto& state=hands[h];const unsigned down=Buttons(buttons.hand[h]);
  if(fresh&&state.phase==Phase::Neutral&&Neutral(buttons))state.phase=Phase::Armed;
  else if(fresh&&state.phase==Phase::Armed&&down){state.button=down&(~down+1);state.grip=grips[h];state.aim=aims[h];state.phase=Phase::Holding;}
  else if(fresh&&state.phase==Phase::Holding&&!(down&state.button)){
   state.result=ArmIkMath::Compose(ArmIkMath::InverseRigid(raw[h]),state.grip);std::array<float,6> parameters;
   if(!Parameters(state.result,parameters)){mask=0;cooldown=true;++generation;notice="Calibration cancelled: offset exceeds the30cm axis limit.";return;}state.phase=Phase::Saving;
  }
  if(state.phase==Phase::Holding||state.phase==Phase::Saving){grips[h]=state.grip;aims[h]=state.aim;}
 }
}
inline bool TakeSave(Save& out){std::lock_guard lock(mutex);for(unsigned h=0;h<2;++h)if(mask&(1u<<h)&&hands[h].phase==Phase::Saving&&!hands[h].issued){hands[h].issued=true;out={h,generation,hands[h].result};return true;}return false;}
inline void Complete(const Save& save,bool ok){std::lock_guard lock(mutex);if(save.generation!=generation)return;if(!ok){mask=0;cooldown=true;notice="Could not save calibration. The previous profile is retained.";return;}hands[save.hand].phase=Phase::Done;notice="Calibration saved.";bool done=true;for(unsigned h=0;h<2;++h)if(mask&(1u<<h))done=done&&hands[h].phase==Phase::Done;if(done){mask=0;cooldown=true;}}
}
