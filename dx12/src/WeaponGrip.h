#pragma once
#include "RiflePose.h"
#include "ModOptions.h"
#include <cstdint>
#include "ArmIkMath.h"
#include "WeaponProfiles.h"

// Asset-space grip points in metres. Animation never changes their dimensions.
namespace WeaponGrip {
using ArmIkMath::M;using ArmIkMath::V;
struct Box {M pose;V half;};
struct Layout {M primary=ArmIkMath::Identity(),support=ArmIkMath::Identity();bool valid{},hasSupport{},lowered{},twoHandedMelee{};unsigned boxes{};Box box[8];float handleMin{},handleMax{};bool hasHandle{};uint64_t assetKey{};bool calibratedPrimary{},calibratedSupport{};};
inline bool AddBox(Layout& layout,const M& pose,V center,V half){
 using namespace ArmIkMath;M unit;
 if(layout.boxes>=8||!Finite(center)||!Finite(half)||half.x<0||half.y<0||half.z<0||Length(half)<.001f||Length(half)>3||!Normalize(pose,unit)||Length(Pos(pose))>3)return false;
 Position(unit,Pos(Compose(pose,[&]{M t=Identity();Position(t,center);return t;}())));
 half={half.x*Length(Column(pose,0)),half.y*Length(Column(pose,1)),half.z*Length(Column(pose,2))};
 if(!Finite(half)||Length(half)>3)return false;layout.box[layout.boxes++]={unit,half};
 // Only the shaft's longitudinal extent is useful for grabbing. A hammer
 // head's broad box must never turn empty space beside the handle into a grip.
 if(layout.hasHandle){const float extent=fabsf(unit.v[4])*half.x+fabsf(unit.v[5])*half.y+fabsf(unit.v[6])*half.z;const float bottom=Pos(unit).y-extent+.025f;if(bottom>=-1.5f&&bottom<0)layout.handleMin=fminf(layout.handleMin,bottom);}
 return true;
}
inline float Distance(const Layout& layout,const M& weapon,V point){
 using namespace ArmIkMath;M check;if(!Finite(point)||!Rigid(weapon,check))return INFINITY;M target=Identity();Position(target,point);const V local=Pos(Compose(InverseRigid(weapon),target));const float support=layout.calibratedSupport?Length(local-Pos(layout.support)):INFINITY;
 // Flat end caps: no invisible grab sphere above/below the handle ends.
 if(!layout.hasHandle||local.y<layout.handleMin-.0005f||local.y>layout.handleMax+.0005f)return support;
 return fminf(support,sqrtf(local.x*local.x+local.z*local.z));
}
inline float Radius(){return std::clamp(ModOptions::Get(ModOptions::Key::FreeRadius)*.01f,.01f,.03f);}
inline M Contact(const Layout& layout,const M& anchor){M contact=anchor;if(layout.hasHandle)ArmIkMath::Position(contact,{0,std::clamp(ArmIkMath::Pos(anchor).y,layout.handleMin,layout.handleMax),0});if(layout.calibratedSupport&&ArmIkMath::Length(ArmIkMath::Pos(anchor)-ArmIkMath::Pos(layout.support))<=Radius())ArmIkMath::Position(contact,ArmIkMath::Pos(layout.support));return contact;}
inline void LimitHandle(Layout& layout,float damageLower){
 if(!layout.hasHandle||!std::isfinite(damageLower))return;
 // Keep authored hand points accessible, but exclude the striking head/blade
 // when its trail starts below the original holder (e.g. Scorpio).
 float authored=ArmIkMath::Pos(layout.primary).y;if(layout.hasSupport)authored=fmaxf(authored,ArmIkMath::Pos(layout.support).y);
 layout.handleMax=fminf(0,fmaxf(authored,damageLower-.03f));
 if(layout.handleMax<layout.handleMin)layout.hasHandle=false;
}
inline Layout Markers(bool twoHanded,const M* left,const M* rear){
 Layout out;out.valid=true;out.twoHandedMelee=twoHanded;out.hasHandle=twoHanded;M l;
 if(twoHanded)for(const auto* marker:{left,rear}){M rigid;if(marker&&ArmIkMath::Normalize(*marker,rigid)&&ArmIkMath::Length(ArmIkMath::Pos(rigid))<=1.25f)out.handleMin=fminf(out.handleMin,ArmIkMath::Pos(rigid).y);}
 if(!left||!ArmIkMath::Normalize(*left,l))return out;
 const float distance=ArmIkMath::Length(ArmIkMath::Pos(l));
 if(distance<.06f||distance>1.25f)return out;
 out.support=l;out.hasSupport=true;
 if(twoHanded){
  M points[]{ArmIkMath::Identity(),l,ArmIkMath::Identity()};unsigned n=2;
  M r;if(rear&&ArmIkMath::Normalize(*rear,r)&&ArmIkMath::Length(ArmIkMath::Pos(r))<=1.25f)points[n++]=r;
  unsigned low=0;for(unsigned i=1;i<n;++i)if(ArmIkMath::Pos(points[i]).y<ArmIkMath::Pos(points[low]).y)low=i;
  if(ArmIkMath::Pos(points[low]).y<-.06f){
   ArmIkMath::Position(out.primary,ArmIkMath::Pos(points[low]));out.lowered=true;
   int upper=-1;for(unsigned i=0;i<n;++i)if(ArmIkMath::Pos(points[i]).y>ArmIkMath::Pos(points[low]).y+.06f&&(upper<0||ArmIkMath::Pos(points[i]).y<ArmIkMath::Pos(points[upper]).y))upper=int(i);
   out.hasSupport=upper>=0;if(out.hasSupport)ArmIkMath::Position(out.support,ArmIkMath::Pos(points[upper]));
  }
 }
 return out;
}
inline bool Pose(const float* hand,const float* native,const float* barrel,WeaponAxes axes,const Layout& layout,float* output){
 float scale;if(!WeaponRigidScale(hand,native,scale)||!MakeWeaponPose(hand,native,barrel,output,axes))return false;
 // Retain native validation, but use full author/reference size for the pose.
 for(unsigned r=0;r<3;++r){for(unsigned c=0;c<3;++c)output[r*4+c]/=scale;for(unsigned c=0;c<3;++c)output[r*4+3]-=output[r*4+c]*layout.primary.v[c*4+3];}
 return true;
}
inline bool SupportPose(const float* holder,const Layout& layout,M& out){
 if(!layout.hasSupport)return false;M h;memcpy(h.v,holder,48);out=ArmIkMath::Compose(h,layout.support);return ArmIkMath::Normalize(out,out);
}
inline bool Steer(float* hand,const float* placed,const Layout& layout,const float* left){
 M h,p,l;memcpy(h.v,hand,48);memcpy(p.v,placed,48);memcpy(l.v,left,48);M check;
 if(!layout.hasSupport||!ArmIkMath::Rigid(h,check)||!ArmIkMath::Rigid(l,check))return false;
 const V origin=ArmIkMath::Pos(h),from=ArmIkMath::Pos(ArmIkMath::Compose(p,layout.support))-origin,to=ArmIkMath::Pos(l)-origin;
 if(ArmIkMath::Length(from)<.06f||ArmIkMath::Length(to)<.06f||ArmIkMath::Length(to)>1.5f)return false;
 // Swing the existing primary rotation: right wrist roll stays authoritative.
 h=ArmIkMath::Swing(h,from,to,origin);memcpy(hand,h.v,48);return true;
}
struct Grab {
 uint64_t sequence{},epoch{};bool held{},armed{};
 void Reset(uint64_t e){*this={};epoch=e;}
 bool Update(uint64_t seq,uint64_t e,bool valid,float squeeze,float distance,float separation){
  if(epoch!=e)Reset(e);
  if(!valid||!std::isfinite(squeeze)||!std::isfinite(distance)||!std::isfinite(separation)){held=armed=false;sequence=seq;return false;}
  if(sequence==seq&&seq)return held;sequence=seq;
  if(squeeze<.35f){held=false;armed=true;}
  else if(squeeze>=.65f&&armed&&distance<=ModOptions::Get(ModOptions::Key::SupportRadius)*.01f){held=true;}
  if(held&&(separation<.06f||separation>1.5f)){held=armed=false;}
  return held;
 }
};
// Rigid, no-snap handoffs. The last holding hand stays latched when both
// squeezes are released; changing ownership never drops a native inventory item.
struct Hold {
 M pose=ArmIkMath::Identity(),local[2];uint64_t sequence{},epoch{},revision{};unsigned owner{1};
 bool valid{},held[2]{},armed[2]{},down[2]{};
 M contact[2];bool contactValid[2]{};
 const M& Point(unsigned hand)const{return contactValid[hand]?contact[hand]:local[hand];}
 bool Update(uint64_t seq,uint64_t e,const Layout& layout,const M& initial,const M* hands,const bool* tracked,const float* squeeze,unsigned first=1){
  using namespace ArmIkMath;
  if(epoch!=e){const auto rev=revision+1;*this={};epoch=e;revision=rev;}
  if(!valid){if(!tracked[first])return false;pose=initial;owner=first;local[first]=Compose(InverseRigid(pose),hands[first]);contact[first]=layout.calibratedPrimary?local[first]:Contact(layout,local[first]);contactValid[first]=layout.hasHandle||layout.calibratedPrimary;held[first]=valid=true;}
  M check;
  for(unsigned h=0;h<2;++h)if(!tracked[h]||!Rigid(hands[h],check)||!std::isfinite(squeeze[h])){if(held[h]){held[h]=false;++revision;}armed[h]=down[h]=false;}
  if(!held[owner]){if(held[owner^1]){owner^=1;++revision;}else{valid=false;return false;}}
  auto solve=[&](){
   pose=Compose(hands[owner],InverseRigid(local[owner]));const unsigned other=owner^1;
   if(held[other]){const V pivot=Pos(hands[owner]),from=Pos(Compose(pose,local[other]))-pivot,to=Pos(hands[other])-pivot;
    if(Length(from)<.06f||Length(to)<.06f||Length(to)>1.5f){held[other]=false;armed[other]=false;++revision;}
    else pose=Swing(pose,from,to,pivot+Rotate(Pos(pose)-pivot,from,to));
   }
  };solve();
  if(sequence!=seq||!seq){
   sequence=seq;
   for(unsigned h=0;h<2;++h)if(tracked[h]){
    if(squeeze[h]<.35f){down[h]=false;armed[h]=true;}
    else if(squeeze[h]>=.65f&&!down[h]){down[h]=true;if(armed[h]&&!held[h]&&Distance(layout,pose,Pos(hands[h]))<=Radius()){local[h]=Compose(InverseRigid(pose),hands[h]);contact[h]=Contact(layout,local[h]);contactValid[h]=true;held[h]=true;if(h==first)owner=h;++revision;}armed[h]=false;}
   }
   if(held[0]&&held[1]){
    if(!down[0]&&!down[1]){held[owner^1]=false;++revision;}
    else if(!down[0]||!down[1]){const unsigned released=down[0]?1:0;held[released]=false;if(owner==released){owner^=1;local[owner]=Compose(InverseRigid(pose),hands[owner]);}++revision;}
   }
   solve();
  }
  if(!Rigid(pose,check)){valid=false;return false;}return true;
 }
};
}
