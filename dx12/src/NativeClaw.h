#pragma once

// A paired melee WeaponVis owns its separate left-hand WeaponVis at +640.
// Reuse the holder placement and native cache evaluator accepted for the right
// weapon, without moving the player's skeleton or changing native attacks.
namespace NativeClaw {
inline std::mutex mutex;
inline NativeRifle::State state;
inline bool installed{};
inline std::atomic<unsigned long long> placements{},rejected{};
inline bool Frame(MotionProbe::Frame& f){
 if(!installed||!NativeRifle::installed||!MotionProbe::nativeAimEnabled)return false;
 {std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 if(!f.tick||GetTickCount64()-f.tick>100||!f.controllers.focused||!f.gripValid[0]||!NativeRifle::Owner(f))return false;
 const auto child=MotionProbe::SecondaryMelee(f.fpp);if(!child)return false;f.weapon=child;return true;
}
inline void Transform(void* control,const void* matrix){
 NativeRifle::State s;{std::lock_guard guard(mutex);s=state;}
 NativeRifle::inTransform=true;NativeRifle::RestoreHolder(s);MotionProbe::transformOriginal(control,matrix);
 MotionProbe::Frame f;NativeRifle::State next;
 if(Frame(f)&&f.weapon==reinterpret_cast<uintptr_t>(control)-0x10){
  if(s.weapon==f.weapon&&s.model==Read<uintptr_t>(f.weapon+8)){next.fit=s.fit;next.fitSequence=s.fitSequence;next.fitEpoch=s.fitEpoch;next.grip=s.grip;next.gripMesh=s.gripMesh;}
  next.player=f.player;next.fpp=f.fpp;next.weapon=f.weapon;next.model=Read<uintptr_t>(f.weapon+8);
  next.valid=NativeRifle::Copy(matrix,next.native,sizeof(next.native))&&NativeRifle::Bind(f.weapon,next)&&NativeRifle::Place(next,f,NativeRifle::RenderContext());
  if(next.valid)++placements;else ++rejected;
 }
 {std::lock_guard guard(mutex);state=next;}NativeRifle::secondaryWeapon=next.holderApplied?next.weapon:0;NativeRifle::inTransform=false;
}
inline void RefreshFrame(){
 NativeRifle::State s;{std::lock_guard guard(mutex);s=state;}
 MotionProbe::Frame f;const bool eligible=Frame(f);
 const bool same=eligible&&s.bound&&s.weapon==f.weapon&&s.player==f.player&&NativeRifle::ModelIdentity(s);
 NativeRifle::inTransform=true;
 if(!same){if(s.holderApplied){NativeRifle::RestoreHolder(s);if(NativeRifle::prepare)NativeRifle::prepare(s);}s={};}
 if(eligible){
  if(!same){s.player=f.player;s.fpp=f.fpp;s.weapon=f.weapon;s.model=Read<uintptr_t>(f.weapon+8);s.valid=NativeRifle::Bind(f.weapon,s);}else s.valid=true;
  s.valid=s.valid&&NativeRifle::rootMatrix&&NativeRifle::Copy(NativeRifle::rootMatrix(reinterpret_cast<void*>(f.weapon+0x10)),s.native,sizeof(s.native))&&NativeRifle::Place(s,f,true);
  if(s.valid&&NativeRifle::prepare){
   s.valid=NativeRifle::prepare(s);float actual[12],expected[12];
   if(s.valid)s.valid=NativeRifle::Copy(NativeRifle::worldMatrix(reinterpret_cast<void*>(s.weapon),s.holderIndex),actual,sizeof(actual))&&NativeRifle::PlacedPose(s,expected);
   if(s.valid)for(unsigned i=0;i<12;++i)s.valid=s.valid&&std::isfinite(actual[i])&&fabsf(actual[i]-expected[i])<.003f;
  }
  if(s.valid)++placements;
  else {++rejected;if(s.holderApplied){NativeRifle::RestoreHolder(s);if(NativeRifle::prepare)NativeRifle::prepare(s);}s.holderApplied=false;}
 }
 {std::lock_guard guard(mutex);state=s;}NativeRifle::secondaryWeapon=s.holderApplied?s.weapon:0;NativeRifle::inTransform=false;
}
inline void Install(){
 if(!NativeRifle::installed||memcmp(reinterpret_cast<void*>(MotionProbe::gameModule+0xa31cb1),"\x48\x8b\xb6\x40\x06\x00\x00",7)||memcmp(reinterpret_cast<void*>(MotionProbe::gameModule+0xa48d8a),"\x48\x8b\xb9\x40\x06\x00\x00",7))return;
 NativeRifle::secondaryAdapter=&Transform;installed=true;fprintf(logFile,"Paired melee attachment installed: owned secondary WeaponVis, left grip, same native holder/cache path\n");
}
inline void Report(){std::lock_guard guard(mutex);fprintf(logFile,"Paired melee installed=%u active=%u placements=%llu rejected=%llu weapon=%p hand=%u\n",installed,state.valid,placements.load(),rejected.load(),reinterpret_cast<void*>(state.weapon),unsigned(state.handIndex));}
}
