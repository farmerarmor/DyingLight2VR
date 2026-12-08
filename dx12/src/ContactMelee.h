#pragma once
#include "NativeContact.h"
#include "NativeWorldContact.h"

// True contact damage, ON after guarded installation. The same grip geometry
// remains the target for future wrist/elbow IK. Never starts native attacks.
namespace ContactMelee {
inline std::atomic<bool> installed{},enabled{},faulted{};inline std::atomic<uint64_t> epoch{1};
inline std::mutex mutex;inline std::atomic_flag running=ATOMIC_FLAG_INIT;
struct Blade {ContactSweep::Edge edge;ContactSweep::Motion motion;uintptr_t weapon{},model{};float scale{};bool valid{};};
struct Shape {uintptr_t weapon{},model{};float scale{},points[2][3]{};bool valid{};uint64_t revision{};};inline Shape shapes[2];
struct Frame {uintptr_t player{},fpp{},weapon{},item{};uint64_t tick{},epoch{},sequence{};int64_t time{};Blade blades[2];bool valid{};};inline Frame latest;
// Suppress the normal animated hit path only after contact queries have
// actually run for this owner/epoch. An unready pilot must leave it available.
inline Frame ready;
// Only the simulation consumer touches this state. Key/scene callbacks merely
// advance the epoch; no contact lock is held while any native code is called.
struct History {Frame previous;ContactSweep::Ledger ledger[2],worldLedger[2];uint64_t consumed{};};inline History history;
inline std::atomic<unsigned long long> published{},updates{},queries{},contacts{},applied{},seeded{},rejected{},wrongThread{},suppressed{},faults{};
inline std::atomic<unsigned long long> ownerRejected{},queryRejected{},targetRejected{};inline std::atomic<uintptr_t> lastContext{UINTPTR_MAX};inline std::atomic<DWORD> lastThread{};
inline std::atomic<unsigned long long> worldQueries{},worldContacts{},worldImpacts{},genericContacts{};
struct Event {uint64_t tick{},entity{};int hand{},part{},shape{};float point[3]{},speed{},fraction{};unsigned char result[3]{};};
inline Event events[32];inline unsigned eventCount{};inline std::mutex eventMutex;
inline void Invalidate(){++epoch;}
inline void Unready(){std::lock_guard guard(mutex);ready={};}
inline bool Geometry(const NativeRifle::State& s,Shape& shape,Blade& blade){
 blade={};float nativeScale;if(!WeaponRigidScale(s.hand,s.native,nativeScale)||!NativeRifle::ModelIdentity(s)||!s.holderApplied)return false;const float scale=1;
 const auto revision=NativeRifle::gripRevision.load();if(!shape.valid||shape.weapon!=s.weapon||shape.model!=s.model||fabsf(shape.scale-scale)>=.001f||shape.revision!=revision){
  shape={};MeleeSource::Pose p;if(!MeleeSource::WeaponPose(s,p))return false;
  shape.weapon=s.weapon;shape.model=s.model;shape.scale=scale;shape.revision=revision;
  for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b){shape.points[0][a]+=s.hand[b*4+a]*(2*p.center[b]-p.tip[b]-s.hand[b*4+3]);shape.points[1][a]+=s.hand[b*4+a]*(p.tip[b]-s.hand[b*4+3]);}
  shape.valid=true;
 }
 blade.weapon=s.weapon;blade.model=s.model;blade.scale=scale;
 for(unsigned a=0;a<3;++a){blade.edge.back[a]=blade.edge.tip[a]=s.hand[a*4+3];for(unsigned b=0;b<3;++b){blade.edge.back[a]+=s.hand[a*4+b]*shape.points[0][b];blade.edge.tip[a]+=s.hand[a*4+b]*shape.points[1][b];}blade.edge.grip[a]=s.hand[a*4+3];blade.edge.up[a]=s.hand[a*4+1];blade.edge.right[a]=s.hand[a*4];blade.edge.forward[a]=-s.hand[a*4+2];}
 return blade.valid=ContactSweep::Valid(blade.edge);
}
inline bool RawMotion(const ControllerPose& grip,const Shape& shape,ContactSweep::Motion& motion,const float* rawWorld=nullptr,const ContactSweep::Edge* edge=nullptr){
 motion={};XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};location.pose=grip.pose;location.locationFlags=grip.flags;
 if(!shape.valid||!grip.active||!grip.valid||!XrControllers::Usable(location))return false;
 const auto& q=grip.pose.orientation;float quaternion[]{q.x,q.y,q.z,q.w},rotation[9];QMatrix(quaternion,rotation);
 const float position[]{grip.pose.position.x,grip.pose.position.y,grip.pose.position.z};
 float points[2][3];memcpy(points,shape.points,sizeof(points));
 // Express the actual two-hand-steered blade in the raw controller's frame,
 // then reconstruct in OpenXR LOCAL space. Stick/head motion adds no speed.
 if(rawWorld&&edge){ArmIkMath::M raw,check;memcpy(raw.v,rawWorld,48);if(!ArmIkMath::Rigid(raw,check))return false;for(unsigned p=0;p<2;++p)for(unsigned a=0;a<3;++a){points[p][a]=0;for(unsigned b=0;b<3;++b)points[p][a]+=rawWorld[b*4+a]*((p?edge->tip[b]:edge->back[b])-rawWorld[b*4+3]);}}
 for(unsigned a=0;a<3;++a){motion.back[a]=motion.tip[a]=position[a];for(unsigned b=0;b<3;++b){motion.back[a]+=rotation[a*3+b]*points[0][b];motion.tip[a]+=rotation[a*3+b]*points[1][b];}}
 return motion.valid=true;
}
inline bool Fresh(const Frame& f,uint64_t now){return f.valid&&f.tick&&now>=f.tick&&now-f.tick<=100&&f.epoch==epoch.load();}
inline void Publish(){
 if((!enabled&&!ModCalibration::swing)||faulted)return;
 MotionProbe::Frame f;{std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 const auto now=GetTickCount64(),inputNow=ControllerMilliseconds();Frame next;next.epoch=epoch.load();
 const bool eligible=installed&&(!ModOptions::Blocked()||ModCalibration::swing)&&MotionProbe::nativeAimEnabled&&!MapPanel::visible&&f.tick&&now>=f.tick&&now-f.tick<=100&&f.controllers.focused&&f.controllers.sequence&&f.controllers.buttons.sampledMs&&inputNow>=f.controllers.buttons.sampledMs&&inputNow-f.controllers.buttons.sampledMs<=100&&!f.controllers.buttons.hand[0].menu&&NativeRifle::Owner(f)&&Read<uintptr_t>(f.fpp+0x40)==f.player&&Read<uintptr_t>(f.fpp+0x888)==f.weapon&&WeaponTypes::Classify(Read<uintptr_t>(f.weapon),MotionProbe::gameModule)==WeaponTypes::Kind::Melee;
 if(eligible){
  const auto secondary=MotionProbe::SecondaryMelee(f.fpp);const bool brokenPair=Read<uintptr_t>(f.weapon)==MotionProbe::gameModule+0x273b388&&Read<uintptr_t>(f.weapon+0x640)&&!secondary;
  if(!brokenPair){
   next.player=f.player;next.fpp=f.fpp;next.weapon=f.weapon;next.item=Read<uintptr_t>(f.player+0x2880);next.tick=f.tick;next.sequence=f.controllers.sequence;next.time=f.controllers.time;
   NativeRifle::State s;if(NativeRifle::Current(s)&&f.gripValid[s.handIndex]&&s.player==f.player&&s.fpp==f.fpp&&s.weapon==f.weapon&&s.simulation==f.simulation)Geometry(s,shapes[s.handIndex],next.blades[s.handIndex]);
   MotionProbe::Frame left;if(f.gripValid[0]&&secondary&&NativeClaw::Frame(left)){std::lock_guard guard(NativeClaw::mutex);s=NativeClaw::state;if(s.player==f.player&&s.fpp==f.fpp&&s.weapon==secondary&&s.simulation==f.simulation)Geometry(s,shapes[0],next.blades[0]);}
   for(unsigned hand=0;hand<2;++hand)if(next.blades[hand].valid)next.blades[hand].valid=RawMotion(f.controllers.grip[hand],shapes[hand],next.blades[hand].motion,(f.rawGripValid[hand]?f.rawGripWorld[hand]:f.gripWorld[hand]),&next.blades[hand].edge);
   next.valid=next.blades[0].valid||next.blades[1].valid;
  }
 }
 {std::lock_guard guard(mutex);static uint64_t gripRevision{};const auto revision=NativeRifle::gripRevision.load();if(gripRevision!=revision){next.epoch=++epoch;gripRevision=revision;}
  // Even a one-frame tracking/focus/eligibility gap breaks the sweep. Do not
  // bridge it merely because the last good pose is still under 100ms old.
  if(!next.valid||latest.valid&&(latest.blades[0].valid!=next.blades[0].valid||latest.blades[1].valid!=next.blades[1].valid))next.epoch=++epoch;
  latest=next;if(!next.valid)ready={};
 }if(next.valid)++published;
}
inline bool SameBlade(const Blade& a,const Blade& b){return a.valid&&b.valid&&a.weapon==b.weapon&&a.model==b.model&&fabsf(a.scale-b.scale)<.001f;}
inline bool Alive(const Frame& f,const NativeContact::Owner& o,uint64_t now){
 return enabled&&!faulted&&!ModOptions::Blocked()&&MotionProbe::nativeAimEnabled&&!MapPanel::visible&&Fresh(f,now)&&Read<uintptr_t>(f.fpp+0x888)==f.weapon&&Read<uintptr_t>(f.player+0x2880)==f.item&&Read<uintptr_t>(f.player+0x38c8)==o.tools;
}
inline void Fail(){faulted=true;enabled=false;Invalidate();++faults;}
// Isolate SEH in leaves without C++ destructors. A native contract fault stops
// this pilot for the process; it cannot establish that engine state recovered.
inline bool QuerySafe(const NativeContact::Owner& o,const ContactSweep::Quad* q,const ContactSweep::Edge& e,NativeContact::Hit* hits,unsigned& count){
 __try{return NativeContact::Query(o,q,e,hits,count);}__except(EXCEPTION_EXECUTE_HANDLER){Fail();return false;}
}
inline bool ApplySafe(const NativeContact::Owner& o,const NativeContact::Hit& hit,NativeContact::Result& result,float fraction){
 __try{return NativeContact::Apply(o,hit,result,fraction);}__except(EXCEPTION_EXECUTE_HANDLER){Fail();return false;}
}
inline bool WorldQuerySafe(const NativeContact::Owner& o,const float* start,const float* end,NativeWorldContact::Collision& c,float* point){
 __try{return NativeWorldContact::Query(o,start,end,c,point);}__except(EXCEPTION_EXECUTE_HANDLER){Fail();return false;}
}
inline bool WorldImpactSafe(const NativeContact::Owner& o,uintptr_t weapon,const NativeWorldContact::Collision& c,const float* point){
 __try{return NativeWorldContact::Apply(o,weapon,c,point);}__except(EXCEPTION_EXECUTE_HANDLER){Fail();return false;}
}
inline void World(const NativeContact::Owner& o,const Frame& f,const Frame& previous,unsigned hand,bool initial,const NativeContact::Hit* nativeHits,unsigned count,uint64_t now){
 if(!NativeWorldContact::installed)return;const auto& b=f.blades[hand];const auto& old=initial?b:previous.blades[hand];auto& ledger=history.worldLedger[hand];
 float starts[4][3],ends[4][3];for(unsigned a=0;a<3;++a){for(unsigned i=0;i<3;++i){const float t=float(i)*.5f;starts[i][a]=(1-t)*old.edge.back[a]+t*old.edge.tip[a];ends[i][a]=(1-t)*b.edge.back[a]+t*b.edge.tip[a];}starts[3][a]=b.edge.back[a];ends[3][a]=b.edge.tip[a];}
 for(unsigned i=0;i<4;++i){
  if(!Alive(f,o,GetTickCount64()))return;NativeWorldContact::Collision collision;float point[3];++worldQueries;
  if(!WorldQuerySafe(o,starts[i],ends[i],collision,point))continue;
  uintptr_t entity;if(!NativeWorldContact::Owner(o,collision,entity))continue;
  // Generic object's damage and its material impact are separate native
  // consumers. Suppress the world response only for handled body contacts.
  bool handled=false;for(unsigned j=0;j<count;++j){NativeContact::Target t;if(NativeContact::TargetContext(o,nativeHits[j],t)&&t.entity==entity&&Read<uintptr_t>(t.component)==MotionProbe::gameModule+0x2b945b8){handled=true;break;}}if(handled)continue;
  ++worldContacts;if(!ledger.Touch(collision.component,collision.material,0,now,initial))continue;
  if(Alive(f,o,GetTickCount64())&&WorldImpactSafe(o,b.weapon,collision,point))++worldImpacts;
 }
}
inline void Process(uintptr_t controller,uint64_t now){
 Frame f;{std::lock_guard guard(mutex);f=latest;}
 if(Read<uintptr_t>(controller)!=MotionProbe::gameModule+0x2932978||Read<uintptr_t>(controller+8)!=f.player)return;
 if(ModCalibration::swing&&Fresh(f,now)&&MotionProbe::nativeAimEnabled&&!MapPanel::visible){const auto& previous=history.previous;if(Fresh(previous,now)&&previous.player==f.player&&previous.weapon==f.weapon)for(unsigned h=0;h<2;++h)if(f.blades[h].valid&&previous.blades[h].valid)ModCalibration::ObserveSwing(ContactSweep::Speed(f.blades[h].edge,previous.blades[h].motion,f.blades[h].motion,previous.time,f.time,f.blades[h].edge.tip));history.previous=f;history.consumed=f.sequence;Unready();return;}
 if(ModOptions::Blocked()||!enabled||faulted||!MotionProbe::nativeAimEnabled||MapPanel::visible||!Fresh(f,now)){history={};Unready();return;}
 if(f.sequence==history.consumed)return;++updates;
 NativeContact::Owner owner;if(!NativeContact::OwnerContext(f.player,f.fpp,f.weapon,owner)||owner.item!=f.item+0x40){history={};Unready();++ownerRejected;++rejected;return;}
 const auto& p=history.previous;
 bool seed=!Fresh(p,now)||p.player!=f.player||p.fpp!=f.fpp||p.weapon!=f.weapon||p.item!=f.item||f.sequence<=history.consumed;
 if(seed){for(auto& ledger:history.ledger)ledger.Reset();for(auto& ledger:history.worldLedger)ledger.Reset();}
 bool processed=false;for(unsigned hand=0;hand<2;++hand){
  const auto& b=f.blades[hand];auto& ledger=history.ledger[hand];if(!b.valid){ledger.Reset();history.worldLedger[hand].Reset();continue;}
  bool initial=seed||!SameBlade(p.blades[hand],b);if(initial){ledger.Reset();history.worldLedger[hand].Reset();}ContactSweep::Quad quads[3];
  if(!ContactSweep::Build(initial?b.edge:p.blades[hand].edge,b.edge,quads)){initial=true;ledger.Reset();history.worldLedger[hand].Reset();if(!ContactSweep::Build(b.edge,b.edge,quads))continue;}
  if(!Alive(f,owner,GetTickCount64()))break;
  NativeContact::Hit hits[128];unsigned n{};++queries;
  if(!QuerySafe(owner,quads,b.edge,hits,n)){ledger.Reset();++queryRejected;++rejected;history.previous={};Unready();return;}processed=true;
  for(unsigned i=0;i<n;++i){
   NativeContact::Target target;if(!NativeContact::TargetContext(owner,hits[i],target)){++targetRejected;continue;}
   float distance=0;for(unsigned a=0;a<3;++a){const float d=hits[i].point[a]-b.edge.grip[a];distance+=d*d;}if(!std::isfinite(distance)||distance>16.f)continue;
   ++contacts;if(hits[i].part==-1)++genericContacts;if(initial)++seeded;
   if(!ledger.Touch(target.handle,hits[i].part,hits[i].shape,now,initial))continue;
   if(!Alive(f,owner,GetTickCount64()))break;
   alignas(16) NativeContact::Result result;
   const float speed=ContactSweep::Speed(b.edge,p.blades[hand].motion,b.motion,p.time,f.time,hits[i].point),fraction=ContactSweep::DamageFraction(speed);
   if(ApplySafe(owner,hits[i],result,fraction)){
    ++applied;std::lock_guard guard(eventMutex);if(eventCount<32){auto& e=events[eventCount++];e.tick=now;e.entity=target.handle;e.hand=hand;e.part=hits[i].part;e.shape=hits[i].shape;e.speed=speed;e.fraction=fraction;memcpy(e.point,hits[i].point,12);memcpy(e.result,result.bytes,3);}
   }
   if(faulted)break;
  }
  if(!faulted)World(owner,f,p,hand,initial,hits,n,now);
 }
 {std::lock_guard guard(mutex);ready=processed&&Alive(f,owner,GetTickCount64())?f:Frame{};}
 history.previous=f;history.consumed=f.sequence;
}
inline void Tick(uintptr_t controller,float dt){
 if((!enabled&&!ModCalibration::swing)||faulted)return;
 // This detour is shared with NPC controllers. Reject them before TLS reads,
 // pose locks or native scratch work; the disabled path is one atomic check.
 if(Read<uintptr_t>(controller)!=MotionProbe::gameModule+0x2932978||!MotionProbe::LocalPlayer(Read<uintptr_t>(controller+8)))return;
 if(!std::isfinite(dt)||dt<=0||dt>.1f)return;
 const auto context=NativeContact::ThreadContext();lastContext=context;lastThread=GetCurrentThreadId();
 if(context!=1){++wrongThread;Unready();return;}
 if(running.test_and_set(std::memory_order_acquire))return;
 Process(controller,GetTickCount64());running.clear(std::memory_order_release);
}
inline bool Gate(uintptr_t player,uintptr_t provider,uintptr_t state,uintptr_t caller){
 const bool blocked=ModOptions::Blocked();if((!enabled&&!blocked)||faulted||!MotionProbe::nativeAimEnabled||MapPanel::visible||!NativeContact::SimulationThread())return false;
 const auto g=MotionProbe::gameModule,c=provider>=0x40?provider-0x40:0;
 if((caller!=g+0x15e3098&&caller!=g+0x15e3228)||Read<uintptr_t>(c)!=g+0x2932978||Read<uintptr_t>(c+8)!=player||state!=c+0x41c)return false;
 if(blocked){MotionProbe::Frame live;{std::lock_guard lock(MotionProbe::mutex);live=MotionProbe::latest;}const auto now=GetTickCount64();if(live.player==player&&NativeRifle::PlayerIdentity(live)&&live.tick&&now>=live.tick&&now-live.tick<=100){++suppressed;return true;}return false;}
 Frame f,r;{std::lock_guard guard(mutex);f=latest;r=ready;}
 const auto now=GetTickCount64();
 if(player!=f.player||!Fresh(f,now)||!Fresh(r,now)||r.player!=f.player||r.fpp!=f.fpp||r.weapon!=f.weapon||r.item!=f.item||Read<uintptr_t>(f.fpp+0x888)!=f.weapon||Read<uintptr_t>(f.player+0x2880)!=f.item)return false;
 ++suppressed;return true;
}
inline void Toggle(){
 if(!installed||faulted){fprintf(logFile,"Contact melee unavailable installed=%u faulted=%u\n",installed.load(),faulted.load());return;}
 enabled=!enabled.load();Invalidate();fprintf(logFile,"Ctrl+F4 contact melee=%u; F3 required; actual blade contact only, no attack pulses/animation initiation\n",enabled.load());fflush(logFile);
}
inline void Report(){
 fprintf(logFile,"Contact melee installed=%u enabled=%u faulted=%u published=%llu updates=%llu queries=%llu contacts=%llu applied=%llu seeded=%llu rejected=%llu wrongThread=%llu suppressed=%llu faults=%llu\n",installed.load(),enabled.load(),faulted.load(),published.load(),updates.load(),queries.load(),contacts.load(),applied.load(),seeded.load(),rejected.load(),wrongThread.load(),suppressed.load(),faults.load());
 bool active;{std::lock_guard guard(mutex);active=enabled&&!faulted&&Fresh(ready,GetTickCount64());}
 fprintf(logFile,"Contact phases ready=%u nativeContext=%llx nativeThread=%lu ownerRejected=%llu queryRejected=%llu targetRejected=%llu queryReturned=%u queryCount=%u queryFailure=%u\n",active,static_cast<unsigned long long>(lastContext.load()),lastThread.load(),ownerRejected.load(),queryRejected.load(),targetRejected.load(),NativeContact::lastQueryReturned.load(),NativeContact::lastQueryCount.load(),NativeContact::lastQueryFailure.load());
 fprintf(logFile,"Contact world installed=%u queries=%llu contacts=%llu impacts=%llu genericTargets=%llu; velocity damage touch=10%% full=2m/s capped=100%%\n",NativeWorldContact::installed,worldQueries.load(),worldContacts.load(),worldImpacts.load(),genericContacts.load());
 std::lock_guard guard(eventMutex);for(unsigned i=0;i<eventCount;++i){const auto& e=events[i];fprintf(logFile,"Contact event tick=%llu entity=%llx hand=%d nativePart=%d shape=%d point=%.4f,%.4f,%.4f speed=%.3f damagePct=%.1f result=%u,%u,%u\n",e.tick,e.entity,e.hand,e.part,e.shape,e.point[0],e.point[1],e.point[2],e.speed,e.fraction*100,e.result[0],e.result[1],e.result[2]);}eventCount=0;
}
inline void Install(){
 if(MeleeProbe::updateObserver.load()||MeleeSource::damageGate.load()||!NativeContact::Install()||!NativeWorldContact::Install()){fprintf(logFile,"Contact melee native contracts rejected; pilot unavailable\n");return;}
 MeleeProbe::updateObserver=&Tick;MeleeSource::damageGate=&Gate;installed=true;enabled=true;Invalidate();
 fprintf(logFile,"Contact melee installed ON by default; Ctrl+F4 toggles; native blade sweeps and enemy-part damage on simulation thread, no gesture/input/attack initiation\n");
}
}
