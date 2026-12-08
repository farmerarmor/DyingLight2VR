#pragma once
#include "AccessoryControls.h"
#include "MeleeProbe.h"
#include "MeleeSource.h"
#include "NativeContact.h"
#include "NativeWorldContact.h"

// An independent left slot. Primary weapon/claw, native inventory, damage and
// animation ownership are retained. Never attach a launched world projectile.
namespace NativeAccessory {
using ArmIkMath::M;using ArmIkMath::V;using Mode=AccessoryControls::Mode;
inline std::atomic<bool> installed{},faulted{};
inline std::mutex inputMutex,poseMutex,observationMutex;
inline std::atomic<uintptr_t> owner{},ownerFpp{};
inline std::atomic<uint64_t> cancelUntil{};
inline std::atomic<unsigned> inputFlags{};
inline std::atomic<unsigned long long> readies{},placements{},shots{},throws{},canceled{},directions{},origins{},fireEvents{},faults{};
inline std::atomic<unsigned long long> knifeAimFixes{},knifeDrains{},selectionMisses{};
inline std::atomic<unsigned long long> primaryReturns{},returnAttempts{},returnFailures{},ropeQueries{},ropePlayerVectors{};
inline std::atomic<unsigned long long> returnReaps{};inline std::atomic<uintptr_t> throwableClassCache{};
inline std::atomic<unsigned long long> ropeRays{},ropeHits{},ropeTargets{},ropeLaunches{},ropeNoTarget{},ropeNativeTargets{},ropeFlightUpdates{},ropeBusyActions{};
inline NativeRifle::State state;
struct Input {uintptr_t player{},fpp{},item{};uint64_t tick{},sample{},releaseSerial{};Mode mode{};bool valid{},held{},fire{};V position{},direction{},velocity{};uintptr_t descriptor{};};
inline Input input,release;inline AccessoryControls::Gesture gesture;inline AccessoryControls::Velocity velocity;
inline uint64_t consumedRelease{},lastGripEpoch{},lastInputItem{};inline Mode lastMode{};
inline uint64_t processedButtons{};inline bool mappedContext{},controlsNeutral{};inline float mappedTrigger{};inline std::atomic<bool> fireSelection{};
inline std::atomic<uintptr_t> managedThrowDescriptor{};
// A virtual LT preparation temporarily replaces the primary native weapon.
// Keep that ownership until its native release has drained or been canceled.
struct ThrowLease {uintptr_t player{},fpp{},controller{},descriptor{};uint64_t releasedAt{},lastTry{};unsigned attempts{};};
inline ThrowLease throwLease;
inline thread_local Input transaction;inline thread_local uintptr_t transactionController{};
inline thread_local Input ropeQuery;inline thread_local uintptr_t ropeQueryController{};
inline MotionProbe::PositionAdapter previousPlayerDirection{},previousPlayerPosition{};
inline thread_local uintptr_t fireController{};inline thread_local bool dispatchedFire{};
using VectorFn=void*(*)(void*,void*);inline VectorFn positionOriginal{},directionOriginal{},ropeDirectionOriginal{},throwOriginOriginal{},throwVelocityOriginal{};
using InputFn=float(*)(void*,unsigned);inline InputFn inputOriginal{};
using VoidFn=void(*)(void*);inline VoidFn throwOriginal{},firePressOriginal{};
using UpdateFn=void(*)(void*,float);inline UpdateFn fireUpdateOriginal{};
inline UpdateFn throwUpdateOriginal{},ropeQueryOriginal{};inline VoidFn restorePrimary{};
using FireSetFn=void(*)(void*,bool,bool,bool);inline FireSetFn fireSetOriginal{};
using ActionFn=void(*)(void*,unsigned,float,bool);inline ActionFn fireAction{},ropeActionOriginal{};
using KnifeAimFn=uintptr_t(*)(void*,void*,void*);inline KnifeAimFn knifeAimOriginal{};
using RopeTargetFn=void(*)(void*);inline RopeTargetFn ropeTargetOriginal{};
using RopeSetFn=void(*)(void*,const V*,const V*,unsigned short,unsigned,uintptr_t,uintptr_t,const V*);inline RopeSetFn ropeSet{};
using RopeLaunchFn=uintptr_t(*)(void*,const V*,const V*,const V*,float,const void*,bool);inline RopeLaunchFn ropeLaunchOriginal{};
using RopeFlightFn=void*(*)(void*,void*,const V*,float,const V*);inline RopeFlightFn ropeFlightOriginal{};
struct RopeShot {Input pose;V point{},normal{0,1,0};uint64_t epoch{};bool hit{};};inline std::mutex ropeMutex;inline RopeShot ropeShot;
inline constexpr uintptr_t FireVtable=0x2927f08,ThrowVtable=0x29372c0,RopeVtable=0x292b6b0,GrapnelVtable=0x2819870;
inline bool Managed(uintptr_t player){MotionProbe::Frame f;f.player=player;f.fpp=ownerFpp.load();return installed&&(ModOptions::On(ModOptions::Key::Accessories)||GetTickCount64()<cancelUntil.load())&&(MotionProbe::nativeAimEnabled||GetTickCount64()<cancelUntil.load())&&player&&player==owner.load()&&NativeRifle::PlayerIdentity(f)&&Read<uintptr_t>(f.fpp+0x40)==player;}
inline bool Fresh(const Input& i){const auto now=GetTickCount64();return installed&&!faulted&&!ModOptions::Blocked()&&ModOptions::On(ModOptions::Key::Accessories)&&MotionProbe::nativeAimEnabled&&!MapPanel::visible&&i.valid&&Managed(i.player)&&i.tick&&now>=i.tick&&now-i.tick<=100;}
inline Input Snapshot(){std::lock_guard lock(inputMutex);return input;}
inline bool OwnsLeft(uintptr_t player){const auto i=Snapshot();return i.player==player&&Fresh(i)&&i.held&&i.mode!=Mode::Unknown;}
inline bool CanFire(uintptr_t player){const auto i=Snapshot();return i.player==player&&Fresh(i)&&i.held&&i.fire;}
inline bool ManagedFire(uintptr_t player){return Managed(player)&&fireSelection.load();}
inline bool Current(NativeRifle::State& out);
inline bool FireAllowed(uintptr_t player){const auto i=Snapshot();NativeRifle::State s;return i.mode==Mode::Shot&&CanFire(player)&&NativeAccessory::Current(s)&&WeaponTypes::Ranged(s.kind);}
inline bool RopeAllowed(uintptr_t player){return Snapshot().mode==Mode::Rope&&CanFire(player);}
inline bool RopeReady(uintptr_t player);
inline bool Gameplay(){const auto global=Read<uintptr_t>(engine+0x19b09c8),manager=Read<uintptr_t>(global);return manager&&reinterpret_cast<uintptr_t>(TlsGetValue(Read<DWORD>(manager+8)))==1;}
inline uintptr_t Module(uintptr_t player,uintptr_t vtable);
inline bool LocalController(uintptr_t c,uintptr_t vtable){const auto player=Read<uintptr_t>(c+8);return c&&Read<uintptr_t>(c)==MotionProbe::gameModule+vtable&&Managed(player)&&Module(player,vtable)==c;}
inline std::mutex moduleMutex;inline uintptr_t moduleOwner{},moduleTable{},moduleCache[3]{};inline unsigned moduleIndex[3]{};
inline uintptr_t Module(uintptr_t player,uintptr_t vtable){
 std::lock_guard lock(moduleMutex);const unsigned slot=vtable==FireVtable?0:vtable==ThrowVtable?1:2;
 const auto packed=Read<uint64_t>(player+0x1c8);const auto count=unsigned(packed>>48);const auto table=uintptr_t(packed&0xffffffffffffull);
 if(!table||!count||count>192||Read<unsigned>(player+0x1d0)!=count||Read<unsigned>(player+0x1d4)<count)return 0;
 if(moduleOwner!=player||moduleTable!=table){moduleOwner=player;moduleTable=table;memset(moduleCache,0,sizeof(moduleCache));}
 const auto cached=moduleCache[slot];if(cached&&moduleIndex[slot]<count&&Read<uintptr_t>(table+moduleIndex[slot]*8)==cached&&Read<uintptr_t>(cached)==MotionProbe::gameModule+vtable&&Read<uintptr_t>(cached+8)==player)return cached;
 uintptr_t list[192];if(!NativeRifle::Copy(reinterpret_cast<void*>(table),list,count*8))return 0;
 for(unsigned i=0;i<count;++i){const auto c=list[i];if(Read<uintptr_t>(c)==MotionProbe::gameModule+vtable&&Read<uintptr_t>(c+8)==player){moduleIndex[slot]=i;return moduleCache[slot]=c;}}moduleCache[slot]=0;return 0;
}
inline bool RopeInUse(uintptr_t c){const int state=Read<int>(c+0xa0);const auto object=Read<uintptr_t>(c+0x1a8);return c&&Read<uintptr_t>(c)==MotionProbe::gameModule+RopeVtable&&Read<unsigned char>(c+0x10)&&state>=2&&state<=32&&Read<uintptr_t>(object)==MotionProbe::gameModule+GrapnelVtable;}
inline bool RopeReady(uintptr_t player){const auto i=Snapshot();if(!Fresh(i)||!i.fire)return false;const bool live=RopeInUse(Module(player,RopeVtable));std::lock_guard lock(ropeMutex);return ropeShot.hit&&ropeShot.pose.player==player&&(ropeShot.pose.releaseSerial==i.releaseSerial||live)&&ropeShot.epoch==NativeRifle::gripEpoch.load();}
inline uintptr_t ThrowItem(uintptr_t c){
 const auto header=Read<uintptr_t>(c+0x168),item=Read<uintptr_t>(c+0x170);
 return header&&Read<unsigned>(header+8)&&Read<uintptr_t>(item)==MotionProbe::gameModule+0x29a1eb0?item:0;
}
inline bool ThrowableClass(uintptr_t vtable){
 const auto g=MotionProbe::gameModule;if(vtable==g+0x272bb08||vtable&&vtable==throwableClassCache.load())return true;
 if(vtable<g||vtable>=g+0x3bc2000)return false;
 const auto base=Read<uintptr_t>(g+0x272bb08-8),col=Read<uintptr_t>(vtable-8);
 if(base<g||col<g||base>=g+0x3bc2000||col>=g+0x3bc2000||Read<unsigned>(col)!=1||Read<unsigned>(col+4)!=0)return false;
 const auto type=Read<unsigned>(base+12),hierarchy=Read<unsigned>(col+16);
 if(!type||!hierarchy||hierarchy>=0x3bc2000)return false;
 const auto count=Read<unsigned>(g+hierarchy+8),array=Read<unsigned>(g+hierarchy+12);
 if(!count||count>32||!array||array+count*4>=0x3bc2000)return false;
 for(unsigned n=0;n<count;++n){const auto descriptor=Read<unsigned>(g+array+n*4);if(descriptor&&descriptor<0x3bc2000&&Read<unsigned>(g+descriptor)==type){throwableClassCache=vtable;return true;}}
 return false;
}
inline Mode Classify(uintptr_t item,uintptr_t visual){
 (void)visual;
 const auto desc=Read<uintptr_t>(item+0x48);
 const auto vtable=Read<uintptr_t>(desc);const unsigned type=(Read<unsigned>(desc+0x84)>>8)&4095;
 if(item&&vtable==MotionProbe::gameModule+0x271f328)return Mode::Shot;
 if(item&&vtable==MotionProbe::gameModule+0x2726210&&type==0x39)return Mode::Rope;
 if(item&&ThrowableClass(vtable)){if(type&&type<0x800)return type==0x2e?Mode::Knife:Mode::Throwable;}
 return Mode::Unknown;
}
struct Choice {uintptr_t item{},descriptor{};Mode mode{};};
inline Choice Selected(uintptr_t player){
 // Native f9c9f0 fallback and d5fad0: selected quick-slot, compact count,
 // 32-byte smart-reference entries. Never classify from a transient throw ref.
 Choice c;
 const auto list=player+0x36b8;const auto compact=Read<unsigned char>(list+0x17);const unsigned count=compact?compact-1:Read<unsigned>(list+0x18),index=Read<unsigned>(player+0x3700);const auto data=Read<uintptr_t>(list+0x10)&0xffffffffffffull;
 if(!data||!count||count>64||index>=count)return c;c.item=Read<uintptr_t>(data+index*32+8);
 if(Read<uintptr_t>(c.item)!=MotionProbe::gameModule+0x29a1eb0)return {};c.descriptor=Read<uintptr_t>(c.item+0x48);c.mode=Classify(c.item,0);return c;
}
inline bool Visual(const MotionProbe::Frame& f,uintptr_t& weapon){
 weapon=Read<uintptr_t>(f.fpp+0x890);
 return weapon&&weapon!=f.weapon&&!NativeRifle::LeftBow(weapon)&&MotionProbe::WeaponType(weapon)&&Read<uintptr_t>(weapon+0x128)==f.fpp+0x5b8&&Read<uintptr_t>(f.fpp+0x5b8)==MotionProbe::gameModule+0x247c438;
}
inline bool Occupied(const MotionProbe::Frame& f){
 if(NativeRifle::LeftBow(f.weapon)||MotionProbe::SecondaryMelee(f.fpp))return true;
 NativeRifle::State s;return NativeRifle::Current(s)&&(s.handIndex==0||s.grab.held||s.hold.valid&&s.hold.held[0]);
}
inline bool Context(MotionProbe::Frame& f){
 {std::lock_guard lock(MotionProbe::mutex);f=MotionProbe::latest;}
 const auto now=GetTickCount64(),at=ControllerMilliseconds();
 return installed&&!faulted&&!ModOptions::Blocked()&&ModOptions::On(ModOptions::Key::Accessories)&&MotionProbe::nativeAimEnabled&&!MapPanel::visible&&f.tick&&now>=f.tick&&now-f.tick<=100&&f.controllers.focused&&f.controllers.sequence&&f.gripValid[0]&&f.valid[0]&&f.controllers.buttons.hand[0].active&&!f.controllers.buttons.hand[0].menu&&f.controllers.buttons.sampledMs&&at>=f.controllers.buttons.sampledMs&&at-f.controllers.buttons.sampledMs<=100&&NativeRifle::PlayerIdentity(f)&&Read<uintptr_t>(f.fpp+0x40)==f.player;
}
inline void UpdateInput(ControllerButtons& buttons,bool focused,bool vr){
 if(!installed)return;std::lock_guard observationGuard(observationMutex);
 {std::lock_guard lock(inputMutex);
 // Serialize worker/native observations and reject older active samples before
 // touching support reservations, gestures or release tokens.
 if(focused&&vr&&buttons.motionMode&&!ModOptions::Blocked()&&buttons.sampledMs&&processedButtons&&buttons.sampledMs<processedButtons){buttons.hand[0].trigger=Fresh(input)&&mappedContext?mappedTrigger:0;if(input.held)buttons.physicalBlock=false;return;}
 if(focused&&vr&&buttons.motionMode&&buttons.sampledMs==processedButtons&&lastGripEpoch==NativeRifle::gripEpoch.load()&&Fresh(input)&&mappedContext){buttons.hand[0].trigger=mappedTrigger;if(input.held)buttons.physicalBlock=false;return;}}
 MotionProbe::Frame f;const bool context=focused&&vr&&buttons.motionMode&&Context(f);
 const bool rawNeutral=buttons.hand[0].squeeze<.35f&&buttons.hand[0].trigger<.15f;
 // Native support grabs take priority over readying an accessory with the
 // same squeeze. Raw XR poses/buttons are never changed by this reservation.
 if(context)NativeRifle::ConsumeSupportInput(buttons,focused,vr);
 const bool bound=context&&Module(f.player,FireVtable)&&Module(f.player,ThrowVtable)&&Module(f.player,RopeVtable);
 const bool occupied=bound&&!buttons.hand[0].menu&&Occupied(f),support=NativeRifle::supportConsumed.load();
 const bool allowed=bound&&!buttons.hand[0].menu&&!occupied&&!support;
 Input next;const auto choice=context?Selected(f.player):Choice{};Mode mode=choice.mode;
 const auto controller=bound?Module(f.player,ThrowVtable):0,temporary=controller?ThrowItem(controller):0;
 const bool matches=choice.descriptor&&Read<uintptr_t>(temporary+0x48)==choice.descriptor;
 const auto item=matches?temporary:choice.item;
 V throwSpeed{};const auto now=GetTickCount64();
 std::lock_guard lock(inputMutex);
 controlsNeutral=rawNeutral;
 if(throwLease.player&&context&&(throwLease.player!=f.player||throwLease.fpp!=f.fpp||controller&&throwLease.controller!=controller))throwLease={};
 // The native restore can deactivate ThrowController immediately. Its next
 // update is then absent, so retire bookkeeping from input/render reads too.
 if(throwLease.player&&throwLease.releasedAt&&context&&controller==throwLease.controller){
  const bool pending=release.valid&&release.releaseSerial!=consumedRelease&&release.tick&&now>=release.tick&&now-release.tick<=750;
  const bool idle=!Read<unsigned char>(controller+0x10)||Read<int>(controller+0x40)<0;
  const bool primary=MotionProbe::WeaponType(Read<uintptr_t>(f.fpp+0x888));
  if(!pending&&idle&&(primary||now>=throwLease.releasedAt&&now-throwLease.releasedAt>2500)){throwLease={};gesture.Cancel();gesture.ready=rawNeutral&&allowed;++returnReaps;}
 }
 const bool nativeBusy=controller&&Read<unsigned char>(controller+0x10)&&Read<int>(controller+0x40)>=0&&(matches||throwLease.controller==controller&&throwLease.player==f.player);
 if(context){owner=f.player;ownerFpp=f.fpp;if(choice.item)fireSelection=mode==Mode::Shot;}
 if(context&&(mode==Mode::Knife||mode==Mode::Throwable))managedThrowDescriptor=choice.descriptor;
 if(lastGripEpoch!=NativeRifle::gripEpoch.load()||input.player&&context&&input.player!=f.player){if(gesture.held||release.valid)cancelUntil=now+1000;gesture.Cancel();velocity.Reset();release={};lastInputItem=0;lastMode=Mode::Unknown;lastGripEpoch=NativeRifle::gripEpoch.load();}
 if(allowed){
  if(!gesture.held&&buttons.hand[0].squeeze>=.65f){lastInputItem=0;lastMode=Mode::Unknown;}
  if(choice.descriptor&&lastInputItem&&choice.descriptor!=lastInputItem&&gesture.held){gesture.Cancel();release={};}
  if(choice.descriptor)lastInputItem=choice.descriptor;if(mode!=Mode::Unknown)lastMode=mode;
  const auto& p=f.controllers.grip[0].pose;velocity.Sample({p.position.x,p.position.y,p.position.z},f.controllers.time,f.controllers.sequence);
  M world;memcpy(world.v,f.rawGripValid[0]?f.rawGripWorld[0]:f.gripWorld[0],48);const float q[]{p.orientation.x,p.orientation.y,p.orientation.z,p.orientation.w};
  if(velocity.valid)AccessoryControls::WorldVelocity(velocity.ReleaseVelocity(),q,world,throwSpeed);
  throwSpeed=AccessoryControls::ThrowAssist(throwSpeed);
  next.player=f.player;next.fpp=f.fpp;next.item=item;next.descriptor=choice.descriptor;next.tick=now;next.sample=f.controllers.sequence;next.valid=choice.item!=0;next.mode=mode;
  next.position={f.gripWorld[0][3],f.gripWorld[0][7],f.gripWorld[0][11]};next.direction={-f.world[0][2],-f.world[0][6],-f.world[0][10]};next.velocity=throwSpeed;
 }
 const bool wasHeld=gesture.held;const auto serial=gesture.serial;
 // A release can be followed immediately by a support squeeze. Do not start
 // another native gadget preparation until the previous handoff completes.
 const bool returning=throwLease.player&&throwLease.releasedAt;
 gesture.Update(allowed&&choice.item&&!returning,buttons.sampledMs,now,buttons.hand[0].squeeze,buttons.hand[0].trigger,mode,nativeBusy);
 if(gesture.knifeWaiting)++knifeDrains;if(context&&!choice.item)++selectionMisses;
 next.held=gesture.held;next.fire=gesture.fire;next.releaseSerial=gesture.serial;
 if(gesture.serial!=serial){release=next;release.mode=gesture.release==AccessoryControls::Release::Knife?Mode::Knife:gesture.release==AccessoryControls::Release::Rope?Mode::Rope:Mode::Throwable;release.valid=true;release.tick=now;}
 if(!throwLease.player&&next.held&&gesture.nativeHold&&(mode==Mode::Knife||mode==Mode::Throwable))throwLease={f.player,f.fpp,controller,choice.descriptor};
 if(throwLease.player&&!next.held&&!throwLease.releasedAt)throwLease.releasedAt=now;
 if(!allowed){if(wasHeld||release.valid)cancelUntil=now+1000;release={};velocity.Reset();lastInputItem=0;lastMode=Mode::Unknown;}
 if(next.held&&!wasHeld)++readies;input=next;
 const float nativeTrigger=choice.item&&mode==Mode::Unknown?buttons.hand[0].trigger:gesture.nativeHold?1.f:0.f;
 if(buttons.motionMode&&context){buttons.hand[0].trigger=nativeTrigger;if(next.held)buttons.physicalBlock=false;}
 processedButtons=buttons.sampledMs;mappedContext=context;mappedTrigger=nativeTrigger;
 inputFlags=unsigned(context)|unsigned(bound)<<1|unsigned(occupied)<<2|unsigned(support)<<3|unsigned(ModOptions::Blocked())<<4|unsigned(gesture.ready)<<5|unsigned(gesture.held)<<6|unsigned(rawNeutral)<<7|unsigned(allowed)<<8;
 // Loss of focus/mode never authorizes a native launch on the falling edge.
}
// Observe raw input even when the game skips its XInput polls (menus, native
// pause, focus transitions). This performs only existing reads/gesture math;
// native preparation/emission/restoration still run in their guarded callbacks.
inline std::atomic<uint64_t> frameObservations{};
inline void ObserveControllerFrame(const ControllerButtons& raw,bool focused,bool vr,bool motion){
 if(!installed)return;auto buttons=raw;buttons.motionMode=motion;UpdateInput(buttons,focused,vr);++frameObservations;
}
inline bool Current(NativeRifle::State& out){
 const auto i=Snapshot();if(!Fresh(i)||!i.held)return false;
 std::lock_guard lock(poseMutex);out=state;
 return out.valid&&out.holderApplied&&out.accessoryLeft&&out.player==i.player&&out.fpp==i.fpp&&Read<uintptr_t>(i.fpp+0x890)==out.weapon&&NativeRifle::ModelIdentity(out)&&GetTickCount64()-out.tick<=100;
}
inline bool Frame(MotionProbe::Frame& f,uintptr_t& weapon){const auto i=Snapshot();return Fresh(i)&&i.held&&i.mode!=Mode::Rope&&i.mode!=Mode::Unknown&&Context(f)&&i.player==f.player&&Visual(f,weapon);}
inline void Place(NativeRifle::State& s,const MotionProbe::Frame& f,bool render){
 const auto i=Snapshot();s.accessoryLeft=true;s.aimUtility=i.mode==Mode::Knife;
 s.valid=NativeRifle::Place(s,f,render);if(s.valid)++placements;
}
inline void Transform(void* control,const void* matrix){
 NativeRifle::State s;{std::lock_guard lock(poseMutex);s=state;}NativeRifle::inTransform=true;NativeRifle::RestoreHolder(s);MotionProbe::transformOriginal(control,matrix);
 MotionProbe::Frame f;uintptr_t weapon{};NativeRifle::State next;
 if(Frame(f,weapon)&&weapon==reinterpret_cast<uintptr_t>(control)-0x10){next.player=f.player;next.fpp=f.fpp;next.weapon=weapon;next.model=Read<uintptr_t>(weapon+8);next.accessoryLeft=true;
  if(s.weapon==weapon&&s.model==next.model){next.fit=s.fit;next.fitSequence=s.fitSequence;next.fitEpoch=s.fitEpoch;next.grip=s.grip;next.gripMesh=s.gripMesh;}
  if(NativeRifle::Copy(matrix,next.native,48)&&NativeRifle::Bind(weapon,next))NativeAccessory::Place(next,f,NativeRifle::RenderContext());
 }
 {std::lock_guard lock(poseMutex);state=next;}NativeRifle::accessoryWeapon=next.holderApplied?next.weapon:0;NativeRifle::inTransform=false;
}
inline void Refresh(){
 ControllerButtons b;bool focused=false,vr=false;{std::lock_guard lock(MotionProbe::mutex);b=MotionProbe::latest.controllers.buttons;focused=MotionProbe::latest.controllers.focused;vr=MotionProbe::latest.tick!=0;}
 b.motionMode=MotionProbe::nativeAimEnabled&&!MapPanel::visible;UpdateInput(b,focused,vr);
 NativeRifle::State s;{std::lock_guard lock(poseMutex);s=state;}MotionProbe::Frame f;uintptr_t weapon{};const bool allowed=Frame(f,weapon);
 const bool same=allowed&&s.bound&&s.weapon==weapon&&s.player==f.player&&NativeRifle::ModelIdentity(s);NativeRifle::inTransform=true;
 if(!same){if(s.holderApplied){NativeRifle::RestoreHolder(s);if(NativeRifle::prepare)NativeRifle::prepare(s);}s={};}
 if(allowed){
  if(!same){s.player=f.player;s.fpp=f.fpp;s.weapon=weapon;s.model=Read<uintptr_t>(weapon+8);s.accessoryLeft=true;s.valid=NativeRifle::Bind(weapon,s);}else s.valid=true;
  if(s.valid&&NativeRifle::rootMatrix&&(!same||!s.wholeModel))s.valid=NativeRifle::Copy(NativeRifle::rootMatrix(reinterpret_cast<void*>(weapon+0x10)),s.native,48);
  if(s.valid)NativeAccessory::Place(s,f,true);
  if(s.valid&&NativeRifle::prepare){s.valid=NativeRifle::prepare(s);float actual[12],expected[12];s.valid=s.valid&&NativeRifle::Copy(NativeRifle::worldMatrix(reinterpret_cast<void*>(weapon),s.holderIndex),actual,48)&&NativeRifle::PlacedPose(s,expected);if(s.valid)for(unsigned n=0;n<12;++n)s.valid=s.valid&&fabsf(actual[n]-expected[n])<.003f;
   if(s.valid&&WeaponTypes::Ranged(s.kind)){s.valid=NativeRifle::Copy(NativeRifle::worldMatrix(reinterpret_cast<void*>(weapon),s.barrelIndex),actual,48)&&WeaponMuzzle(actual,s.hand,s.position,s.direction,NativeRifle::Axes(s));}
  }
  if(!s.valid&&s.holderApplied){NativeRifle::RestoreHolder(s);if(NativeRifle::prepare)NativeRifle::prepare(s);s.holderApplied=s.rootApplied=false;}
 }
 {std::lock_guard lock(poseMutex);state=s;}NativeRifle::accessoryWeapon=s.holderApplied?s.weapon:0;NativeRifle::inTransform=false;
}
inline void RefreshFrame(){if(!installed)return;__try{Refresh();}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;NativeRifle::inTransform=false;}}
inline bool Vector(uintptr_t controller,void* output,bool direction){
 if(!output)return false;const bool throwing=LocalController(controller,ThrowVtable),rope=LocalController(controller,RopeVtable);if(!throwing&&!rope)return false;
 Input i=transactionController==controller?transaction:Snapshot();if(transactionController!=controller&&(!Fresh(i)||!i.held))return false;
 if(rope&&i.mode!=Mode::Rope||throwing&&(i.mode!=Mode::Knife&&i.mode!=Mode::Throwable||!i.descriptor||Read<uintptr_t>(ThrowItem(controller)+0x48)!=i.descriptor))return false;
 const V v=direction?i.direction:i.position;memcpy(output,&v,12);if(direction)++directions;else ++origins;return true;
}
inline void* Position(void* c,void* out){auto result=positionOriginal(c,out);if(result==out)Vector(reinterpret_cast<uintptr_t>(c),out,false);return result;}
inline void* Direction(void* c,void* out){auto result=directionOriginal(c,out);if(result==out)Vector(reinterpret_cast<uintptr_t>(c),out,true);return result;}
inline void* RopeDirection(void* c,void* out){auto result=ropeDirectionOriginal(c,out);if(result==out&&LocalController(reinterpret_cast<uintptr_t>(c),RopeVtable))Vector(reinterpret_cast<uintptr_t>(c),out,true);return result;}
inline float InputValue(void* c,unsigned action){const float result=inputOriginal(c,action);const auto p=reinterpret_cast<uintptr_t>(c);if(std::isfinite(result)&&action==0xfb){if(LocalController(p,RopeVtable))return RopeAllowed(Read<uintptr_t>(p+8))&&RopeReady(Read<uintptr_t>(p+8))?1.f:0.f;if(LocalController(p,FireVtable)&&Read<unsigned>(p+0x1f8)==1&&ManagedFire(Read<uintptr_t>(p+8)))return FireAllowed(Read<uintptr_t>(p+8))?1.f:0.f;}return result;}
inline void* ThrowOrigin(void* c,void* out){auto result=throwOriginOriginal(c,out);if(result==out)Vector(reinterpret_cast<uintptr_t>(c),out,false);return result;}
inline void* ThrowVelocity(void* c,void* out){
 auto result=throwVelocityOriginal(c,out);const auto p=reinterpret_cast<uintptr_t>(c);if(!out||result!=out||!LocalController(p,ThrowVtable))return result;
 const bool active=transactionController==p;const auto i=active?transaction:Snapshot();if(!active&&(!Fresh(i)||!i.held))return result;
 if((i.mode!=Mode::Knife&&i.mode!=Mode::Throwable)||!i.descriptor||Read<uintptr_t>(ThrowItem(p)+0x48)!=i.descriptor)return result;
 V native;if(!NativeRifle::Copy(out,&native,12)||!ArmIkMath::Finite(native))return result;
 const float speed=ArmIkMath::Length(native);V v=i.mode==Mode::Throwable&&active?i.velocity:i.direction*speed;
 if(ArmIkMath::Finite(v)&&ArmIkMath::Length(v)<=200){memcpy(out,&v,12);++directions;}return result;
}
inline void Throw(void* c){
 const auto p=reinterpret_cast<uintptr_t>(c);if(!LocalController(p,ThrowVtable)){throwOriginal(c);return;}
 const auto actual=ThrowItem(p),descriptor=Read<uintptr_t>(actual+0x48);
 if(!descriptor||descriptor!=managedThrowDescriptor.load()){
  const auto i=Snapshot();if(Read<unsigned>(p+0x120)==0xfb&&Fresh(i)&&(i.mode==Mode::Knife||i.mode==Mode::Throwable)){++canceled;return;}
  throwOriginal(c);return;
 }
 const auto current=Snapshot();if(!Fresh(current)){++canceled;return;}
 Input token;{std::lock_guard lock(inputMutex);const auto now=GetTickCount64();if(faulted||!MotionProbe::nativeAimEnabled||MapPanel::visible||!release.valid||(release.mode!=Mode::Knife&&release.mode!=Mode::Throwable)||release.player!=Read<uintptr_t>(p+8)||!release.tick||now<release.tick||now-release.tick>750||release.releaseSerial==consumedRelease||descriptor!=release.descriptor){++canceled;return;}token=release;token.item=actual;consumedRelease=release.releaseSerial;}
 const auto previous=transaction;const auto previousController=transactionController;transaction=token;transactionController=p;
 throwOriginal(c);if(token.mode==Mode::Knife)++shots;else ++throws;transaction=previous;transactionController=previousController;
}
// The knife emitter calls the bow aiming module after computing its launch
// direction/spread. That helper unconditionally replaces it with head aim.
// Restore the already computed tracked direction, including native spread,
// only for this owned knife transaction; null means no native auto-aim target.
inline uintptr_t KnifeAim(void* c,void* velocityOut,void* targetOut,uintptr_t caller){
 V before;const bool scoped=caller==MotionProbe::gameModule+0x159c9fd&&transactionController&&transaction.mode==Mode::Knife&&transaction.valid&&LocalController(transactionController,ThrowVtable)&&Read<uintptr_t>(reinterpret_cast<uintptr_t>(c))==MotionProbe::gameModule+0x293acb0&&Read<uintptr_t>(reinterpret_cast<uintptr_t>(c)+8)==transaction.player&&velocityOut&&targetOut&&NativeRifle::Copy(velocityOut,&before,12)&&ArmIkMath::Finite(before)&&ArmIkMath::Length(before)>.001f&&ArmIkMath::Length(before)<200;
 const auto result=knifeAimOriginal(c,velocityOut,targetOut);V sentinel;
 if(scoped&&NativeRifle::Copy(reinterpret_cast<void*>(MotionProbe::gameModule+0x2a80a50),&sentinel,12)){memcpy(velocityOut,&before,12);memcpy(targetOut,&sentinel,12);++knifeAimFixes;return 0;}return result;
}
inline uintptr_t KnifeAimHook(void* c,void* velocityOut,void* targetOut){return KnifeAim(c,velocityOut,targetOut,reinterpret_cast<uintptr_t>(_ReturnAddress()));}
inline void FirePress(void* c){const auto p=reinterpret_cast<uintptr_t>(c);if(LocalController(p,FireVtable)&&Read<unsigned>(p+0x1f8)==1&&ManagedFire(Read<uintptr_t>(p+8))&&!FireAllowed(Read<uintptr_t>(p+8))){++canceled;return;}firePressOriginal(c);}
inline void FireSet(void* c,bool enabled,bool immediate,bool extra){const auto p=reinterpret_cast<uintptr_t>(c);if(enabled&&LocalController(p,FireVtable)&&Read<unsigned>(p+0x1f8)==1&&ManagedFire(Read<uintptr_t>(p+8))&&!FireAllowed(Read<uintptr_t>(p+8)))enabled=false;fireSetOriginal(c,enabled,immediate,extra);}
inline void DispatchFire(void* c,bool value){__try{fireAction(c,0xfb,value?1.f:0.f,false);if(!value)fireSetOriginal(c,false,true,false);++fireEvents;}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}}
inline void FireUpdate(void* c,float delta){
 const auto p=reinterpret_cast<uintptr_t>(c);const bool managed=LocalController(p,FireVtable)&&Read<unsigned>(p+0x1f8)==1&&ManagedFire(Read<uintptr_t>(p+8))&&Read<unsigned char>(p+0x10);
 if(managed&&std::isfinite(delta)&&delta>0&&delta<=.1f&&Gameplay()){const bool value=FireAllowed(Read<uintptr_t>(p+8));if(fireController!=p||dispatchedFire!=value){fireController=p;dispatchedFire=value;DispatchFire(c,value);}}
 else if(!managed&&fireController==p){fireController=0;dispatchedFire=false;}
 fireUpdateOriginal(c,delta);
}
inline bool CastRope(const Input& i,RopeShot& shot){
 shot={};if(!Fresh(i)||!i.held||i.mode!=Mode::Rope||!Gameplay()||!NativeWorldContact::installed||!NativeWorldContact::ray)return false;
 const auto g=MotionProbe::gameModule,tools=Read<uintptr_t>(i.player+0x38c8);
 if(Read<uintptr_t>(tools)!=g+0x2834290)return false;
 // Exact native Player.v618 parameter branch, including its RIP-relative
 // local-player singleton; no extra native getter or guessed range.
 const auto base=Read<unsigned char>(i.player+0x38e8)?Read<uintptr_t>(g+0xfa37ae+Read<int>(g+0xfa37aa)):Read<uintptr_t>(i.player+0x6b0);
 //2b60 is the native target-distance limit.5780 is the shorter query segment,
 // not the maximum grapple reach (recorded20m versus10m on this build).
 const float range=Read<float>(Read<uintptr_t>(base+0x1400)+0x2b60);
 if(!std::isfinite(range)||range<.5f||range>100)return false;
 const V end=i.position+i.direction*range;float point[]{end.x,end.y,end.z};const float start[]{i.position.x,i.position.y,i.position.z};NativeWorldContact::Collision collision;
 ++ropeRays;if(!NativeWorldContact::ray(reinterpret_cast<void*>(tools),reinterpret_cast<void*>(i.player),start,point,&collision))return false;
 const V hit{point[0],point[1],point[2]},normal{collision.normal[0],collision.normal[1],collision.normal[2]},delta=hit-i.position;
 const float distance=ArmIkMath::Length(delta);
 if(!ArmIkMath::Finite(hit)||!ArmIkMath::Finite(normal)||ArmIkMath::Length(normal)<.5f||distance<.05f||distance>range+.01f||ArmIkMath::Dot(delta,i.direction)<0||ArmIkMath::Length(ArmIkMath::Cross(delta,i.direction))>.05f)return false;
 shot.pose=i;shot.point=hit;shot.normal=ArmIkMath::Unit(normal);shot.epoch=NativeRifle::gripEpoch.load();shot.hit=true;++ropeHits;return true;
}
inline void CommitRope(uintptr_t c,const RopeShot& shot){
 if(!ropeSet)return;V point=shot.point,normal=shot.normal;const V alternate{};
 if(!shot.hit){point={};normal={0,1,0};}
 // Native mode2 is the observed static-world hit path; mode1 is its invalid
 // target sentinel. Keep the game's normal rope activation and flight.
 // The last vector is an OPTIONAL ALTERNATE DESTINATION, not a launch origin.
 // Native153fc93 prefers controller1f8 when nonzero, before its main2e8 hit.
 // A fixed world hit uses the zero sentinel so its mesh flies to the real hit.
 ropeSet(reinterpret_cast<void*>(c),&point,&normal,0,shot.hit?2u:1u,0,0,&alternate);++ropeTargets;
}
inline void NativeRopeTarget(void* c,const Input& i,uintptr_t controller){
 // This routine also readies the native item and requests its activation.
 // A target setter cannot replace those side effects. Keep the complete
 // native routine, with the same hand scope used by its enclosing query.
 const auto prior=ropeQuery;const auto priorController=ropeQueryController;
 ropeQuery=i;ropeQueryController=controller;
 __try{++ropeNativeTargets;ropeTargetOriginal(c);}
 __finally{ropeQuery=prior;ropeQueryController=priorController;}
}
inline void RopeTarget(void* c){
 const auto p=reinterpret_cast<uintptr_t>(c);const auto i=Snapshot();
 if(!LocalController(p,RopeVtable)||!Gameplay()||!Fresh(i)||i.mode!=Mode::Rope){ropeTargetOriginal(c);return;}
 NativeRopeTarget(c,i,p);
 RopeShot shot;{std::lock_guard lock(ropeMutex);shot=ropeShot;}
 const bool active=Read<unsigned char>(p+0x10)!=0;
 if(shot.pose.player!=i.player||shot.epoch!=NativeRifle::gripEpoch.load()||!active&&!i.held)shot={};
 if(i.held||active){if(!shot.hit)shot.pose=i;CommitRope(p,shot);}
}
inline void RopeAction(void* c,unsigned action,float value,bool repeat){
 const auto p=reinterpret_cast<uintptr_t>(c);
 if(action==0xfb&&value>0&&LocalController(p,RopeVtable)){
  if(!RopeAllowed(Read<uintptr_t>(p+8)))return;
  bool continuing=false;if(RopeInUse(p)){std::lock_guard lock(ropeMutex);continuing=ropeShot.hit&&ropeShot.pose.player==Read<uintptr_t>(p+8)&&ropeShot.epoch==NativeRifle::gripEpoch.load();}
  // An attached/pulling rope owns its target. Let native follow-up actions
  // reel/release it without replacing the destination with a new ray miss.
  if(continuing){++ropeBusyActions;ropeActionOriginal(c,action,value,repeat);return;}
  if(repeat&&!RopeReady(Read<uintptr_t>(p+8)))return;
  if(!repeat){RopeShot shot;if(!CastRope(Snapshot(),shot)){{std::lock_guard lock(ropeMutex);ropeShot={};}shot.pose=Snapshot();CommitRope(p,shot);++ropeNoTarget;return;}{std::lock_guard lock(ropeMutex);ropeShot=shot;}CommitRope(p,shot);}
 }
 ropeActionOriginal(c,action,value,repeat);
}
inline bool RopeHand(void* object,Input& i){
 i=Snapshot();if(!Fresh(i)||i.mode!=Mode::Rope)return false;const auto c=Module(i.player,RopeVtable);
 return LocalController(c,RopeVtable)&&Read<uintptr_t>(c+0x1a8)==reinterpret_cast<uintptr_t>(object)&&Read<uintptr_t>(reinterpret_cast<uintptr_t>(object))==MotionProbe::gameModule+GrapnelVtable;
}
inline uintptr_t RopeLaunch(void* object,const V* start,const V* finish,const V* normal,float speed,const void* attachment,bool flag,uintptr_t caller){
 Input i;RopeShot shot;{std::lock_guard lock(ropeMutex);shot=ropeShot;}
 //153fe14 is the forward animation-event emission. The old15c4c27/15c57a7
 // callers are return phases. Arg4 is the hit normal, not a flight direction.
 // Only substitute an argument of the existing callback, on its own thread;
 // no native call is dispatched from input/render or a foreign phase.
 const bool scoped=caller==MotionProbe::gameModule+0x153fe14&&RopeHand(object,i)&&shot.hit&&shot.pose.player==i.player&&shot.epoch==NativeRifle::gripEpoch.load();
 if(scoped){const auto result=ropeLaunchOriginal(object,&i.position,finish,normal,speed,attachment,flag);++ropeLaunches;return result;}
 return ropeLaunchOriginal(object,start,finish,normal,speed,attachment,flag);
}
inline uintptr_t RopeLaunchHook(void* object,const V* start,const V* finish,const V* normal,float speed,const void* attachment,bool flag){return RopeLaunch(object,start,finish,normal,speed,attachment,flag,reinterpret_cast<uintptr_t>(_ReturnAddress()));}
inline void* RopeFlight(void* object,void* out,const V* hand,float delta,const V* secondary,uintptr_t caller){
 const auto g=MotionProbe::gameModule;Input i;
 const bool phase=caller==g+0x15baa33||caller==g+0x15c4c63||caller==g+0x15c4f25||caller==g+0x15cc8bd;
 // The native integrator keeps its flight state/output and advances once.
 // Supply the current trailing hand even after grip release during a grapple.
 if(phase&&RopeHand(object,i)){auto result=ropeFlightOriginal(object,out,&i.position,delta,secondary);++ropeFlightUpdates;return result;}
 return ropeFlightOriginal(object,out,hand,delta,secondary);
}
inline void* RopeFlightHook(void* object,void* out,const V* hand,float delta,const V* secondary){return RopeFlight(object,out,hand,delta,secondary,reinterpret_cast<uintptr_t>(_ReturnAddress()));}
inline void DispatchReturn(uintptr_t player){__try{++returnAttempts;restorePrimary(reinterpret_cast<void*>(player));++primaryReturns;}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}}
inline void RetireLease(const ThrowLease& lease){std::lock_guard lock(inputMutex);if(throwLease.player==lease.player&&throwLease.controller==lease.controller&&throwLease.releasedAt==lease.releasedAt){throwLease={};gesture.Cancel();gesture.ready=controlsNeutral&&Fresh(input);}}
inline void ReturnPrimary(uintptr_t c){
 ThrowLease lease;bool pending=false;const auto now=GetTickCount64();
 {std::lock_guard lock(inputMutex);lease=throwLease;pending=release.valid&&release.releaseSerial!=consumedRelease&&release.player==lease.player&&release.descriptor==lease.descriptor&&release.tick&&now>=release.tick&&now-release.tick<=750&&input.valid;}
 if(!lease.player||!lease.releasedAt||lease.controller!=c||pending||!restorePrimary||!Gameplay())return;
 MotionProbe::Frame f;f.player=lease.player;f.fpp=lease.fpp;
 if(!NativeRifle::PlayerIdentity(f)||Read<uintptr_t>(lease.fpp+0x40)!=lease.player||Read<uintptr_t>(c)!=MotionProbe::gameModule+ThrowVtable||Read<uintptr_t>(c+8)!=lease.player||Module(lease.player,ThrowVtable)!=c)return;
 const auto actual=ThrowItem(c),primary=Read<uintptr_t>(lease.fpp+0x888);
 if(primary&&MotionProbe::WeaponType(primary)){RetireLease(lease);return;}
 // The native temporary ref can switch to the primary before its visual is
 // restored. A stable selected gadget plus our lease still owns that handoff.
 if(Read<uintptr_t>(actual+0x48)!=lease.descriptor&&Selected(lease.player).descriptor!=lease.descriptor){RetireLease(lease);return;}
 // Preserve a committed throw's recovery. The idle/-1 state is also reached
 // after a refused/canceled emission, where native cleanup can lose its old
 // gadget flag before restoring the primary slot (the recorded lockup).
 if(now<lease.releasedAt||(Read<int>(c+0x40)>=0&&now-lease.releasedAt<2000))return;
 if(lease.attempts>=3){if(now>=lease.lastTry&&now-lease.lastTry>=500){++returnFailures;RetireLease(lease);}return;}
 if(lease.lastTry&&now-lease.lastTry<250)return;
 const auto list=lease.player+0x35e0;const auto compact=Read<unsigned char>(list+0x17);const unsigned count=compact?compact-1:Read<unsigned>(list+0x18),index=Read<unsigned>(lease.player+0x3628);const auto data=Read<uintptr_t>(list+0x10)&0xffffffffffffull;
 if(!data||!count||count>64||index>=count||Read<uintptr_t>(Read<uintptr_t>(data+index*32+8))!=MotionProbe::gameModule+0x29a1eb0){if(now-lease.releasedAt>=2000){++returnFailures;RetireLease(lease);}return;}
 {std::lock_guard lock(inputMutex);if(throwLease.player!=lease.player||throwLease.releasedAt!=lease.releasedAt)return;throwLease.lastTry=now;++throwLease.attempts;}
 DispatchReturn(lease.player);
 if(MotionProbe::WeaponType(Read<uintptr_t>(lease.fpp+0x888)))RetireLease(lease);
}
inline void ThrowUpdate(void* c,float delta){
 // Run only at the native gameplay update; render/input callbacks only record
 // a handoff request. The original controller update always runs once.
 throwUpdateOriginal(c,delta);
 if(std::isfinite(delta)&&delta>0&&delta<=.1f&&installed&&!faulted)ReturnPrimary(reinterpret_cast<uintptr_t>(c));
}
inline bool RopePlayerVector(uintptr_t player,void* out,bool direction){
 if(!out||!ropeQueryController||ropeQuery.player!=player||!ropeQuery.valid||ropeQuery.mode!=Mode::Rope||!LocalController(ropeQueryController,RopeVtable))return false;
 const V value=direction?ropeQuery.direction:ropeQuery.position;memcpy(out,&value,12);++ropePlayerVectors;return true;
}
inline bool PlayerDirection(uintptr_t player,uintptr_t caller,void* out){const bool prior=previousPlayerDirection&&previousPlayerDirection(player,caller,out);return RopePlayerVector(player,out,true)||prior;}
inline bool PlayerPosition(uintptr_t player,uintptr_t caller,void* out){const bool prior=previousPlayerPosition&&previousPlayerPosition(player,caller,out);return RopePlayerVector(player,out,false)||prior;}
inline void RopeQuery(void* c,float delta){
 const auto p=reinterpret_cast<uintptr_t>(c);const auto i=Snapshot();const bool scoped=LocalController(p,RopeVtable)&&Fresh(i)&&i.held&&i.mode==Mode::Rope;
 const auto prior=ropeQuery;const auto priorController=ropeQueryController;
 ropeQuery=scoped?i:Input{};ropeQueryController=scoped?p:0;if(scoped)++ropeQueries;
 ropeQueryOriginal(c,delta);ropeQuery=prior;ropeQueryController=priorController;
}
inline bool Busy(){const auto i=Snapshot();return Fresh(i)&&i.held&&i.mode!=Mode::Unknown;}
inline bool AimForUi(float* local){
 const auto i=Snapshot();if(!local||!Fresh(i)||!i.held||i.mode==Mode::Unknown||i.mode==Mode::Throwable)return false;
 MotionProbe::Frame f;if(!Context(f)||i.player!=f.player)return false;V direction=i.direction;
 if(i.mode==Mode::Shot){NativeRifle::State s;if(!NativeAccessory::Current(s)||!WeaponTypes::Ranged(s.kind))return false;direction={s.direction[0],s.direction[1],s.direction[2]};}
 const float d[]{direction.x,direction.y,direction.z};for(unsigned a=0;a<3;++a){local[a]=0;for(unsigned b=0;b<3;++b)local[a]+=f.base[b*4+a]*d[b];}return true;
}
inline void Report(){const auto i=Snapshot();fprintf(logFile,"Accessory81 installed=%u faulted=%u ready=%u mode=%u readies=%llu poses=%llu shots=%llu throws=%llu fireEvents=%llu origins=%llu directions=%llu canceled=%llu faults=%llu knifeLateAim=%llu knifeDrains=%llu selectionMisses=%llu returnCalls=%llu returnAttempts=%llu returnFailures=%llu ropeQueries=%llu ropePlayerVectors=%llu returnReaps=%llu ropeRays=%llu ropeHits=%llu ropeTargets=%llu ropeLaunches=%llu ropeMisses=%llu ropeNativeTargets=%llu ropeFlightUpdates=%llu ropeBusyActions=%llu throwSpeed=%.3f\n",installed.load(),faulted.load(),Busy(),unsigned(i.mode),readies.load(),placements.load(),shots.load(),throws.load(),fireEvents.load(),origins.load(),directions.load(),canceled.load(),faults.load(),knifeAimFixes.load(),knifeDrains.load(),selectionMisses.load(),primaryReturns.load(),returnAttempts.load(),returnFailures.load(),ropeQueries.load(),ropePlayerVectors.load(),returnReaps.load(),ropeRays.load(),ropeHits.load(),ropeTargets.load(),ropeLaunches.load(),ropeNoTarget.load(),ropeNativeTargets.load(),ropeFlightUpdates.load(),ropeBusyActions.load(),ArmIkMath::Length(i.velocity));const auto flags=inputFlags.load();fprintf(logFile,"Accessory input observations=%llu flags=%03x context=%u modules=%u occupied=%u support=%u modBlocked=%u waitingNeutral=%u\n",frameObservations.load(),flags,flags&1,(flags>>1)&1,(flags>>2)&1,(flags>>3)&1,(flags>>4)&1,unsigned((flags&256)&&!(flags&32)));}
}
