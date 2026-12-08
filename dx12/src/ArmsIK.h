#pragma once
#include "ArmIkMath.h"
// Only native skinning reads receive this private pose. Both CoSkeleton banks,
// animation locals, shadow-caster, weapon transforms and damage remain native.
namespace ArmsIK {
using ArmIkMath::M;using ArmIkMath::V;
inline constexpr uintptr_t ModelGetterRva=0x4e9410,SkeletonVtableRva=0x1a71710;
using Getter=const float*(*)(void*);inline Getter original{};
using Resolve=void*(*)(void*,uint64_t);inline Resolve resolve{};
inline std::atomic<bool> installed{},enabled{},faulted{},hideBody{};inline std::atomic<uint64_t> epoch{1};inline std::atomic<uint64_t> hiddenFrames{};
enum class Reason{Context,Owner,Layout,Names,Parents,Source,Root,Grip,Solve,Count};
inline std::atomic<unsigned long long> reasons[unsigned(Reason::Count)],calls{},cpuReads{},dxrtReads{},historyReads{},historyServed{},frames{},placed{},rejected{},faults{},clamps{},referenceFallbacks{},twistPlacements{};
inline std::atomic<unsigned> lastReason{};inline std::atomic<float> rightError{},leftError{};
inline std::atomic<unsigned long long> reachAdjustments{};inline std::atomic<float> rightReach{},leftReach{};
inline bool Reject(Reason r){++rejected;++reasons[unsigned(r)];lastReason=unsigned(r)+1;return false;}
struct Published{uintptr_t player{},fpp{},weapon[2]{};uint64_t sequence{},epoch{},tick{};M holder[2];bool hand[2]{},valid{};uintptr_t asset[2]{};unsigned role[2]{};bool hidden{};};
struct Rig{uintptr_t skeleton{},entity{},mesh{},models{};uint64_t handle{};unsigned count{};int bones[2][5]{},parent[256]{},twist[2][2]{};M bindLocal[256],twistRelative[2][2];bool finger[256]{},valid{};};
struct Grip{uintptr_t weapon{},asset{};M local;bool valid{},calibrated{};unsigned role{};};
struct Cache{Rig rig;Grip grip[2];uint64_t sequence{},epoch{};M models[256];bool valid{};V bend[2]{};bool bendValid[2]{};float twistAngle[2]{};bool twistValid[2]{};};
inline std::mutex publishMutex,poseMutex;inline Published published;inline Cache cache;inline thread_local M output[256];inline std::atomic<uintptr_t> localSkeleton{};
inline void Invalidate(){++epoch;}
inline bool HolderTarget(const MotionProbe::Frame& f,unsigned hand,M& holder,uintptr_t& weapon,uintptr_t* asset=nullptr,unsigned* role=nullptr){
 weapon=0;if(asset)*asset=0;if(role)*role=0;NativeRifle::State s;const bool accessory=hand==0&&NativeRifle::accessoryCurrent&&NativeRifle::accessoryCurrent(s);const bool primary=!accessory&&NativeRifle::Current(s)&&s.holderApplied;const bool captured=primary&&s.hold.valid&&s.hold.held[hand];const bool support=primary&&!s.hold.valid&&hand==0&&s.handIndex==1&&s.grab.held;bool held=accessory||captured||primary&&!s.hold.valid&&s.handIndex==hand||support;
 if(!held&&hand==0){std::lock_guard guard(NativeClaw::mutex);s=NativeClaw::state;held=s.valid&&s.holderApplied&&s.handIndex==0&&s.player==f.player&&s.fpp==f.fpp&&s.weapon==MotionProbe::SecondaryMelee(f.fpp)&&GetTickCount64()-s.tick<=100;}
 if(WeaponCalibration::HandsLive(f.player,f.weapon))held=false;
 M source;
 if(held){if(s.player!=f.player||s.fpp!=f.fpp||!NativeRifle::ModelIdentity(s)||!NativeRifle::Copy(NativeRifle::worldMatrix(reinterpret_cast<void*>(s.weapon),s.holderIndex),source.v,48))return false;const auto layout=NativeRifle::LayoutFor(s);source=ArmIkMath::Compose(source,captured?s.hold.Point(hand):support?layout.support:layout.primary);weapon=s.weapon;if(asset)*asset=s.gripMesh;if(role)*role=captured?3u:support?2u:1u;}
 // A weapon's holder axes describe its mesh, not an anatomical wrist. Bows,
 // guns and melee can differ by a quarter turn. Keep the actual grip point,
 // but drive its orientation from one calibrated controller frame for all.
 const float* fitted=f.handValid[hand]?f.handWorld[hand]:f.gripWorld[hand];
 M canonical,native=ArmIkMath::Identity();ArmIkMath::Position(native,{fitted[3],fitted[7],fitted[11]});if(!MakeWeaponPose(fitted,native.v,nullptr,canonical.v,WeaponAxes::BladePlusY))return false;
 if(held){V point=ArmIkMath::Pos(source);
  // Physical and fitted grips already share their saved position offset.
  // Do not rotate or apply that offset to the weapon contact point again.
  // Only a guided frozen-hand preview differs from the live grip anchor.
  if(f.handValid[hand])point=point+V{fitted[3]-f.gripWorld[hand][3],fitted[7]-f.gripWorld[hand][7],fitted[11]-f.gripWorld[hand][11]};
  const auto options=ModOptions::Snapshot();const float forward=NativeRifle::FittedGrip(s,hand)?0:options[size_t(ModOptions::Key::PalmForward)]*.01f;
  V direction{f.gripWorld[hand][2],f.gripWorld[hand][6],f.gripWorld[hand][10]};
  if(forward!=0&&f.handValid[hand]){M fittedPose;memcpy(fittedPose.v,fitted,48);direction=ArmIkMath::Column(ArmIkMath::Compose(fittedPose,ArmIkMath::InverseRigid(ModCalibration::Profile(hand,options))),2);}
  // Recover the physical forward axis from the fitted (possibly frozen) hand.
  // Moving the real controller during calibration cannot rotate this offset.
  point=point-direction*forward;
  ArmIkMath::Position(canonical,point);
 }source=canonical;
 return ArmIkMath::Rigid(source,holder);
}
inline void Publish(bool allowed){
 Published next;MotionProbe::Frame f;{std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 const auto now=GetTickCount64();
 if((enabled||hideBody)&&!faulted&&allowed&&(MotionProbe::nativeAimEnabled||hideBody)&&!MapPanel::visible&&f.tick&&now>=f.tick&&now-f.tick<=100&&f.controllers.focused&&f.controllers.sequence){
  next.player=f.player;next.fpp=f.fpp;next.sequence=f.controllers.sequence;next.tick=f.tick;next.epoch=epoch.load();
  next.hidden=hideBody;if(!next.hidden)for(unsigned h=0;h<2;++h)next.hand[h]=f.gripValid[h]&&HolderTarget(f,h,next.holder[h],next.weapon[h],&next.asset[h],&next.role[h]);next.valid=next.hidden||next.hand[0]||next.hand[1];
 }
 const auto registry=Read<uintptr_t>(MotionProbe::gameModule+0x34b9360),handle=Read<uint64_t>(next.fpp+0x90);
 localSkeleton=next.valid&&registry&&handle&&resolve?reinterpret_cast<uintptr_t>(resolve(reinterpret_cast<void*>(registry),handle)):0;
 {std::lock_guard guard(publishMutex);published=next;}
}
inline void Frame(bool allowed){if(!enabled&&!hideBody)return;__try{Publish(allowed);}__except(EXCEPTION_EXECUTE_HANDLER){enabled=false;hideBody=false;faulted=true;++faults;}}
inline bool Owner(const Published& f,uintptr_t skeleton){
 if(!MotionProbe::LocalPlayer(f.player)||Read<uintptr_t>(f.player+0x420)!=f.fpp||Read<uintptr_t>(f.fpp)!=MotionProbe::gameModule+0x247b848||Read<uintptr_t>(f.fpp+0x40)!=f.player||Read<uintptr_t>(skeleton)!=engine+SkeletonVtableRva)return false;
 const auto handle=Read<uint64_t>(f.fpp+0x90),registry=Read<uintptr_t>(MotionProbe::gameModule+0x34b9360),entity=Read<uintptr_t>(skeleton+0x10);
 return handle&&registry&&entity&&Read<uint64_t>(skeleton+8)==handle&&resolve&&reinterpret_cast<uintptr_t>(resolve(reinterpret_cast<void*>(registry),handle))==skeleton&&reinterpret_cast<uintptr_t>(resolve(reinterpret_cast<void*>(registry),Read<uint64_t>(entity+8)))==entity;
}
inline bool RelativeBind(const Rig& r,int ancestor,int child,M& relative){int path[256];unsigned n=0;for(int i=child;i!=ancestor;i=r.parent[i]){if(i<0||unsigned(i)>=r.count||n>=r.count)return false;path[n++]=i;}relative=ArmIkMath::Identity();while(n)relative=ArmIkMath::Compose(relative,r.bindLocal[path[--n]]);return true;}
inline bool Bind(const Published& f,uintptr_t skeleton,const float* source,Rig& r){
 if(!Owner(f,skeleton))return Reject(Reason::Owner);
 r={};r.skeleton=skeleton;r.handle=Read<uint64_t>(skeleton+8);r.entity=Read<uintptr_t>(skeleton+0x10);r.models=Read<uintptr_t>(skeleton+0x2c0);r.count=Read<unsigned>(skeleton+0x2c8);r.mesh=Read<uintptr_t>(skeleton+0x2d0);
 const auto state=Read<unsigned char>(skeleton+0x2d8);
 if(!r.count||r.count>256||r.models!=reinterpret_cast<uintptr_t>(source)||!state||state==2||Read<uintptr_t>(r.mesh)!=engine+0x1bdb3f0)return Reject(Reason::Layout);
 if(cache.rig.valid&&cache.rig.skeleton==skeleton&&cache.rig.handle==r.handle&&cache.rig.mesh==r.mesh&&cache.rig.count==r.count){cache.rig.models=r.models;r=cache.rig;return true;}
 const auto entries=Read<uintptr_t>(Read<uintptr_t>(r.mesh+0x78)+8);if(!entries)return Reject(Reason::Names);
 const char* names[2][5]={{"l_clavicle","l_upperarm","l_forearm","l_hand","l_handholder"},{"r_clavicle","r_upperarm","r_forearm","r_hand","r_handholder"}};
 for(auto& hand:r.bones)for(auto& b:hand)b=-1;for(auto& hand:r.twist)for(auto& b:hand)b=-1;
 for(unsigned i=0;i<r.count;++i){char name[48]{};if(!NativeRifle::Copy(reinterpret_cast<void*>(Read<uintptr_t>(entries+i*0xd0+0x78)),name,sizeof(name)-1))return Reject(Reason::Names);
  r.parent[i]=Read<short>(entries+i*0xd0+0xc6);if(r.parent[i]<-1||r.parent[i]>=int(i))return Reject(Reason::Parents);
  M check;if(!NativeRifle::Copy(reinterpret_cast<void*>(entries+i*0xd0),r.bindLocal[i].v,48)||!ArmIkMath::Normalize(r.bindLocal[i],check))return Reject(Reason::Source);r.finger[i]=strstr(name,"finger")!=nullptr;
  for(unsigned h=0;h<2;++h)for(unsigned b=0;b<5;++b)if(!strcmp(name,names[h][b]))r.bones[h][b]=int(i);
  const char* twistNames[2][2]={{"l_foretwist","l_foretwist1"},{"r_foretwist","r_foretwist1"}};for(unsigned h=0;h<2;++h)for(unsigned b=0;b<2;++b)if(!strcmp(name,twistNames[h][b]))r.twist[h][b]=int(i);
 }
 for(auto& hand:r.bones){for(auto b:hand)if(b<0)return Reject(Reason::Names);for(unsigned b=1;b<5;++b)if(r.parent[hand[b]]!=hand[b-1])return Reject(Reason::Parents);}
 for(unsigned h=0;h<2;++h)for(unsigned i=0;i<2;++i)if(r.twist[h][i]>=0&&!RelativeBind(r,r.bones[h][2],r.twist[h][i],r.twistRelative[h][i]))return Reject(Reason::Parents);
 r.valid=true;cache={};cache.rig=r;return true;
}
inline bool Build(const Published& f,const Rig& r,const float* source){
 M native[256],root,inverse;if(!NativeRifle::Copy(source,native,r.count*48))return Reject(Reason::Source);
 if(!NativeRifle::Copy(reinterpret_cast<void*>(r.skeleton+0xe0),root.v,48)||!ArmIkMath::Inverse(root,inverse))return Reject(Reason::Root);
 bool changed[256]{},fixed[256]{};M goals[256];bool solvedAny=false;
 for(unsigned h=0;h<2;++h){
  if(!f.hand[h]){cache.grip[h]={};cache.bendValid[h]=cache.twistValid[h]=false;continue;}const auto& ids=r.bones[h];const int parent=r.parent[ids[0]];M base=ArmIkMath::Identity(),chain[4];
  if(parent>=0&&!ArmIkMath::Normalize(native[parent],base))return Reject(Reason::Source);
  // Use the actual reference lengths and frames. hspine1's weapon-specific
  // scale/roll must not define the arm segment lengths or helper twists.
  for(unsigned i=0;i<4;++i){chain[i]=ArmIkMath::Compose(i?chain[i-1]:base,r.bindLocal[ids[i]]);}
  auto& grip=cache.grip[h];if(!grip.valid||grip.weapon!=f.weapon[h]||grip.asset!=f.asset[h]||grip.role!=f.role[h]||cache.epoch!=f.epoch){
   M relative;grip.local=r.bindLocal[ids[4]];grip.calibrated=true;
   // Anatomy is fixed across held/free/support/captured hands. Learning this
   // translation from an action/equip animation moved the palm on re-ready,
   // especially for mines. Only the actual held POINT is weapon-specific.
   if(!ArmIkMath::Rigid(grip.local,relative)||ArmIkMath::Length(ArmIkMath::Pos(grip.local))>.25f)return Reject(Reason::Grip);grip.weapon=f.weapon[h];grip.asset=f.asset[h];grip.role=f.role[h];grip.valid=true;
   if(cache.epoch!=f.epoch)cache.bendValid[h]=cache.twistValid[h]=false;
  }
  const M holder=ArmIkMath::Compose(inverse,f.holder[h]),target=ArmIkMath::Compose(holder,ArmIkMath::InverseRigid(grip.local));
  const V shoulder=ArmIkMath::Pos(chain[1]),pole=shoulder+V{h?-.25f:.25f,-.35f,-.08f};ArmIkMath::Result solved;V adjustment;
  if(!ArmIkMath::SolveTracked(chain,target,pole,solved,cache.bendValid[h]?&cache.bend[h]:nullptr,&adjustment))return Reject(Reason::Solve);cache.bend[h]=solved.bend;cache.bendValid[h]=true;
  const float reach=ArmIkMath::Length(adjustment);if(reach>.005f)++reachAdjustments;if(h)rightReach=reach;else leftReach=reach;
  const M desired[]{solved.clavicle,solved.upper,solved.forearm,solved.wrist,ArmIkMath::Compose(solved.wrist,grip.local)};
  for(unsigned b=0;b<5;++b){goals[ids[b]]=desired[b];fixed[ids[b]]=true;}if(solved.clamped)++clamps;if(h)rightError=solved.error;else leftError=solved.error;solvedAny=true;
  const V axis=ArmIkMath::Pos(solved.wrist)-ArmIkMath::Pos(solved.forearm);const M neutralWrist=ArmIkMath::Compose(solved.forearm,r.bindLocal[ids[3]]);const float principal=ArmIkMath::AxialTwist(neutralWrist,solved.wrist,axis);
  const float twist=ArmIkMath::ContinuousTwist(principal,cache.twistAngle[h],cache.twistValid[h]);cache.twistAngle[h]=twist;cache.twistValid[h]=true;
  const V referenceAxis=ArmIkMath::Pos(r.bindLocal[ids[3]]);const float length2=ArmIkMath::Dot(referenceAxis,referenceAxis);
  for(unsigned i=0;i<2;++i)if(r.twist[h][i]>=0){const int id=r.twist[h][i];const float fraction=length2>.000001f?std::clamp(ArmIkMath::Dot(ArmIkMath::Pos(r.twistRelative[h][i]),referenceAxis)/length2,0.f,1.f):0.f;goals[id]=ArmIkMath::Twist(ArmIkMath::Compose(solved.forearm,r.twistRelative[h][i]),axis,twist*fraction);fixed[id]=true;++twistPlacements;}
 }
 if(!solvedAny)return false;
 for(unsigned i=0;i<r.count;++i){const int parent=r.parent[i];
  if(fixed[i]){cache.models[i]=goals[i];changed[i]=true;}
  else if(parent>=0&&changed[parent]){M local=r.bindLocal[i];if(r.finger[i]){M inv,animated;if(ArmIkMath::Inverse(native[parent],inv)&&ArmIkMath::Normalize(ArmIkMath::Compose(inv,native[i]),animated))for(unsigned c=0;c<3;++c)ArmIkMath::SetColumn(local,c,ArmIkMath::Column(animated,c)*ArmIkMath::Length(ArmIkMath::Column(r.bindLocal[i],c)));else ++referenceFallbacks;}cache.models[i]=ArmIkMath::Compose(cache.models[parent],local);changed[i]=true;}
  else cache.models[i]=native[i];
 }
 cache.sequence=f.sequence;cache.epoch=f.epoch;cache.valid=true;++frames;++placed;return true;
}
inline bool HiddenPose(const Published& f,const Rig& r){
 // Only the private visible-skin array collapses. Native banks/animation,
 // shadow data, actor and separate weapon models are not modified.
 M tiny=ArmIkMath::Identity();tiny.v[0]=tiny.v[5]=tiny.v[10]=.000001f;ArmIkMath::Position(tiny,{0,-100,0});
 for(unsigned i=0;i<r.count;++i)cache.models[i]=tiny;cache.sequence=f.sequence;cache.epoch=f.epoch;cache.valid=true;++hiddenFrames;return true;
}
inline const float* PrivatePose(uintptr_t skeleton,const float* source,uintptr_t caller){
 if((!enabled&&!hideBody)||faulted||!source||skeleton!=localSkeleton.load(std::memory_order_relaxed))return source;const bool history=caller==engine+0x517866;if(caller!=engine+0x4ec3fb&&caller!=engine+0x4dac2f&&!history)return source;
 ++calls;if(history)++historyReads;else if(caller==engine+0x4dac2f)++dxrtReads;else ++cpuReads;if(!NativeRifle::RenderContext()){Reject(Reason::Context);return source;}
 Published f;{std::lock_guard guard(publishMutex);f=published;}const auto now=GetTickCount64();
 if(!f.valid||f.epoch!=epoch.load()||f.hidden!=hideBody.load()||now<f.tick||now-f.tick>100||(!MotionProbe::nativeAimEnabled&&!f.hidden)||MapPanel::visible)return source;
 std::lock_guard guard(poseMutex);Rig r;if(!Bind(f,skeleton,source,r))return source;
 // The native previous-frame copy must use the last actually rendered IK
 // pose, even if a newer controller sample has just been published.
 if(history){if(!cache.valid||cache.epoch!=f.epoch)return source;++historyServed;}
 else if(!cache.valid||cache.sequence!=f.sequence||cache.epoch!=f.epoch){cache.valid=false;if(!(f.hidden?HiddenPose(f,r):Build(f,r,source)))return source;}
 memcpy(output,cache.models,r.count*48);return output[0].v;
}
inline const float* SafePrivate(uintptr_t skeleton,const float* source,uintptr_t caller){__try{return PrivatePose(skeleton,source,caller);}__except(EXCEPTION_EXECUTE_HANDLER){enabled=false;faulted=true;++faults;return source;}}
inline const float* Invoke(void* skeleton,uintptr_t caller){const auto source=original(skeleton);return SafePrivate(reinterpret_cast<uintptr_t>(skeleton),source,caller);}
inline const float* Models(void* skeleton){return Invoke(skeleton,reinterpret_cast<uintptr_t>(_ReturnAddress()));}
inline bool Guards(uintptr_t e){return !memcmp(reinterpret_cast<void*>(e+ModelGetterRva),"\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x20",10)&&!memcmp(reinterpret_cast<void*>(e+0x4ec3f6),"\xe8\x15\xd0\xff\xff",5)&&!memcmp(reinterpret_cast<void*>(e+0x4dac2a),"\xe8\xe1\xe7\x00\x00",5)&&!memcmp(reinterpret_cast<void*>(e+0x517861),"\xe8\xaa\x1b\xfd\xff",5)&&!memcmp(reinterpret_cast<void*>(e+0x48cff0),"\x40\x53\x48\x83\xec\x40",6);}
inline void Install(){
 if(!NativeRifle::installed||!NativeClaw::installed||!Guards(engine))return;
 if(reinterpret_cast<uintptr_t>(GetProcAddress(GetModuleHandleW(L"engine_x64_rwdi.dll"),"?GetModelXforms@CoSkeleton@@QEBAPEBVmtx34@@XZ"))!=engine+ModelGetterRva)return;
 resolve=reinterpret_cast<Resolve>(GetProcAddress(GetModuleHandleW(L"engine_x64_rwdi.dll"),"?GetComponentImpl@ComponentsPool@cbs@@QEAAPEAVCBaseObject@2@W4Handle@detail@2@@Z"));if(reinterpret_cast<uintptr_t>(resolve)!=engine+0x48cff0)return;
 auto address=reinterpret_cast<void*>(engine+ModelGetterRva);if(MH_CreateHook(address,reinterpret_cast<void*>(&Models),reinterpret_cast<void**>(&original))!=MH_OK)return;
 if(MH_EnableHook(address)!=MH_OK){MH_RemoveHook(address);return;}installed=true;
 fprintf(logFile,"Arms IK installed; follows F3 attachment on/off; Ctrl+F5 comparison; fixed anatomical palm, tracked wrist priority with bounded private shoulder accommodation, reference arm lengths and proportional continuous forearm twist; private CBS skinning only\n");
}
inline void Attachment(bool on){
 if(on&&(!installed||faulted)){fprintf(logFile,"F3 arms IK unavailable installed=%u faulted=%u\n",installed.load(),faulted.load());return;}
 enabled=on&&!hideBody;Invalidate();fprintf(logFile,"F3 arms IK=%u hiddenBody=%u; visible CBS skinning only\n",enabled.load(),hideBody.load());fflush(logFile);
}
inline void Toggle(){if(!installed||faulted){fprintf(logFile,"Arms IK unavailable installed=%u faulted=%u\n",installed.load(),faulted.load());return;}enabled=!enabled.load();Invalidate();fprintf(logFile,"Ctrl+F5 arms IK=%u; F3 required; visible CBS skinning only\n",enabled.load());fflush(logFile);}
inline void Report(){fprintf(logFile,"Arms IK installed=%u enabled=%u faulted=%u calls=%llu cpuReads=%llu dxrtReads=%llu frames=%llu placed=%llu rejected=%llu faults=%llu clamps=%llu wristErrorR=%.4f L=%.4f hiddenBody=%u hiddenFrames=%llu\n",installed.load(),enabled.load(),faulted.load(),calls.load(),cpuReads.load(),dxrtReads.load(),frames.load(),placed.load(),rejected.load(),faults.load(),clamps.load(),rightError.load(),leftError.load(),hideBody.load(),hiddenFrames.load());
 fprintf(logFile,"Arms IK phases last=%u context=%llu owner=%llu layout=%llu names=%llu parents=%llu source=%llu root=%llu grip=%llu solve=%llu; historyReads=%llu historyServed=%llu localSkeleton=%llx referenceFallbacks=%llu twistPlacements=%llu\n",lastReason.load(),reasons[0].load(),reasons[1].load(),reasons[2].load(),reasons[3].load(),reasons[4].load(),reasons[5].load(),reasons[6].load(),reasons[7].load(),reasons[8].load(),historyReads.load(),historyServed.load(),static_cast<unsigned long long>(localSkeleton.load()),referenceFallbacks.load(),twistPlacements.load());
 fprintf(logFile,"Arms IK tracked reach adjustments=%llu shoulderShiftR=%.4f L=%.4f maxShift=0.35m; wrist error above is residual after accommodation\n",reachAdjustments.load(),rightReach.load(),leftReach.load());}
}
