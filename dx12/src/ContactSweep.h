#pragma once
#include "ModOptions.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

// Geometry/contact bookkeeping only. No native calls or game-state writes.
namespace ContactSweep {
struct Edge {float back[3]{},tip[3]{},up[3]{},right[3]{},grip[3]{},forward[3]{};};
struct Motion {float back[3]{},tip[3]{};bool valid{};};
inline float Speed(const Edge& edge,const Motion& previous,const Motion& current,int64_t previousTime,int64_t time,const float* contact){
 if(!previous.valid||!current.valid||time<=previousTime||time-previousTime<1000000||time-previousTime>100000000)return 0;
 float dot=0,length=0;for(unsigned a=0;a<3;++a){const float d=edge.tip[a]-edge.back[a];dot+=(contact[a]-edge.back[a])*d;length+=d*d;}
 if(!std::isfinite(dot)||!std::isfinite(length)||length<.000001f)return 0;
 const float t=fmaxf(0,fminf(1,dot/length));float distance=0;
 for(unsigned a=0;a<3;++a){const float d=(1-t)*(current.back[a]-previous.back[a])+t*(current.tip[a]-previous.tip[a]);distance+=d*d;}
 const float speed=sqrtf(distance)/(float(time-previousTime)*1.e-9f);
 return std::isfinite(speed)&&speed<=20.f?speed:0.f;
}
inline float DamageFraction(float speed){
 const float minimum=fmaxf(.1f,ModOptions::Get(ModOptions::Key::MinDamage)/100.f),touch=ModOptions::Get(ModOptions::Key::TouchSpeed),full=ModOptions::Get(ModOptions::Key::FullSpeed);
 if(!std::isfinite(speed)||speed<0)return minimum;float t=fmaxf(0,fminf(1,(speed-touch)/fmaxf(.1f,full-touch)));return minimum+(1-minimum)*t*t*(3-2*t);
}
struct Quad {float previousBack[3],previousTip[3],back[3],tip[3];unsigned char auxiliary{};unsigned char padding[3]{};};
static_assert(sizeof(Quad)==0x34);
inline bool Valid(const Edge& e){
 float length=0;for(unsigned a=0;a<3;++a){for(float v:{e.back[a],e.tip[a],e.up[a],e.right[a],e.grip[a],e.forward[a]})if(!std::isfinite(v))return false;const auto d=e.tip[a]-e.back[a];length+=d*d;}
 return length>=.000001f&&length<=9;
}
inline bool Build(const Edge& previous,const Edge& current,Quad* quads){
 if(!Valid(previous)||!Valid(current))return false;
 float jump=0;for(unsigned a=0;a<3;++a){const auto d=current.grip[a]-previous.grip[a];jump+=d*d;}if(jump>.5625f)return false;
 quads[0]={};memcpy(quads[0].previousBack,previous.back,12);memcpy(quads[0].previousTip,previous.tip,12);memcpy(quads[0].back,current.back,12);memcpy(quads[0].tip,current.tip,12);
 // Thin current-edge cross sections also represent contact when an enemy
 // moves onto a stationary blade; previous/current edge supplies moving cuts.
 for(unsigned q=1;q<3;++q){quads[q]={};const auto axis=q==1?current.up:current.right;for(unsigned a=0;a<3;++a){const float d=axis[a]*.002f;quads[q].previousBack[a]=current.back[a]-d;quads[q].previousTip[a]=current.tip[a]-d;quads[q].back[a]=current.back[a]+d;quads[q].tip[a]=current.tip[a]+d;}}
 return true;
}
class Ledger {
 struct Entry{uint64_t entity{};int bone{},shape{};uint64_t seen{};bool occupied{};};Entry entries[128]{};
public:
 void Reset(){*this={};}
 bool Touch(uint64_t entity,int bone,int shape,uint64_t now,bool seed=false){
  // Generic native CoMeleeTarget records use the exact (-1,-1) sentinel pair.
  if(!entity||((bone<0||shape<0)&&!(bone==-1&&shape==-1)))return false;Entry* free=nullptr;
  for(auto& e:entries){if(e.occupied&&e.entity==entity&&e.bone==bone&&e.shape==shape){const bool fresh=now>=e.seen&&now-e.seen>uint64_t(ModOptions::Get(ModOptions::Key::WithdrawMs));e.seen=now;return fresh&&!seed;}if(!e.occupied||now>=e.seen&&now-e.seen>2000)free=&e;}
  if(!free)return false;*free={entity,bone,shape,now,true};return !seed;
 }
};
}
