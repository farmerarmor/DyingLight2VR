#pragma once
#include "WeaponGrip.h"

// Legacy namespace retained for the existing diagnostics. Attach the local
// equipped native weapon holder; ranged firing uses its queried muzzle pose.
namespace NativeRifle {
inline std::atomic<bool> installed{};
inline std::atomic<unsigned long long> placements{},shots{},directions{},rejections{};
inline std::atomic<unsigned long long> geometryRejected{},poseRejected{},muzzleRejected{};
inline std::atomic<uintptr_t> appliedWeapon{};
inline std::atomic<uintptr_t> secondaryWeapon{};inline MotionProbe::TransformAdapter secondaryAdapter{};
inline std::atomic<uintptr_t> accessoryWeapon{};inline MotionProbe::TransformAdapter accessoryAdapter{};
inline std::mutex mutex;
using ElementId=int(*)(void*,const char*);
using ElementMatrix=const float*(*)(void*,int);
using SetElement=void(*)(void*,int,const float*);inline SetElement setLocal{},setWorld{};
using RootMatrix=const float*(*)(void*);inline RootMatrix rootMatrix{};
using CommitHierarchy=int(*)(void*);inline CommitHierarchy commitHierarchy{};
using AimFn=void*(*)(void*,void*);
using SpawnFn=uintptr_t(*)(void*,void*,bool);inline SpawnFn spawnOriginal{};
using BowSpawnFn=uintptr_t(*)(void*,void*);inline BowSpawnFn bowSpawnOriginal{};
using ProjectileOriginFn=void*(*)(void*,void*,unsigned);inline ProjectileOriginFn projectileOriginOriginal{};
inline ElementId elementId{};inline ElementMatrix localMatrix{},worldMatrix{};inline AimFn aimOriginal{};
struct State {uintptr_t player{},fpp{},weapon{},model{};unsigned simulation{};ULONGLONG tick{};float hand[12]{},native[12]{},position[3]{},direction[3]{},holder[12]{};bool valid{},holderApplied{},bound{};unsigned char handIndex{1};int holderIndex{},barrelIndex{-1};WeaponTypes::Kind kind{};float localBarrel[12]{};bool wholeModel{},rootApplied{},accessoryLeft{},aimUtility{};WeaponGrip::Layout grip;WeaponGrip::Grab grab;uintptr_t gripMesh{};WeaponGrip::Hold hold;WeaponProfiles::Entry fit;ArmIkMath::M preview;bool previewing{};uint64_t fitSequence{},fitEpoch{};};
using AccessoryCurrent=bool(*)(State&);inline AccessoryCurrent accessoryCurrent{};
using AccessoryPermission=bool(*)(uintptr_t);inline AccessoryPermission accessoryManaged{},accessoryCanFire{};
inline AccessoryPermission accessoryOwnsLeft{};
using AccessoryUi=bool(*)(float*);inline AccessoryUi accessoryUi{};
inline std::atomic<uint64_t> gripEpoch{1},gripRevision{1};inline std::atomic<bool> supportConsumed{};
inline std::atomic<unsigned long long> gripBinds{},gripFallbacks{},supportFrames{};
inline State state;
inline std::atomic<bool> profilesPending{};inline void(*profilesChanged)(){};
using PrepareFn=bool(*)(const State&);inline PrepareFn prepare{};
inline std::atomic<unsigned long long> preparedFrames{},prepareRejected{};
inline thread_local State shot;
enum class ShotPath {None,Fire,Bow};inline thread_local ShotPath shotPath{};
inline std::atomic<unsigned long long> projectileOrigins{},fireCalls{},bowCalls{},fireTransactions{},bowTransactions{};
inline thread_local bool inTransform{};
inline bool Copy(const void* input,void* out,size_t bytes){SIZE_T n{};return input&&ReadProcessMemory(GetCurrentProcess(),input,out,bytes,&n)&&n==bytes;}
inline bool PlayerIdentity(const MotionProbe::Frame& f){return MotionProbe::LocalPlayer(f.player)&&Read<uintptr_t>(f.player+0x420)==f.fpp&&Read<uintptr_t>(f.fpp)==MotionProbe::gameModule+0x247b848;}
inline bool Owner(const MotionProbe::Frame& f){return PlayerIdentity(f)&&MotionProbe::Equipped(f.fpp,f.weapon);}
inline bool LeftBow(uintptr_t weapon){return Read<uintptr_t>(weapon)==MotionProbe::gameModule+0x273c2b8;}
inline bool Crossbow(uintptr_t weapon){return Read<uintptr_t>(weapon)==MotionProbe::gameModule+0x273d340;}
inline bool FreeGripWeapon(const State& s,const MotionProbe::Frame& f){return ModOptions::On(ModOptions::Key::FreeGrip)&&s.kind==WeaponTypes::Kind::Melee&&s.grip.twoHandedMelee&&s.weapon==f.weapon&&!MotionProbe::SecondaryMelee(f.fpp);}
inline bool Eligible(MotionProbe::Frame& f){
 if(!installed||!MotionProbe::nativeAimEnabled)return false;
 {std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 auto now=GetTickCount64();unsigned hand=LeftBow(f.weapon)?0:1;
 {std::lock_guard guard(mutex);if(FreeGripWeapon(state,f)&&state.hold.valid&&state.hold.epoch==gripEpoch.load())hand=state.hold.owner;}
 return f.tick&&now-f.tick<=100&&(f.valid[hand]||f.gripValid[hand])&&f.controllers.focused&&Owner(f);
}
inline void InvalidateGrip(){WeaponCalibration::Cancel("Weapon calibration cancelled: grip state changed. Release controls.");++gripEpoch;++gripRevision;}
inline WeaponGrip::Layout ReferenceGrips(uintptr_t model,int holder,uintptr_t& mesh,bool melee=false){
 using namespace ArmIkMath;mesh=0;WeaponGrip::Layout fallback;
 auto data=Read<uintptr_t>(model+0x428),resource=Read<uintptr_t>(data+0x38);auto count=Read<unsigned short>(data+0x28);
 if(!count||count>256||holder<0||unsigned(holder)>=count||Read<uintptr_t>(resource)!=engine+0x1bdb3f0)return fallback;
 auto entries=Read<uintptr_t>(Read<uintptr_t>(resource+0x78)+8);if(!entries)return fallback;
 M models[256];int left=-1,rear=-1;bool twoHanded=false;WeaponProfiles::Fingerprint identity;
 for(unsigned i=0;i<count;++i){
  const int parent=Read<short>(entries+i*0xd0+0xc6);char name[80]{};M local,check;
  if(parent< -1||parent>=int(i)||!Copy(reinterpret_cast<void*>(entries+i*0xd0),local.v,48)||!Normalize(local,check)||!Copy(reinterpret_cast<void*>(Read<uintptr_t>(entries+i*0xd0+0x78)),name,sizeof(name)-1))return fallback;
  models[i]=parent>=0?Compose(models[parent],local):local;
  identity.Bone(name,parent,local);
  if(!strcmp(name,"holderl"))left=int(i);if(!strcmp(name,"holder3"))rear=int(i);
  if(!strncmp(name,"wpn_2h",6)||!strncmp(name,"wpn_15h",7))twoHanded=true;
 }
 M inverse,l,r;if(!Inverse(models[holder],inverse))return fallback;
 if(left>=0)l=Compose(inverse,models[left]);if(rear>=0)r=Compose(inverse,models[rear]);
 auto layout=WeaponGrip::Markers(melee&&twoHanded,left>=0?&l:nullptr,rear>=0?&r:nullptr);
 // Native CCompactMesh vC0 returns entry+60: centre.xyz/halfExtent.xyz.
 // Read only visible weapon boxes, excluding generous helper/marker extents.
 float damageLower=INFINITY;
 for(unsigned i=0;i<count;++i){char name[80]{};float box[6];if(!Copy(reinterpret_cast<void*>(Read<uintptr_t>(entries+i*0xd0+0x78)),name,sizeof(name)-1))continue;
  if(!strncmp(name,"dtrailstart",11)||!strncmp(name,"dtrailend",9))damageLower=fminf(damageLower,Pos(Compose(inverse,models[i])).y);
  if(!strncmp(name,"wpn_",4)&&!strstr(name,"physics")&&Copy(reinterpret_cast<void*>(entries+i*0xd0+0x60),box,sizeof(box)))WeaponGrip::AddBox(layout,Compose(inverse,models[i]),{box[0],box[1],box[2]},{box[3],box[4],box[5]});
 }
 WeaponGrip::LimitHandle(layout,damageLower);layout.assetKey=identity.Key();mesh=resource;++gripBinds;return layout;
}
inline bool Bind(uintptr_t object,State& s){
 s.bound=false;
 auto model=Read<uintptr_t>(object+8);if(!model||model!=Read<uintptr_t>(object+0x18))return false;
 // This notification is a no-op on the tested model, so it cannot reapply the
 // unmodified attachment after IControlObject::SetWorldXform returns.
 if(Read<uintptr_t>(Read<uintptr_t>(object+0x10)+0x210)!=MotionProbe::gameModule+0x217ae0)return false;
 auto self=reinterpret_cast<void*>(object);
 s.kind=WeaponTypes::Classify(Read<uintptr_t>(object),MotionProbe::gameModule);if(s.kind==WeaponTypes::Kind::None)return false;
 s.holderIndex=elementId(self,"holder");s.barrelIndex=WeaponTypes::Ranged(s.kind)?elementId(self,LeftBow(object)?"arrow_pose":"barrel"):-1;
 // This SMG's skinned body bones are siblings of holder (not its children).
 // Its native outer root and holder must receive the same calibrated pose.
 s.wholeModel=s.kind==WeaponTypes::Kind::Firearm&&elementId(self,"wpn_1hr_firearm_smg_a_fpp")>=0;
 if(s.holderIndex<0||s.holderIndex>1023||WeaponTypes::Ranged(s.kind)&&(s.barrelIndex<0||s.barrelIndex>1023||s.barrelIndex==s.holderIndex))return false;
 if(!Copy(localMatrix(self,s.holderIndex),s.holder,sizeof(s.holder)))return false;
 if(WeaponTypes::Ranged(s.kind)){float holder[12],barrel[12];if(!Copy(worldMatrix(self,s.holderIndex),holder,sizeof(holder))||!Copy(worldMatrix(self,s.barrelIndex),barrel,sizeof(barrel))||!RelativeWeaponMatrix(holder,barrel,s.localBarrel))return false;}
 const auto resource=Read<uintptr_t>(Read<uintptr_t>(model+0x428)+0x38);
 if(!s.grip.valid||s.gripMesh!=resource){s.fitSequence=0;if(s.hold.valid)++gripRevision;s.hold={};s.grip=ReferenceGrips(model,s.holderIndex,s.gripMesh,s.kind==WeaponTypes::Kind::Melee);if(!s.grip.valid)++gripFallbacks;s.grip.valid=true;s.gripMesh=resource;}
 if(s.kind!=WeaponTypes::Kind::Melee)s.grip.lowered=false,s.grip.primary=ArmIkMath::Identity();
 s.bound=true;return true;
}
inline void Clear(){std::lock_guard guard(mutex);if(state.hold.valid||state.grab.held)++gripRevision;state.hold={};state.grab.Reset(gripEpoch.load());state.valid=false;state.holderApplied=false;state.rootApplied=false;appliedWeapon=0;}
inline void RestoreHolder(const State& s){
 MotionProbe::Frame f;f.player=s.player;f.fpp=s.fpp;f.weapon=s.weapon;
 if((s.holderApplied||s.rootApplied)&&PlayerIdentity(f)&&MotionProbe::WeaponType(s.weapon)&&Read<uintptr_t>(s.weapon+8)==s.model&&Read<uintptr_t>(s.weapon+0x18)==s.model){
  alignas(16) float m[12];if(s.holderApplied){memcpy(m,s.holder,sizeof(m));setLocal(reinterpret_cast<void*>(s.weapon),s.holderIndex,m);}
  if(s.rootApplied){memcpy(m,s.native,sizeof(m));MotionProbe::transformOriginal(reinterpret_cast<void*>(s.weapon+0x10),m);}
 }
}
inline bool RenderContext(){auto global=Read<uintptr_t>(engine+0x19b09c8);auto manager=Read<uintptr_t>(global);return manager&&reinterpret_cast<uintptr_t>(TlsGetValue(Read<DWORD>(manager+8)))==2;}
inline bool ModelIdentity(const State& s){MotionProbe::Frame f;f.player=s.player;f.fpp=s.fpp;return PlayerIdentity(f)&&MotionProbe::WeaponType(s.weapon)&&s.model&&Read<uintptr_t>(s.weapon+8)==s.model&&Read<uintptr_t>(s.weapon+0x18)==s.model;}
inline bool PrepareNative(const State& s){
 if(!ModelIdentity(s)||!RenderContext()||!commitHierarchy)return false;
 auto mesh=Read<uintptr_t>(s.model+0x428),hierarchy=Read<uintptr_t>(mesh+0x20);auto count=Read<unsigned short>(mesh+0x28);
 if(!hierarchy||!count||count>1024||s.holderIndex<0||unsigned(s.holderIndex)>=count||Read<unsigned>(hierarchy+0x10)!=count)return false;
 for(unsigned offset:{0x50u,0x58u,0x60u,0x70u,0x78u,0x80u})if(!Read<uintptr_t>(hierarchy+offset))return false;
 auto element=Read<uintptr_t>(hierarchy+0x78)+s.holderIndex*48;
 if(Read<uintptr_t>(element+0x20)!=hierarchy)return false;
 auto global=Read<uintptr_t>(engine+0x19b09c8),manager=Read<uintptr_t>(global);auto tls=Read<DWORD>(manager+8);
 // The native hierarchy worker (7799f0) evaluates the dirty hierarchy in
 // context 0, then restores its prior TLS value. Context 2 getters deliberately
 // read an already prepared cache. Use that same scope for this one owned
 // hierarchy before either eye; do not drain the global queue or write caches.
 if(!TlsSetValue(tls,nullptr))return false;
 const int result=commitHierarchy(reinterpret_cast<void*>(hierarchy));
 const bool restored=TlsSetValue(tls,reinterpret_cast<void*>(2))!=FALSE;
 return restored&&result==0&&Read<unsigned>(hierarchy+4)==0;
}
inline WeaponAxes Axes(const State& s){return LeftBow(s.weapon)?WeaponAxes::ArrowPlusZ:Read<uintptr_t>(s.weapon)==MotionProbe::gameModule+0x273d340?WeaponAxes::CrossbowPlusY:s.kind==WeaponTypes::Kind::Melee||s.accessoryLeft&&!WeaponTypes::Ranged(s.kind)?WeaponAxes::BladePlusY:WeaponAxes::BarrelMinusX;}
inline unsigned PrimaryHand(const State& s){return s.accessoryLeft||LeftBow(s.weapon)||s.kind==WeaponTypes::Kind::Melee&&MotionProbe::SecondaryMelee(s.fpp)==s.weapon?0:1;}
inline WeaponGrip::Layout LayoutFor(const State& s){auto layout=s.grip;const unsigned hand=PrimaryHand(s);const auto& primary=s.fit.slots[WeaponProfiles::Index(hand,false)];const auto& support=s.fit.slots[WeaponProfiles::Index(hand^1,true)];if(primary.valid){layout.primary=ArmIkMath::InverseRigid(primary.pose);layout.calibratedPrimary=true;}if(support.valid){layout.support=support.pose;layout.hasSupport=layout.calibratedSupport=true;}return layout;}
inline bool FittedGrip(const State& s,unsigned hand){return s.fit.slots[WeaponProfiles::Index(hand,hand!=PrimaryHand(s))].valid;}
inline bool EffectiveHand(State& s,const ArmIkMath::M& placed,const WeaponGrip::Layout& layout){using namespace ArmIkMath;M basis,identity=Identity();WeaponGrip::Layout zero;if(!WeaponGrip::Pose(identity.v,identity.v,WeaponTypes::Ranged(s.kind)?s.localBarrel:nullptr,Axes(s),zero,basis.v))return false;M effective=Compose(placed,InverseRigid(basis));Position(effective,Pos(Compose(placed,layout.primary)));memcpy(s.hand,effective.v,48);return true;}
inline bool PlacedPose(const State& s,float* placed){if(s.previewing){memcpy(placed,s.preview.v,48);return true;}if(s.hold.valid){memcpy(placed,s.hold.pose.v,48);return true;}return WeaponGrip::Pose(s.hand,s.native,WeaponTypes::Ranged(s.kind)?s.localBarrel:nullptr,Axes(s),LayoutFor(s),placed);}
inline WeaponCalibration::Context CalibrationContext(const State& s,const MotionProbe::Frame& f,const ArmIkMath::M& placed){WeaponCalibration::Context c;c.player=s.player;c.weapon=s.weapon;c.model=s.model;c.asset=s.grip.assetKey;c.epoch=gripEpoch.load();c.sequence=f.controllers.sequence;c.now=ControllerMilliseconds();c.primary=PrimaryHand(s);c.placed=placed;c.allowed=MotionProbe::nativeAimEnabled&&f.controllers.focused&&f.tick&&GetTickCount64()>=f.tick&&GetTickCount64()-f.tick<=100;for(unsigned h=0;h<2;++h){const bool aim=h==c.primary&&(WeaponTypes::Ranged(s.kind)||s.aimUtility);c.valid[h]=f.gripValid[h]&&(!aim||f.valid[h]);memcpy(c.driver[h].v,aim?f.world[h]:f.gripWorld[h],48);}return c;}
inline bool SupportValid(const State& s,const MotionProbe::Frame& f){
 const auto now=ControllerMilliseconds();return ModOptions::On(ModOptions::Key::SupportGrip)&&!s.accessoryLeft&&s.handIndex==1&&LayoutFor(s).hasSupport&&!(accessoryOwnsLeft&&accessoryOwnsLeft(f.player))&&!LeftBow(s.weapon)&&!MotionProbe::SecondaryMelee(f.fpp)&&f.gripValid[0]&&f.controllers.buttons.hand[0].active&&f.controllers.buttons.sampledMs&&now>=f.controllers.buttons.sampledMs&&now-f.controllers.buttons.sampledMs<=100&&!f.controllers.buttons.hand[0].menu;
}
inline bool Current(State& out);
inline void ConsumeSupportInput(ControllerButtons& buttons,bool focused,bool vr){
 auto& left=buttons.hand[0];if(!focused||!vr||!left.active||left.squeeze<.35f){supportConsumed=false;return;}
 State s;MotionProbe::Frame f;{std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 if(accessoryOwnsLeft&&accessoryOwnsLeft(f.player)){supportConsumed=false;std::lock_guard guard(mutex);if(state.player==f.player&&state.grab.held){state.grab.held=state.grab.armed=false;++gripRevision;}return;}
 const bool current=Current(s);
 if(MotionProbe::nativeAimEnabled&&current&&s.valid&&SupportValid(s,f)){
  alignas(16) float placed[12];ArmIkMath::M support;
  if(s.grab.held||(left.squeeze>=.65f&&PlacedPose(s,placed)&&WeaponGrip::SupportPose(placed,LayoutFor(s),support)&&ArmIkMath::Length(ArmIkMath::Pos(support)-ArmIkMath::V{f.gripWorld[0][3],f.gripWorld[0][7],f.gripWorld[0][11]})<=ModOptions::Get(ModOptions::Key::SupportRadius)*.01f))supportConsumed=true;
 }
 if(supportConsumed)left.squeeze=0;
}
inline bool Place(State& s,const MotionProbe::Frame& f,bool renderContext=false){
 const bool ranged=WeaponTypes::Ranged(s.kind),aimed=ranged||s.aimUtility;const unsigned first=PrimaryHand(s);s.previewing=false;if(!s.fitSequence||s.fitSequence!=f.controllers.sequence||s.fitEpoch!=gripEpoch.load()){s.fit=WeaponProfiles::Get(s.grip.assetKey);s.fitSequence=f.controllers.sequence;s.fitEpoch=gripEpoch.load();}const auto layout=LayoutFor(s);
 const bool freeHands=FreeGripWeapon(s,f);if(!freeHands&&s.hold.valid){++gripRevision;s.hold={};}
 s.handIndex=freeHands&&s.hold.valid&&s.hold.epoch==gripEpoch.load()?s.hold.owner:first;if(aimed?!f.valid[s.handIndex]:!f.gripValid[s.handIndex]){++poseRejected;return false;}
 memcpy(s.hand,aimed&&s.handIndex==first&&f.valid[s.handIndex]?f.world[s.handIndex]:f.gripWorld[s.handIndex],sizeof(s.hand));s.simulation=f.simulation;s.tick=GetTickCount64();
 alignas(16) float placed[12]{};if(!WeaponGrip::Pose(s.hand,s.native,ranged?s.localBarrel:nullptr,Axes(s),layout,placed)){++poseRejected;return false;}
 const auto& primary=s.fit.slots[WeaponProfiles::Index(first,false)];if(primary.valid){ArmIkMath::M driver;memcpy(driver.v,s.hand,48);const auto fitted=ArmIkMath::Compose(driver,primary.pose);memcpy(placed,fitted.v,48);if(!EffectiveHand(s,fitted,layout))return false;}
 ArmIkMath::M preview;memcpy(preview.v,placed,48);const bool editing=s.weapon==f.weapon&&!s.accessoryLeft&&WeaponCalibration::Frame(CalibrationContext(s,f,preview),f.controllers.buttons,preview);
 const auto inputNow=ControllerMilliseconds();
 const bool fresh=f.controllers.sequence&&f.controllers.buttons.sampledMs&&inputNow>=f.controllers.buttons.sampledMs&&inputNow-f.controllers.buttons.sampledMs<=100&&!f.controllers.buttons.hand[0].menu;
 if(editing){s.hold={};s.grab.held=false;s.handIndex=static_cast<unsigned char>(first);s.previewing=true;s.preview=preview;memcpy(placed,preview.v,48);if(!EffectiveHand(s,preview,layout))return false;}
 else if(freeHands&&fresh){
  using namespace ArmIkMath;M hands[2],initial;memcpy(initial.v,placed,48);bool tracked[2]{};float squeeze[2]{f.controllers.buttons.hand[0].squeeze,f.controllers.buttons.hand[1].squeeze};
  if(ModOptions::Blocked())for(unsigned h=0;h<2;++h)squeeze[h]=s.hold.down[h]?1.f:0.f;
  if(accessoryOwnsLeft&&accessoryOwnsLeft(f.player))squeeze[0]=0;
  for(unsigned h=0;h<2;++h){const bool primary=h==first;tracked[h]=primary?(ranged?f.valid[h]:f.gripValid[h]):f.gripValid[h];if(tracked[h]){WeaponGrip::Layout zero;tracked[h]=WeaponGrip::Pose(primary&&ranged?f.world[h]:f.gripWorld[h],s.native,primary&&ranged?s.localBarrel:nullptr,primary?Axes(s):WeaponAxes::BladePlusY,zero,hands[h].v);}}
  const auto revision=s.hold.revision;if(!s.hold.Update(f.controllers.sequence,gripEpoch.load(),layout,initial,hands,tracked,squeeze,first)){++poseRejected;return false;}
  if(revision!=s.hold.revision)++gripRevision;s.handIndex=static_cast<unsigned char>(s.hold.owner);memcpy(placed,s.hold.pose.v,48);
  // Preserve the established muzzle validation and contact basis even when a
  // newly captured grip is rotated relative to the weapon's original grip.
  M calibration,identity=Identity();WeaponGrip::Layout zero;
  if(!WeaponGrip::Pose(identity.v,identity.v,ranged?s.localBarrel:nullptr,Axes(s),zero,calibration.v))return false;
  M effective=Compose(s.hold.pose,InverseRigid(calibration));Position(effective,Pos(hands[s.handIndex]));memcpy(s.hand,effective.v,48);
  s.grab.held=s.hold.held[0]&&s.hold.held[1];if(s.grab.held){++supportFrames;supportConsumed=true;}
 }else{
  if(s.hold.valid)++gripRevision;s.hold={};
  // Non-two-handed weapons retain the accepted authored support point and
  // original primary hand. Squeezes cannot transfer their ownership.
  ArmIkMath::M support;const bool canGrab=!freeHands&&SupportValid(s,f)&&WeaponGrip::SupportPose(placed,layout,support);
  const auto lp=ArmIkMath::V{f.gripWorld[0][3],f.gripWorld[0][7],f.gripWorld[0][11]},rp=ArmIkMath::V{s.hand[3],s.hand[7],s.hand[11]};
  const bool wasHeld=s.grab.held;s.grab.Update(f.controllers.sequence,gripEpoch.load(),canGrab,ModOptions::Blocked()?(s.grab.held?1.f:0.f):f.controllers.buttons.hand[0].squeeze,canGrab?ArmIkMath::Length(ArmIkMath::Pos(support)-lp):0,ArmIkMath::Length(lp-rp));
  if(s.grab.held){if(!WeaponGrip::Steer(s.hand,placed,layout,f.gripWorld[0])||!PlacedPose(s,placed))s.grab.held=false;else{++supportFrames;supportConsumed=true;}}
  if(wasHeld!=s.grab.held)++gripRevision;
 }
 if(s.wholeModel){MotionProbe::transformOriginal(reinterpret_cast<void*>(s.weapon+0x10),placed);s.rootApplied=true;}
 setWorld(reinterpret_cast<void*>(s.weapon),s.holderIndex,placed);s.holderApplied=true;
 if(ranged){
  float barrel[12];bool available=true;
  // In native context 2, GetElementWorldMatrix returns the previous prepared
  // +58 cache. SetElementWorldMatrix writes the render mesh's +70 hierarchy;
  // RefreshFrame explicitly prepares both eye draws from it. Derive the muzzle
  // from that same committed holder and measured local barrel, not stale +58.
  if(renderContext)ComposeWeaponMatrix(placed,s.localBarrel,barrel);else available=Copy(worldMatrix(reinterpret_cast<void*>(s.weapon),s.barrelIndex),barrel,sizeof(barrel));
  if(!available||!WeaponMuzzle(barrel,s.hand,s.position,s.direction,Axes(s))){++muzzleRejected;RestoreHolder(s);s.holderApplied=false;s.rootApplied=false;return false;}
 }
 else for(unsigned a=0;a<3;++a){s.position[a]=s.hand[a*4+3];s.direction[a]=-s.hand[a*4+2];}
 return true;
}
inline bool Current(State& out){
 MotionProbe::Frame f;if(!Eligible(f))return false;
 std::lock_guard guard(mutex);out=state;
 return out.valid&&out.player==f.player&&out.weapon==f.weapon&&out.model==Read<uintptr_t>(f.weapon+8)&&GetTickCount64()-out.tick<=100&&(!out.hold.valid||out.hold.epoch==gripEpoch.load());
}
inline void Transform(void* control,const void* matrix){
 auto original=MotionProbe::transformOriginal;auto object=reinterpret_cast<uintptr_t>(control)-0x10;
 if(!inTransform&&object==secondaryWeapon.load(std::memory_order_relaxed)&&secondaryAdapter){secondaryAdapter(control,matrix);return;}
 if(!inTransform&&object==accessoryWeapon.load(std::memory_order_relaxed)&&accessoryAdapter){accessoryAdapter(control,matrix);return;}
 // The global native setter also serves world objects. Keep those calls lock
 // free, including when the pilot is disabled.
 if(inTransform||(object!=MotionProbe::localWeapon.load()&&object!=appliedWeapon.load())){original(control,matrix);return;}
 State previous;{std::lock_guard guard(mutex);previous=state;}
 inTransform=true;
 if(previous.weapon)RestoreHolder(previous);
 original(control,matrix);
 if(!MotionProbe::nativeAimEnabled){Clear();inTransform=false;return;}
 MotionProbe::Frame f;
 if(!Eligible(f)||object!=f.weapon){Clear();inTransform=false;return;}
 float native[12]{};State next;if(previous.weapon==object&&previous.model==Read<uintptr_t>(object+8)){next.fit=previous.fit;next.fitSequence=previous.fitSequence;next.fitEpoch=previous.fitEpoch;next.grip=previous.grip;next.grab=previous.grab;next.gripMesh=previous.gripMesh;next.hold=previous.hold;}bool ok=Copy(matrix,native,sizeof(native))&&Bind(object,next);
 if(!ok)++geometryRejected;
 next.weapon=object;next.player=f.player;next.fpp=f.fpp;next.model=Read<uintptr_t>(object+8);next.tick=GetTickCount64();
 memcpy(next.native,native,sizeof(native));if(ok)ok=Place(next,f,RenderContext());
 next.valid=ok;if(!ok&&WeaponCalibration::HandsLive(f.player,f.weapon))WeaponCalibration::Cancel("Weapon calibration cancelled: native weapon pose became unavailable.");{std::lock_guard guard(mutex);state=next;appliedWeapon=ok?object:0;}
 if(ok)++placements;else ++rejections;inTransform=false;
}
// Refresh once after the existing XR sample/base-camera snapshot and before
// either eye. Simulation-only latching kept a moving player's gun one frame
// behind that camera. Both eyes now consume this same published frame pose.
inline void RefreshFrame(){
 // This runs at the existing shared first-eye scene boundary. Keep a saved
 // grip/frozen preview unchanged for BOTH eyes until this point.
 const bool changed=profilesPending.exchange(false);if(changed){WeaponCalibration::Applied();InvalidateGrip();if(profilesChanged)profilesChanged();}
 State s;{std::lock_guard guard(mutex);s=state;}if(changed){s.fitSequence=0;s.hold={};s.grab.Reset(gripEpoch.load());}MotionProbe::Frame f;const bool eligible=Eligible(f);
 inTransform=true;
 const bool same=eligible&&s.bound&&s.weapon==f.weapon&&s.player==f.player&&s.model==Read<uintptr_t>(f.weapon+8)&&ModelIdentity(s);
 if(!same||!eligible){
  if(s.hold.valid||s.grab.held)++gripRevision;
  if(s.holderApplied||s.rootApplied){RestoreHolder(s);if(prepare)prepare(s);}s={};
 }
 if(eligible){
  if(!same){s.weapon=f.weapon;s.player=f.player;s.fpp=f.fpp;s.model=Read<uintptr_t>(f.weapon+8);s.valid=Bind(f.weapon,s);}
  else s.valid=true;
  // Refresh from the equipped model even when animation/root callbacks have
  // stopped. Reusing only a <100ms valid State made idle weapons self-disable.
  // A complete-model attachment has replaced the root; keep its saved native
  // input until the next native root callback, rather than adopting our own pose.
  if(rootMatrix&&(!same||!s.wholeModel))s.valid=s.valid&&Copy(rootMatrix(reinterpret_cast<void*>(f.weapon+0x10)),s.native,sizeof(s.native));
  if(s.valid)s.valid=Place(s,f,true);
  if(s.valid&&prepare){
   s.valid=prepare(s);float actual[12],expected[12];
   if(s.valid)s.valid=Copy(worldMatrix(reinterpret_cast<void*>(s.weapon),s.holderIndex),actual,sizeof(actual))&&PlacedPose(s,expected);
   if(s.valid)for(unsigned i=0;i<12;++i)s.valid=s.valid&&std::isfinite(actual[i])&&fabsf(actual[i]-expected[i])<.003f;
   if(s.valid)++preparedFrames;else ++prepareRejected;
  }
  if(s.valid&&WeaponTypes::Ranged(s.kind)&&prepare){float actual[12];s.valid=Copy(worldMatrix(reinterpret_cast<void*>(s.weapon),s.barrelIndex),actual,sizeof(actual))&&WeaponMuzzle(actual,s.hand,s.position,s.direction,Axes(s));}
  if(!s.valid&&WeaponCalibration::HandsLive(f.player,f.weapon))WeaponCalibration::Cancel("Weapon calibration cancelled: native weapon pose became unavailable.");
  if(!s.valid&&(s.holderApplied||s.rootApplied)){RestoreHolder(s);if(prepare)prepare(s);s.holderApplied=false;s.rootApplied=false;}
 }
 {std::lock_guard guard(mutex);state=s;appliedWeapon=s.holderApplied?s.weapon:0;}inTransform=false;
}
inline bool Position(uintptr_t player,uintptr_t caller,void* output){
 if(shotPath==ShotPath::None||!output)return false;
 if(caller!=MotionProbe::gameModule+(shotPath==ShotPath::Bow?0x159a0cf:0x159b0bb))return false;
 if(!shot.valid||shot.player!=player)return false;
 memcpy(output,shot.position,sizeof(shot.position));++shots;return true;
}
inline bool Direction(uintptr_t controller,uintptr_t caller,void* output){
 if(!output||(caller!=MotionProbe::gameModule+0x159b11e&&caller!=MotionProbe::gameModule+0x15202ea)||!shot.valid||shotPath!=ShotPath::Fire||!WeaponTypes::Ranged(shot.kind)||Read<uintptr_t>(controller+8)!=shot.player||Read<unsigned>(controller+0x1f8)!=(shot.accessoryLeft?1u:0u))return false;
 memcpy(output,shot.direction,sizeof(shot.direction));++directions;return true;
}
inline bool ProjectileOrigin(uintptr_t player,uintptr_t caller,unsigned index,void* output){
 if(!output||shotPath==ShotPath::None||!shot.valid||shot.player!=player||index>1||index!=(shotPath==ShotPath::Bow||shot.accessoryLeft?1u:0u)||Read<uintptr_t>(shot.fpp+0x888+index*8)!=shot.weapon)return false;
 const uintptr_t expected=MotionProbe::gameModule+(shotPath==ShotPath::Bow?0x159a0ee:0x159afe0);
 if(caller!=expected)return false;
 memcpy(output,shot.position,sizeof(shot.position));++projectileOrigins;return true;
}
inline void* ProjectileOriginHook(void* player,void* output,unsigned index){
 const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=projectileOriginOriginal(player,output,index);
 ProjectileOrigin(reinterpret_cast<uintptr_t>(player),caller,index,output);return result;
}
inline bool BowDirection(uintptr_t player,uintptr_t caller,void* output){
 if(!output||shotPath!=ShotPath::Bow||caller!=MotionProbe::gameModule+0x1e4c0ca||!shot.valid||!LeftBow(shot.weapon)||shot.player!=player)return false;
 memcpy(output,shot.direction,sizeof(shot.direction));++directions;return true;
}
inline void* Aim(void* controller,void* output){
 auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=aimOriginal(controller,output);
 Direction(reinterpret_cast<uintptr_t>(controller),caller,output);
 return result;
}
inline uintptr_t Spawn(void* controller,void* target,bool flag){
 const auto owner=Read<uintptr_t>(reinterpret_cast<uintptr_t>(controller)+8);const unsigned index=Read<unsigned>(reinterpret_cast<uintptr_t>(controller)+0x1f8);
 if(index==1&&accessoryManaged&&accessoryManaged(owner)&&accessoryCanFire&&!accessoryCanFire(owner))return 0;
 ++fireCalls;State previous=shot;auto previousPath=shotPath;shot={};shotPath=ShotPath::Fire;State s;auto c=reinterpret_cast<uintptr_t>(controller);
 // Explicit target-directed shots have a different native trajectory path.
 // Restore native placement for those instead of presenting false alignment.
 float targetPoint[3]{},sentinel[3]{};
 bool ordinary=!target&&Copy(reinterpret_cast<void*>(c+0x80),targetPoint,sizeof(targetPoint))&&Copy(reinterpret_cast<void*>(MotionProbe::gameModule+0x2a80a50),sentinel,sizeof(sentinel));
 for(unsigned i=0;i<3;++i)ordinary=ordinary&&std::isfinite(targetPoint[i])&&targetPoint[i]==sentinel[i];
 const bool current=index==1?accessoryCurrent&&accessoryCurrent(s):Current(s);
 if(ordinary&&current&&(s.kind==WeaponTypes::Kind::Firearm||Crossbow(s.weapon))&&Read<uintptr_t>(c+8)==s.player&&index==(s.accessoryLeft?1u:0u)){shot=s;++fireTransactions;}
 else {
  {std::lock_guard guard(mutex);s=state;}
  MotionProbe::Frame f;f.player=s.player;f.fpp=s.fpp;f.weapon=s.weapon;
  if(index==0&&s.valid&&Read<uintptr_t>(c+8)==s.player&&Owner(f)&&s.model==Read<uintptr_t>(s.weapon+8)){
   RestoreHolder(s);Clear();
  }
 }
 auto result=spawnOriginal(controller,target,flag);shot=previous;shotPath=previousPath;return result;
}
inline uintptr_t SpawnBow(void* controller,void* target){
 ++bowCalls;State previous=shot;auto previousPath=shotPath;shot={};shotPath=ShotPath::Bow;State s;const auto c=reinterpret_cast<uintptr_t>(controller);
 if(!target&&Current(s)&&LeftBow(s.weapon)&&Read<uintptr_t>(c+8)==s.player&&Read<uintptr_t>(c)==MotionProbe::gameModule+0x293acb0){shot=s;++bowTransactions;}
 else{{std::lock_guard guard(mutex);s=state;}if(s.valid&&LeftBow(s.weapon)&&Read<uintptr_t>(c+8)==s.player){RestoreHolder(s);Clear();}}
 auto result=bowSpawnOriginal(controller,target);shot=previous;shotPath=previousPath;return result;
}
inline bool AimForUi(float* local){
 if(accessoryUi&&accessoryUi(local))return true;
 State s;const bool accessory=accessoryCurrent&&accessoryCurrent(s);if(!(accessory&&WeaponTypes::Ranged(s.kind))&&(!Current(s)||!WeaponTypes::Ranged(s.kind)))return false;MotionProbe::Frame f;{std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 for(unsigned a=0;a<3;++a){local[a]=0;for(unsigned b=0;b<3;++b)local[a]+=f.base[b*4+a]*s.direction[b];}return true;
}
inline void Toggle(){if(!installed){fprintf(logFile,"Weapon aiming unavailable: native guards not installed\n");return;}InvalidateGrip();MotionProbe::nativeAimEnabled=!MotionProbe::nativeAimEnabled.load();fprintf(logFile,"F3 weapon motion attachment=%u (bow left; other weapons right; native holder/muzzle)\n",MotionProbe::nativeAimEnabled.load());fflush(logFile);}
inline void Report(){State s;bool active=Current(s);fprintf(logFile,"Reference weapon size=1 grips=%llu fallback=%llu supportFrames=%llu lowerGrip=%u supportAvailable=%u supportHeld=%u revision=%llu\n",gripBinds.load(),gripFallbacks.load(),supportFrames.load(),s.grip.lowered,s.grip.hasSupport,s.grab.held,gripRevision.load());fprintf(logFile,"Free weapon grips owner=%u heldL=%u heldR=%u boxes=%u captureRevision=%llu\n",s.hold.owner,s.hold.held[0],s.hold.held[1],s.grip.boxes,s.hold.revision);fprintf(logFile,"Weapon aim installed=%u enabled=%u active=%u placements=%llu shotOrigins=%llu directions=%llu rejected=%llu geometry=%llu pose=%llu muzzle=%llu kind=%u holder=%d barrel=%d prepared=%llu prepareRejected=%llu hand=%u wholeModel=%u projectileOrigins=%llu fireCalls=%llu bowCalls=%llu fireTransactions=%llu bowTransactions=%llu\n",installed.load(),MotionProbe::nativeAimEnabled.load(),active,placements.load(),shots.load(),directions.load(),rejections.load(),geometryRejected.load(),poseRejected.load(),muzzleRejected.load(),unsigned(s.kind),s.holderIndex,s.barrelIndex,preparedFrames.load(),prepareRejected.load(),unsigned(s.handIndex),unsigned(s.wholeModel),projectileOrigins.load(),fireCalls.load(),bowCalls.load(),fireTransactions.load(),bowTransactions.load());}
inline void Install(){
 if(!MotionProbe::installed)return;
 struct Guard{uintptr_t address;const char* bytes;unsigned size;};
 Guard guards[]={
 {MotionProbe::gameModule+0x14fff00,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x50",15},
 {engine+0x6a7e30,"\x48\x8b\x49\x08\x48\x85\xc9",7},
 {engine+0x6a8010,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x20",15},
 {MotionProbe::gameModule+0x1599f70,"\x40\x55\x41\x54\x41\x56\x41\x57\x48\x8d\xac\x24\x68\xfe\xff\xff",16},
 {MotionProbe::gameModule+0x1e4c0b0,"\x40\x53\x48\x83\xec\x20\x48\x8b\x49\x08\x48\x8b\xda\x48\x81\xc1\xb0\x01\x00\x00\x48\x8b\x01\xff\x50\x50",26},
 {MotionProbe::gameModule+0x159a0c8,"\x4c\x8b\x01\x41\xff\x50\x58",7},
 {MotionProbe::gameModule+0xf9b1b0,"\x4c\x8b\xdc\x53\x55\x41\x54\x41\x55\x41\x56\x41\x57\x48\x81\xec\xa8\x00\x00\x00",20}};
 for(auto& g:guards)if(memcmp(reinterpret_cast<void*>(g.address),g.bytes,g.size)){fprintf(logFile,"Rifle signature rejected at %p\n",reinterpret_cast<void*>(g.address));return;}
 auto module=GetModuleHandleW(L"engine_x64_rwdi.dll");
 elementId=reinterpret_cast<ElementId>(GetProcAddress(module,"?GetElementID@IModelObject@@UEBAHPEBD@Z"));
 localMatrix=reinterpret_cast<ElementMatrix>(GetProcAddress(module,"?GetElementLocalMatrix@IModelObject@@UEBAAEBVmtx34@@H@Z"));
 worldMatrix=reinterpret_cast<ElementMatrix>(GetProcAddress(module,"?GetElementWorldMatrix@IModelObject@@UEBAAEBVmtx34@@H@Z"));
 setLocal=reinterpret_cast<SetElement>(GetProcAddress(module,"?SetElementLocalMatrix@IModelObject@@UEAAXHAEBVmtx34@@@Z"));
 setWorld=reinterpret_cast<SetElement>(GetProcAddress(module,"?SetElementWorldMatrix@IModelObject@@UEAAXHAEBVmtx34@@@Z"));
 rootMatrix=reinterpret_cast<RootMatrix>(GetProcAddress(module,"?GetWorldXform@IControlObject@@QEBAAEBVmtx34@@XZ"));
 if(reinterpret_cast<uintptr_t>(rootMatrix)!=engine+0x6ad3d0||memcmp(reinterpret_cast<void*>(engine+0x6ad3d0),"\x48\x8b\x41\x08\x48\x8b\x88\x48\x01\x00\x00",11))return;
 if(memcmp(reinterpret_cast<void*>(engine+0x79b4b0),"\x40\x53\x48\x81\xec\xf0\x00\x00\x00\x8b\x41\x04\x48\x8b\xd9",15))return;
 commitHierarchy=reinterpret_cast<CommitHierarchy>(engine+0x79b4b0);prepare=&PrepareNative;
 if(reinterpret_cast<uintptr_t>(elementId)!=engine+0x6a7e30||reinterpret_cast<uintptr_t>(localMatrix)!=engine+0x6a8010||reinterpret_cast<uintptr_t>(worldMatrix)!=engine+0x6a8960)return;
 if(reinterpret_cast<uintptr_t>(setLocal)!=engine+0x6c60d0||reinterpret_cast<uintptr_t>(setWorld)!=engine+0x6c62e0||memcmp(reinterpret_cast<void*>(engine+0x6c62e0),"\x48\x89\x5c\x24\x08\x48\x89\x6c\x24\x10\x48\x89\x74\x24\x18",15))return;
 auto address=reinterpret_cast<void*>(guards[0].address);auto spawn=reinterpret_cast<void*>(MotionProbe::gameModule+0x159af20);
 if(memcmp(spawn,"\x44\x88\x44\x24\x18\x48\x89\x54\x24\x10\x55\x41\x54\x41\x57",15))return;
 if(Read<uintptr_t>(MotionProbe::gameModule+0x293acb0+0x370)!=MotionProbe::gameModule+0x1e4c0b0||Read<uintptr_t>(MotionProbe::gameModule+0x293acb0+0x478)!=MotionProbe::gameModule+0x221700)return;
 struct Hook {void* address;void* replacement;void** original;};Hook hooks[]={{address,reinterpret_cast<void*>(&Aim),reinterpret_cast<void**>(&aimOriginal)},{spawn,reinterpret_cast<void*>(&Spawn),reinterpret_cast<void**>(&spawnOriginal)},{reinterpret_cast<void*>(guards[3].address),reinterpret_cast<void*>(&SpawnBow),reinterpret_cast<void**>(&bowSpawnOriginal)},{reinterpret_cast<void*>(guards[6].address),reinterpret_cast<void*>(&ProjectileOriginHook),reinterpret_cast<void**>(&projectileOriginOriginal)}};
 unsigned created=0;bool ok=true;for(auto h:hooks){if(MH_CreateHook(h.address,h.replacement,h.original)!=MH_OK){ok=false;break;}++created;}
 if(ok)for(auto h:hooks)if(MH_QueueEnableHook(h.address)!=MH_OK){ok=false;break;}if(ok)ok=MH_ApplyQueued()==MH_OK;
 if(!ok){for(unsigned i=0;i<created;++i){MH_DisableHook(hooks[i].address);MH_RemoveHook(hooks[i].address);}return;}
 MotionProbe::transformAdapter=&Transform;MotionProbe::positionAdapter=&Position;MotionProbe::directionAdapter=&BowDirection;installed=true;
}
}
