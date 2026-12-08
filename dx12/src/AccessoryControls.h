#pragma once
#include "ModOptions.h"
#include "ArmIkMath.h"
#include <cstdint>

// Grip supplies the native ready/hold action. A knife needs one native release
// per trigger press; a grenade needs a release only when the grip is let go.
namespace AccessoryControls {
enum class Mode {Unknown,Shot,Knife,Throwable,Rope};
enum class Release {None,Knife,Throw,Rope};
struct Gesture {
 bool ready{},held{},trigger{},fireReady{},fire{},nativeHold{};
 bool knifeWaiting{};uint64_t knifeAt{};
 uint64_t sample{},serial{},releaseAt{};Release release{};
 void Cancel(){ready=held=trigger=fireReady=fire=nativeHold=knifeWaiting=false;knifeAt=0;release=Release::None;releaseAt=0;sample=0;}
 void Update(bool allowed,uint64_t sequence,uint64_t now,float grip,float value,Mode mode,bool nativeBusy=false){
  if(!allowed||!sequence||!std::isfinite(grip)||!std::isfinite(value)){Cancel();return;}
  if(sequence==sample)return;sample=sequence;
  if(!ready){if(grip<.35f&&value<.15f)ready=true;return;}
  const bool wasHeld=held,wasTrigger=trigger;
  held=grip>(held?.35f:.65f);trigger=value>(trigger?.35f:.55f);
  if(trigger&&!wasHeld)fireReady=false;
  if(!trigger)fireReady=true;
  fire=held&&trigger&&fireReady;
  if(held&&!wasHeld){release=Release::None;releaseAt=0;}
  if(mode==Mode::Knife&&fire&&!wasTrigger&&wasHeld&&!knifeWaiting){release=Release::Knife;releaseAt=now;++serial;knifeWaiting=true;knifeAt=now;}
  if(mode==Mode::Rope&&fire&&!wasTrigger&&wasHeld){release=Release::Rope;releaseAt=now;++serial;}
  if(mode==Mode::Throwable&&wasHeld&&!held){release=Release::Throw;releaseAt=now;++serial;}
  if(knifeWaiting&&!nativeBusy&&!trigger&&now>=knifeAt&&now-knifeAt>=120)knifeWaiting=false;
  nativeHold=held&&(mode==Mode::Rope?fire:mode==Mode::Knife?!trigger&&!knifeWaiting:true);
  if(!held){fire=false;knifeWaiting=false;}
 }
 bool Pending(uint64_t now)const{return release!=Release::None&&releaseAt&&now>=releaseAt&&now-releaseAt<=750;}
};
struct Velocity {
 using V=ArmIkMath::V;V position{},value{};int64_t time{};uint64_t sequence{};bool valid{};
 struct Recent{V value;int64_t time{};};Recent recent[6];unsigned cursor{};
 void Reset(){*this={};}
 void Sample(V p,int64_t xrTime,uint64_t seq){
  using namespace ArmIkMath;if(!Finite(p)||!seq){Reset();return;}if(seq==sequence)return;
  const double dt=time?double(xrTime-time)*1e-9:0;
  if(dt>=.004&&dt<=.10){V next=(p-position)*float(1/dt);float speed=Length(next);if(Finite(next)&&speed<=15){value=valid?value*.35f+next*.65f:next;valid=true;recent[cursor++%6]={next,xrTime};}else{value={};valid=false;for(auto& r:recent)r={};}}
  else{value={};valid=false;for(auto& r:recent)r={};}
  position=p;time=xrTime;sequence=seq;
 }
 V ReleaseVelocity()const{
  using namespace ArmIkMath;if(!valid)return {};V best=value;const float current=Length(value);
  for(const auto& r:recent)if(r.time&&time>=r.time&&time-r.time<=int64_t(ModOptions::Get(ModOptions::Key::ThrowHistory)*1000000.f)&&Length(r.value)>Length(best)&&(current<.25f||Dot(r.value,value)>=0))best=r.value;
  return best;
 }
};
inline ArmIkMath::V ThrowAssist(ArmIkMath::V speed){using namespace ArmIkMath;if(!Finite(speed))return {};speed=speed*ModOptions::Get(ModOptions::Key::ThrowAssist);const float length=Length(speed),cap=ModOptions::Get(ModOptions::Key::ThrowCap);return length>cap?speed*(cap/length):speed;}
// Convert a raw OpenXR LOCAL velocity through the matching controller rotation.
// No world-position difference: head movement and stick walking add no force.
inline bool WorldVelocity(ArmIkMath::V local,const float* quaternion,const ArmIkMath::M& world,ArmIkMath::V& result){
 using namespace ArmIkMath;M rigid;if(!Finite(local)||!Rigid(world,rigid))return false;
 float norm=0;for(unsigned i=0;i<4;++i){if(!std::isfinite(quaternion[i]))return false;norm+=quaternion[i]*quaternion[i];}if(fabsf(norm-1)>.01f)return false;
 const float x=quaternion[0],y=quaternion[1],z=quaternion[2],w=quaternion[3];
 const float r[9]{1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)};
 const float v[3]{local.x,local.y,local.z};float hand[3]{},out[3]{};
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)hand[a]+=r[b*3+a]*v[b];
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)out[a]+=rigid.v[a*4+b]*hand[b];
 result={out[0],out[1],out[2]};const float speed=Length(result);if(!Finite(result)||speed>15)return false;if(speed>12)result=result*(12/speed);return true;
}
}
