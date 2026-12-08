#pragma once
#include "WeaponGuard.h"
namespace PhysicalGuard {
inline std::atomic<bool> blocking{};inline std::atomic<uint64_t> tick{};inline std::atomic<unsigned long long> frames{},transitions{};
inline ContactMelee::Shape shape;
inline void Publish(bool allowed,const float* head){
 bool active=false;NativeRifle::State s;
 if(allowed&&!ModOptions::Blocked()&&ModOptions::On(ModOptions::Key::Guard)&&MotionProbe::nativeAimEnabled&&!MapPanel::visible&&NativeRifle::Current(s)&&s.kind==WeaponTypes::Kind::Melee){
  MotionProbe::Frame f;{std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
  ContactMelee::Blade blade;ArmIkMath::M h;memcpy(h.v,head,48);const auto& hand=f.rawGripValid[s.handIndex]?f.rawGripWorld[s.handIndex]:f.gripWorld[s.handIndex];
  if(f.gripValid[s.handIndex]&&WeaponGuard::NearHead(h,{hand[3],hand[7],hand[11]},blocking.load())&&ContactMelee::Geometry(s,shape,blade))active=WeaponGuard::Pose(h,{blade.edge.back[0],blade.edge.back[1],blade.edge.back[2]},{blade.edge.tip[0],blade.edge.tip[1],blade.edge.tip[2]},blocking.load());
 }
 if(blocking.exchange(active)!=active)++transitions;tick=GetTickCount64();if(active)++frames;
}
inline bool Active(){const auto now=GetTickCount64(),at=tick.load();return blocking.load()&&at&&now>=at&&now-at<=100;}
inline void Report(){fprintf(logFile,"Positional block active=%u frames=%llu transitions=%llu; native LB from tracked guard posture; physical hand entry=%.0fcm release=%.0fcm\n",Active(),frames.load(),transitions.load(),ModOptions::Get(ModOptions::Key::BlockEnter),ModOptions::Get(ModOptions::Key::BlockExit));}
}
