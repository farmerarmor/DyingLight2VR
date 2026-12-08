// Production adapters with isolated typed fixtures/mocks. Actual native PE is
// mapped read-only for guard checks, never loaded for execution or game access.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <intrin.h>
#include <source_location>
#include "MinHook.h"
#include "XrControllers.h"
// Keep contact-gap/freshness assertions deterministic under VR/CI load.
// These substitutions affect this isolated test translation unit only.
static ULONGLONG fixtureMilliseconds=10000;
static ULONGLONG FixtureMilliseconds(){return fixtureMilliseconds;}
static void AdvanceFixtureMilliseconds(unsigned delta){fixtureMilliseconds+=delta;}
#define GetTickCount64 FixtureMilliseconds
#define ControllerMilliseconds FixtureMilliseconds
static FILE* logFile=stdout;static uintptr_t engine{};
template<class T>T Read(uintptr_t p){T v{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),&v,sizeof(v),&n);return v;}
struct ScreenStub {XrControllers::Status ControllerStatus(){return {};}};static ScreenStub screen;
#include "MotionProbe.h"
#include "NativeRifle.h"
#include "NativeClaw.h"
#include "MeleeProbe.h"
#include "MeleeSource.h"
namespace MapPanel {inline std::atomic<unsigned> visible{};}
#include "ContactMelee.h"
#include "PhysicalGuard.h"
static void Check(bool b,const char* s){if(!b){fprintf(stderr,"FAIL %s\n",s);exit(1);}}
static uintptr_t Ptr(const void* p){return reinterpret_cast<uintptr_t>(p);}
static void Put(void* p,unsigned off,uintptr_t v){memcpy(static_cast<unsigned char*>(p)+off,&v,8);}
static void Near(float a,float b,const std::source_location where=std::source_location::current()){if(!std::isfinite(a)||fabsf(a-b)>=.0001f){fprintf(stderr,"line %u actual %.9g expected %.9g\n",where.line(),a,b);Check(false,"independent numeric reference");}}
static alignas(16) unsigned char player[0x4000]{},fpp[0x900]{},controller[0x600]{},weapons[2][0x680]{},models[2][32]{},item[0x100]{},tools[64]{},skeleton[64]{},self[32]{},target[32]{},body[64]{},registry[8]{},tlsGlobal[8]{},tlsManager[16]{};
static unsigned char worldComponent[64]{},worldEntity[32]{};static unsigned amountCalls{},impactCalls{},rayCalls{};static float lastAmount{};static bool worldHit{};
static unsigned collectCalls{},damageCalls{},sweepCtors{},modifierCtors{},sweepDtors{},hitDtors{},modifierDtors{},updatesForwarded{};
static unsigned nativeDamageForwards{};
static uintptr_t OriginalDamage(void* p,void* provider,void* state,unsigned flags){Check(p==player&&provider==controller+0x40&&state==controller+0x41c&&flags==0x8765,"unready normal damage arguments unchanged");++nativeDamageForwards;return 0xfedcba9876543210ull;}
static NativeContact::Hit supplied[128];static unsigned suppliedCount{};static bool overflow{},failAppend{},checkMoving{},checkSeed{},faultCollector{};
static float expectedBack{},expectedTip{};static unsigned char* modifierBase{};
static void* Resolve(void* pool,uint64_t h){Check(pool==registry,"native pool passed once, not doubly dereferenced");if(h==0x12345)return skeleton;if(h==0xaaaa)return self;if(h==0xbbbb)return body;if(h==0xcccc)return target;if(h==0xdddd)return worldComponent;if(h==0xeeee)return worldEntity;return nullptr;}
static float Amount(void* p){Check(p==item+0x40,"native equipped ItemDesc base damage getter");++amountCalls;return 100.f;}
static bool WorldRay(void* t,void* p,const float* start,float* end,NativeWorldContact::Collision* collision){
 ++rayCalls;Check(t==tools&&p==player,"native world ray PlayerTools/local player ABI");if(!worldHit)return false;
 for(unsigned a=0;a<3;++a)end[a]=(start[a]+end[a])*.5f;
 collision->component=0xdddd;collision->entity=0xeeee;collision->normal[1]=1;collision->material=5;return true;
}
static void WorldImpact(void* w,const NativeWorldContact::Collision* c,const float* point,float strength,unsigned extra){
 Check((w==weapons[0]||w==weapons[1])&&c->component==0xdddd&&c->material==5&&c->normal[1]==1&&std::isfinite(point[0])&&strength==1.f&&extra==0,"full native SCollision/material/weapon point impact ABI, no animated attack");++impactCalls;
}
static void* SweepCtor(void* p){++sweepCtors;auto s=static_cast<NativeContact::SweepSet*>(p);s->inlineRecords[0]=0;const uint64_t tagged=Ptr(s)+8|(0x169ull<<48);memcpy(s,&tagged,8);return p;}
static ContactSweep::Quad* Append(void* p){if(failAppend)return nullptr;auto header=static_cast<unsigned char*>(p);const auto n=header[7]-1;header[7]++;return reinterpret_cast<ContactSweep::Quad*>(header+8+n*0x34);}
static void* ModifierCtor(void* p){++modifierCtors;modifierBase=static_cast<unsigned char*>(p)-0x58;memset(p,0x5a,0xac0);return p;}
static void VectorDtor(void* p){if(p==modifierBase+0x398||p==modifierBase+0x60){++modifierDtors;Check(Read<uintptr_t>(Ptr(modifierBase)+0x400)==MotionProbe::gameModule+0x2704150,"native modifier base reset before cleanup");}else{++sweepDtors;Check(static_cast<unsigned char*>(p)[7]>=1,"native inline sweep header released");}}
static void HitDtor(void* p){++hitDtors;static_cast<NativeContact::Vector*>(p)->size=0;}
static unsigned Collect(void* t,void* p,void* output){
 ++collectCalls;if(faultCollector)RaiseException(EXCEPTION_ACCESS_VIOLATION,0,0,nullptr);
 Check(NativeContact::ThreadContext()==1,"collision runs in native gameplay context1, not hierarchy worker0/render2");
 Check(t==tools,"exact typed local PlayerTools collector receiver");auto s=static_cast<NativeContact::SweepSet*>(p);auto h=static_cast<NativeContact::Vector*>(output);
 Check(s->actor==Ptr(player)+0x100&&!s->provider,"local native IGSObject and no animated attack provider");Check(s->ignore&&!s->ignore->size&&(s->ignore->tagged&NativeContact::pointerMask)==0,"independent empty native ignore vector");
 Check(s->inlineRecords[7]==4,"three native sweep appends");const auto q=reinterpret_cast<ContactSweep::Quad*>(s->inlineRecords+8);
 Near(q[0].back[0],expectedBack);Near(q[0].tip[0],expectedTip);if(checkMoving)Check(q[0].previousBack[0]!=q[0].back[0],"actual previous-to-current blade swept, not attack animation");
 if(checkSeed)Near(q[0].previousBack[0],q[0].back[0]);
 Near(q[1].back[1]-q[1].previousBack[1],.004f);Near(q[2].tip[0]-q[2].previousTip[0],.004f);
 h->tagged=Ptr(supplied)|(0x69ull<<48);h->size=overflow?129:suppliedCount;h->capacity=h->size;return h->size;
}
static uintptr_t Damage(void* t,void* out,void* p){
 ++damageCalls;Check(t==tools,"native damage receiver is PlayerTools");auto i=static_cast<NativeContact::Input*>(p);
 Check(i->player==Ptr(player)&&i->entity==0xcccc&&i->item==Ptr(item)+0x40,"native attacker, resolved entity handle and equipped ItemDesc");
 Check(i->flags==1&&(i->amount==-1||i->amount>=10.f&&i->amount<=100.f)&&!i->reserved&&!i->overrideItem,"native weapon base with bounded velocity fraction and normal flags");lastAmount=i->amount;
 Check(i->part==supplied[0].part&&i->shape==supplied[0].shape,"opaque native target-part and shape IDs preserved");
 Check(!memcmp(i->point,supplied[0].point,12)&&!memcmp(i->direction,supplied[0].direction,12)&&!memcmp(i->normal,supplied[0].normal,12),"native contact point and impact vectors preserved");
 for(auto v:i->options)Check(!v,"normal contact options initialized");Check(i->modifier[0]==0x5a&&i->modifier[0xabf]==0x5a,"whole native modifier constructor footprint");
 static_cast<NativeContact::Result*>(out)->bytes[0]=1;return 0x123456789abcdef0ull;
}
static float holder[12]{1,0,0,0,0,1,0,0,0,0,1,0};static bool markers=true;
static int Id(void*,const char* s){return !markers?-1:!strcmp(s,"dtrailstart1")?1:!strcmp(s,"dtrailend1")?2:-1;}
static const float* World(void*,int id){if(id==0)return holder;static thread_local float m[12];memcpy(m,holder,48);m[7]=id==1?.7f:.1f;return m;}
static void Update(void* p,float dt){Check(p==controller&&dt==.01f,"native Update arguments forwarded");++updatesForwarded;}
static void NativePe(const char* path){
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"native PE opens");auto map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto data=static_cast<unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(data,"native PE mapped without execution");
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(data+reinterpret_cast<IMAGE_DOS_HEADER*>(data)->e_lfanew);const auto preferred=nt->OptionalHeader.ImageBase;
 // Copy only guard entries into scratch, converting the two independently
 // checked native vtable slots to this mapping's base for the live guard API.
 auto scratch=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x3800000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));Check(scratch,"guard scratch");
 for(auto rva:{0xd59510u,0xd779c0u,0xcb91c0u,0xe67ca0u,0xa84af0u,0x216490u,0x216540u,0x233a30u,0xd5a04cu,0xd79f3bu,0xd7a10eu,0x157fca0u,0x157fd10u,0xd15f73u,0xd15f97u,0xd16922u,0x1047fefu,0x1047f4fu,0x15e3093u,0x15e3223u,0xd79cbeu,0xd15cf5u,0xd15d4fu,0xd15d8bu,0xd15e24u,0xd15ff4u,0xd16021u,0x9e9220u,0xe06e80u,0xa24bc0u,0xd617c2u,0xd189bbu})memcpy(scratch+rva,data+rva,32);
 for(auto pair:{std::pair<unsigned,unsigned>{0x2b945b8+0x3f8,0x21b28e0},{0x2b9c9c8+0x3f8,0x21b26b0},{0x27041d8+0xe00,0x9e9220},{0x273b388+0x4c8,0xa24bc0},{0x2479b40+0x868,0x218910}}){const auto ptr=Read<uintptr_t>(Ptr(data)+pair.first);Check(ptr==preferred+pair.second||ptr==Ptr(data)+pair.second,"actual PE native type slot");Put(scratch,pair.first,Ptr(scratch)+pair.second);}
 Check(NativeContact::Guards(Ptr(scratch)),"all production collision/damage/lifetime/caller/base-amount guards match actual PE");Check(NativeWorldContact::Guards(Ptr(scratch)),"native world-query/SCollision/material-impact guards match actual PE");
 const auto savedGame=MotionProbe::gameModule;MotionProbe::gameModule=Ptr(scratch);MeleeSource::installed=true;ContactMelee::Install();Check(ContactMelee::installed&&ContactMelee::enabled&&MeleeSource::damageGate==&ContactMelee::Gate&&MeleeProbe::updateObserver==&ContactMelee::Tick,"guarded native install enables contact damage by default without native calls");ContactMelee::Toggle();Check(!ContactMelee::enabled,"CtrlF4 can still disable default contact mode");MeleeProbe::updateObserver=nullptr;MeleeSource::damageGate=nullptr;ContactMelee::installed=false;NativeContact::installed=NativeWorldContact::installed=false;MeleeSource::installed=false;MotionProbe::gameModule=savedGame;
 scratch[0xd59510]^=1;Check(!NativeContact::Guards(Ptr(scratch)),"one changed native entry rejects pilot");
 VirtualFree(scratch,0,MEM_RELEASE);UnmapViewOfFile(data);CloseHandle(map);CloseHandle(file);
}
static void FrameAt(uint64_t sequence,float x=0){
 auto& f=MotionProbe::latest;f.tick=GetTickCount64();f.controllers.sequence=sequence;f.controllers.buttons.sampledMs=ControllerMilliseconds();
 f.controllers.time=int64_t(sequence)*11111111;for(auto& grip:f.controllers.grip)grip.pose.position.x=x;
 for(auto s:{&NativeRifle::state,&NativeClaw::state}){s->tick=f.tick;s->simulation=f.simulation;s->hand[3]=x;memcpy(f.gripWorld[s->handIndex],s->hand,48);}
 ContactMelee::Publish();expectedBack=expectedTip=x;
}
static void Run(){ContactMelee::Tick(Ptr(controller),.01f);}
static void SetHit(int part=42,int region=2){suppliedCount=1;supplied[0]={};supplied[0].component=0xbbbb;supplied[0].part=part;supplied[0].shape=region;supplied[0].point[0]=.25f;supplied[0].point[2]=-.3f;supplied[0].direction[0]=1;supplied[0].normal[1]=1;}
static void Velocity(){
 ContactSweep::Edge edge;edge.tip[2]=-1;ContactSweep::Motion a,b;a.valid=b.valid=true;a.tip[2]=b.tip[2]=-1;float tip[]{0,0,-1};
 b.back[0]=b.tip[0]=.02f;Near(ContactSweep::Speed(edge,a,b,1000000000,1010000000,tip),2.f);
 b=a;b.tip[0]=.01f;Near(ContactSweep::Speed(edge,a,b,1000000000,1010000000,tip),1.f);
 float middle[]{0,0,-.5f};Near(ContactSweep::Speed(edge,a,b,1000000000,1010000000,middle),.5f);
 b=a;edge.back[0]=edge.tip[0]=10;Near(ContactSweep::Speed(edge,a,b,1000000000,1010000000,tip),0.f);
 Check(ContactSweep::Speed(edge,a,b,100,100,tip)==0&&ContactSweep::Speed(edge,a,b,1000000000,1200000000,tip)==0,"nonmonotonic/stale raw velocity cannot produce damage boost");
 b.tip[0]=100;Check(ContactSweep::Speed(edge,a,b,1000000000,1010000000,tip)==0,"tracking jump speed fails low");
 Near(ContactSweep::DamageFraction(0),.1f);Near(ContactSweep::DamageFraction(.15f),.1f);Near(ContactSweep::DamageFraction(1.075f),.55f);Near(ContactSweep::DamageFraction(2),1);Near(ContactSweep::DamageFraction(10),1);Near(ContactSweep::DamageFraction(NAN),.1f);
}
int main(int argc,char** argv){
 Check(argc==2,"native game PE argument");Check(!ContactMelee::enabled&&!NativeContact::installed,"default OFF/no native bindings until guarded install");NativePe(argv[1]);Velocity();
 auto game=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x3800000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));auto eng=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x1c00000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));Check(game&&eng,"typed fixture images");MotionProbe::gameModule=Ptr(game);engine=Ptr(eng);
 Put(player,0,Ptr(game)+0x2479b40);Put(player,0x420,Ptr(fpp));Put(fpp,0,Ptr(game)+0x247b848);Put(fpp,0x40,Ptr(player));Put(fpp,0x888,Ptr(weapons[0]));Put(fpp,0x90,0x12345);Put(fpp,0x5b8,Ptr(game)+0x247c438);
 Put(player,0x38c8,Ptr(tools));Put(tools,0,Ptr(game)+0x2834290);Put(player,0x2878,1);Put(player,0x2880,Ptr(item));Put(item,0,Ptr(game)+0x29a1eb0);Put(item,0x40,Ptr(game)+0x27041d8);Put(player,0x100,Ptr(game)+0x247aed8);
 Put(skeleton,0,engine+0x1a71710);Put(skeleton,0x10,Ptr(self));Put(self,8,0xaaaa);Put(body,0,Ptr(game)+0x2b945b8);Put(body,0x10,Ptr(target));Put(target,8,0xcccc);Put(game,0x34b9360,Ptr(registry));MeleeSource::resolve=Resolve;
 Put(worldComponent,8,0xdddd);Put(worldComponent,0x10,Ptr(worldEntity));Put(worldEntity,8,0xeeee);
 Put(controller,0,Ptr(game)+0x2932978);Put(controller,8,Ptr(player));const DWORD tls=TlsAlloc();Check(tls!=TLS_OUT_OF_INDEXES,"isolated native TLS");Put(eng,0x19b09c8,Ptr(tlsGlobal));Put(tlsGlobal,0,Ptr(tlsManager));memcpy(tlsManager+8,&tls,4);TlsSetValue(tls,reinterpret_cast<void*>(1));
 NativeRifle::installed=NativeClaw::installed=true;MotionProbe::nativeAimEnabled=true;NativeRifle::elementId=Id;NativeRifle::worldMatrix=World;
 auto& f=MotionProbe::latest;f.player=Ptr(player);f.fpp=Ptr(fpp);f.weapon=Ptr(weapons[0]);f.simulation=12;f.controllers.focused=true;f.gripValid[0]=f.gripValid[1]=true;
 for(auto& grip:f.controllers.grip){grip.active=grip.valid=true;grip.flags=XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;}
 for(unsigned h=0;h<2;++h){Put(weapons[h],0,Ptr(game)+0x273b388);Put(weapons[h],8,Ptr(models[h]));Put(weapons[h],0x18,Ptr(models[h]));Put(weapons[h],0x128,Ptr(fpp)+0x5b8);auto& s=h?NativeClaw::state:NativeRifle::state;s.player=Ptr(player);s.fpp=Ptr(fpp);s.weapon=Ptr(weapons[h]);s.model=Ptr(models[h]);s.kind=WeaponTypes::Kind::Melee;s.tick=GetTickCount64();s.valid=s.bound=s.holderApplied=true;s.handIndex=h?0:1;memcpy(s.hand,holder,48);memcpy(s.native,holder,48);}
 NativeContact::constructSweep=SweepCtor;NativeContact::constructModifier=ModifierCtor;NativeContact::destroyVector=VectorDtor;NativeContact::destroyHits=HitDtor;NativeContact::append=Append;NativeContact::collect=Collect;NativeContact::damage=Damage;NativeContact::nativeAmount=Amount;NativeContact::installed=true;NativeWorldContact::ray=WorldRay;NativeWorldContact::impact=WorldImpact;
 ContactMelee::installed=true;MeleeProbe::updateObserver=&ContactMelee::Tick;MeleeProbe::updateOriginal=Update;MeleeSource::damageGate=&ContactMelee::Gate;MeleeSource::damageOriginal=OriginalDamage;
 NativeContact::Owner owner;Check(NativeContact::OwnerContext(Ptr(player),Ptr(fpp),Ptr(weapons[0]),owner),"exact idle owner/item/PlayerTools/generation context");SetHit();NativeContact::Target t;Check(NativeContact::TargetContext(owner,supplied[0],t)&&t.handle==0xcccc,"typed native part owner and entity generation resolution");
 Put(body,0x10,Ptr(self));Check(!NativeContact::TargetContext(owner,supplied[0],t),"own full-body entity rejected");Put(body,0x10,Ptr(target));Put(target,8,0xdead);Check(!NativeContact::TargetContext(owner,supplied[0],t),"stale entity generation rejected");Put(target,8,0xcccc);supplied[0].component=0xdead;Check(!NativeContact::TargetContext(owner,supplied[0],t),"stale component generation rejected");SetHit();supplied[0].part=-1;Check(!NativeContact::TargetContext(owner,supplied[0],t),"invalid native part rejected");SetHit();
 for(int region=18;region<=23;++region){SetHit(90,region);Check(NativeContact::TargetContext(owner,supplied[0],t),"native thighs/calves/feet regions retained");}SetHit(90,26);Check(!NativeContact::TargetContext(owner,supplied[0],t),"invalid native region rejected");
 Put(body,0,Ptr(game)+0x2b9c9c8);SetHit(-1,-1);Check(NativeContact::TargetContext(owner,supplied[0],t),"native generic object (-1,-1) target supported");Put(body,0,Ptr(game)+0x2b945b8);SetHit();
 alignas(16) NativeContact::Result amountResult;Check(NativeContact::Apply(owner,supplied[0],amountResult,.1f),"native damage amount scaling");Near(lastAmount,10);Check(NativeContact::Apply(owner,supplied[0],amountResult,.55f),"medium native damage scaling");Near(lastAmount,55);Check(NativeContact::Apply(owner,supplied[0],amountResult,1),"full strength preserves native amount sentinel");Near(lastAmount,-1);Check(amountCalls==2,"native base getter queried only for partial damage");damageCalls=modifierCtors=modifierDtors=0;
 NativeWorldContact::Collision collision;float start[]{0,0,0},finish[]{0,0,-1},point[3];worldHit=true;Check(NativeWorldContact::Query(owner,start,finish,collision,point),"native world segment/SCollision authenticated");Near(point[2],-.5f);Check(NativeWorldContact::Apply(owner,Ptr(weapons[0]),collision,point)&&impactCalls==1,"native material impact without attack start");Put(worldComponent,0x10,Ptr(self));Check(!NativeWorldContact::Apply(owner,Ptr(weapons[0]),collision,point),"self world hit rejected");Put(worldComponent,0x10,Ptr(worldEntity));worldHit=false;impactCalls=0;
 collision.material=10;Check(!NativeWorldContact::Apply(owner,Ptr(weapons[0]),collision,point),"native excluded world material retained");collision.material=5;collision.component=0xdead;Check(!NativeWorldContact::Apply(owner,Ptr(weapons[0]),collision,point),"stale world component cannot spawn effects");
 ContactMelee::Shape trackingShape;ContactMelee::Blade trackingBlade;Check(ContactMelee::Geometry(NativeRifle::state,trackingShape,trackingBlade),"actual calibrated blade shape for raw motion");ContactSweep::Motion rawBefore,rawAfter;Check(ContactMelee::RawMotion(f.controllers.grip[1],trackingShape,rawBefore),"raw controller motion binding");
 NativeRifle::state.hand[3]=.2f;Check(ContactMelee::Geometry(NativeRifle::state,trackingShape,trackingBlade)&&ContactMelee::RawMotion(f.controllers.grip[1],trackingShape,rawAfter),"world locomotion with steady tracked grip");Near(ContactSweep::Speed(trackingBlade.edge,rawBefore,rawAfter,1000000000,1010000000,trackingBlade.edge.tip),0);NativeRifle::state.hand[3]=0;
 // Actual rendered blade is converted back through the unmodified raw grip,
 // including support-hand steering, without head/stick energy.
 float rawWorld[12]{1,0,0,0,0,1,0,0,0,0,1,0};auto edge=trackingBlade.edge;
 Check(ContactMelee::RawMotion(f.controllers.grip[1],trackingShape,rawBefore,rawWorld,&edge),"actual blade raw-motion baseline");
 for(unsigned a=0;a<3;++a){const float d=a==0?2000.f:a==1?50.f:900.f;rawWorld[a*4+3]+=d;edge.back[a]+=d;edge.tip[a]+=d;edge.grip[a]+=d;}
 Check(ContactMelee::RawMotion(f.controllers.grip[1],trackingShape,rawAfter,rawWorld,&edge),"translated scene retains controller-local blade velocity");const float worldNoise=ContactSweep::Speed(edge,rawBefore,rawAfter,1000000000,1010000000,edge.tip);Check(worldNoise<.01f,"large-world float quantization stays below 1cm/s");Near(ContactSweep::DamageFraction(worldNoise),.1f);
 for(unsigned a=0;a<3;++a){rawWorld[a*4+3]=0;edge.back[a]=trackingBlade.edge.back[a];edge.tip[a]=trackingBlade.edge.tip[a];edge.grip[a]=trackingBlade.edge.grip[a];}
 edge.tip[0]+=.15f;Check(ContactMelee::RawMotion(f.controllers.grip[1],trackingShape,rawAfter,rawWorld,&edge),"support-driven blade motion with right controller still");Check(ContactSweep::Speed(edge,rawBefore,rawAfter,1000000000,1010000000,edge.tip)>1,"left-hand steering contributes measured physical blade speed");
 rawWorld[0]=NAN;Check(!ContactMelee::RawMotion(f.controllers.grip[1],trackingShape,rawAfter,rawWorld,&edge),"invalid raw-world conversion cannot cause damage");
 FrameAt(1);Run();Check(!collectCalls&&!damageCalls,"OFF has no native collision or damage");ContactMelee::enabled=true;FrameAt(2);
 Check(!ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+0x15e3098),"enabled/published pilot cannot suppress native damage before a successful query");
 Check(MeleeSource::InvokeDamage(player,controller+0x40,controller+0x41c,0x8765,Ptr(game)+0x15e3098)==0xfedcba9876543210ull&&nativeDamageForwards==1,"unready contact mode forwards normal trigger damage/full result");
 checkSeed=true;Run();checkSeed=false;Check(collectCalls==1&&!damageCalls,"first overlap seeded, no activation hit");Run();Check(collectCalls==1,"published sequence consumed once across repeated native updates");
 Check(MeleeSource::InvokeDamage(player,controller+0x40,controller+0x41c,0x8765,Ptr(game)+0x15e3098)==0&&nativeDamageForwards==1,"ready valid contact mode suppresses duplicate animated damage only");
 FrameAt(3,.1f);checkMoving=true;Run();checkMoving=false;Check(!damageCalls,"continuous same-part contact does not repeat damage");SetHit(51);FrameAt(4,.2f);Run();Check(damageCalls==1&&modifierCtors==1&&modifierDtors==2,"new native part contact applies weapon damage with exact lifetime pair");
 // No attack button state or Start hook exists in this production contact path.
 auto buttons=f.controllers.buttons;FrameAt(5,.3f);Run();Check(damageCalls==1&&!memcmp(&buttons.hand,&f.controllers.buttons.hand,sizeof(buttons.hand)),"no input pulse, continuous part contact deduplicated");
 suppliedCount=0;AdvanceFixtureMilliseconds(45);FrameAt(51);Run();AdvanceFixtureMilliseconds(45);FrameAt(52);Run();SetHit(51);FrameAt(53);Run();Check(damageCalls==2,"withdrawal and fresh entry after separation apply another contact");
 const auto before=collectCalls;TlsSetValue(tls,reinterpret_cast<void*>(2));FrameAt(54);Run();Check(collectCalls==before,"render TLS never makes collision/damage calls");
 Check(!ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+0x15e3098),"wrong context cannot suppress normal damage using old readiness");
 TlsSetValue(tls,nullptr);Run();Check(collectCalls==before&&!ContactMelee::ready.valid,"worker0 is not mistaken for gameplay context");
 Check(MeleeSource::InvokeDamage(player,controller+0x40,controller+0x41c,0x8765,Ptr(game)+0x15e3098)==0xfedcba9876543210ull&&nativeDamageForwards==2,"blocked contact tick leaves normal damage forwarding intact");
 TlsSetValue(tls,reinterpret_cast<void*>(1));Run();Check(collectCalls==before+1&&ContactMelee::lastContext==1,"gameplay1 consumes published pose");
 auto count=damageCalls;ContactMelee::Invalidate();FrameAt(7);checkSeed=true;Run();checkSeed=false;Check(damageCalls==count,"recenter epoch seeds overlaps");FrameAt(8,2);checkSeed=true;Run();checkSeed=false;Check(damageCalls==count,"teleport reseeds instead of sweeping through room");
 Check(ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+0x15e3098),"only owned animated hit routine suppressed during contact mode");Check(!ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+1),"foreign caller preserved");
 MapPanel::visible=1;FrameAt(9);Run();Check(damageCalls==count&&!ContactMelee::latest.valid,"menu cancels contacts");MapPanel::visible=0;f.controllers.focused=false;FrameAt(10);Check(!ContactMelee::latest.valid,"focus loss cancels");f.controllers.focused=true;f.gripValid[1]=false;FrameAt(11);Check(!ContactMelee::latest.valid,"right tracking loss cannot borrow left for single weapon");f.gripValid[1]=true;SetHit(72);FrameAt(111);Run();Check(damageCalls==count,"one-frame focus/tracking loss reseeds even without an intervening native tick");
 Put(weapons[0],0x640,Ptr(weapons[1]));FrameAt(12);Check(ContactMelee::latest.blades[0].valid&&ContactMelee::latest.blades[1].valid,"paired independent tracked edges");Run();Check(damageCalls==count,"new left claw overlap seeded without hit");SetHit(63);FrameAt(13);Run();Check(damageCalls==count+2,"each actual paired weapon owns contact independently");count=damageCalls;
 Put(weapons[1],0x128,0);FrameAt(14);Check(!ContactMelee::latest.valid,"broken paired ownership rejects whole pair");Put(weapons[1],0x128,Ptr(fpp)+0x5b8);Put(weapons[0],0x640,0);
 FrameAt(15);ContactMelee::latest.tick=GetTickCount64()-101;auto prior=collectCalls;Run();Check(collectCalls==prior,"stale published pose no native query");FrameAt(16);Put(item,0x40,0);Run();Check(collectCalls==prior,"invalid native ItemDesc rejects before query");Put(item,0x40,Ptr(game)+0x27041d8);
 FrameAt(17);overflow=true;Run();overflow=false;Check(damageCalls==count&&hitDtors==sweepDtors&&!ContactMelee::ready.valid&&NativeContact::lastQueryFailure==2,"native output overflow discarded/disposed, readiness cleared and reason retained");FrameAt(18);failAppend=true;Run();failAppend=false;Check(damageCalls==count&&hitDtors==sweepDtors&&!ContactMelee::ready.valid&&NativeContact::lastQueryFailure==1,"append failure cleans native scratch, clears readiness and reports phase");
 FrameAt(19);MeleeProbe::Update(controller,.01f);Check(updatesForwarded==1,"original update forwarded before optional observer");
 NativeWorldContact::installed=true;worldHit=true;ContactMelee::Invalidate();FrameAt(200);Run();Check(!impactCalls,"activation overlap seeds world without impact");FrameAt(201);Run();Check(!impactCalls,"continuous seeded world overlap remains quiet");
 worldHit=false;AdvanceFixtureMilliseconds(45);FrameAt(202);Run();AdvanceFixtureMilliseconds(45);FrameAt(203);Run();worldHit=true;FrameAt(204);Run();Check(impactCalls==1&&ContactMelee::worldImpacts==1,"physical world reentry produces native material response");FrameAt(205);Run();Check(impactCalls==1,"continuous world overlap does not spam impact effects");
 Put(worldComponent,0x10,Ptr(target));Put(body,0,Ptr(game)+0x2b9c9c8);SetHit(-1,-1);ContactMelee::history.worldLedger[1].Reset();FrameAt(206);Run();Check(impactCalls==2&&ContactMelee::genericContacts>0,"generic object damage retains separate native material response for same entity");Put(body,0,Ptr(game)+0x2b945b8);Put(worldComponent,0x10,Ptr(worldEntity));SetHit();worldHit=false;
 const auto beforeGrabDamage=damageCalls;const auto beforeGrabEpoch=ContactMelee::epoch.load();++NativeRifle::gripRevision;FrameAt(207);Check(ContactMelee::latest.epoch>beforeGrabEpoch,"grip attach/release invalidates old contact sweep");checkSeed=true;Run();checkSeed=false;Check(damageCalls==beforeGrabDamage,"grip snap seeds overlaps without damage");
 // The single equipped weapon switches velocity/contact source to its actual
 // holding hand. A handoff seeds overlaps instead of creating a teleport cut.
 auto& held=NativeRifle::state;held.grip.twoHandedMelee=true;held.handIndex=0;held.hold.valid=true;held.hold.held[0]=true;held.hold.owner=0;held.hold.epoch=NativeRifle::gripEpoch;memcpy(held.hold.pose.v,holder,48);f.gripValid[1]=false;++NativeRifle::gripRevision;FrameAt(208);Check(ContactMelee::latest.blades[0].valid&&!ContactMelee::latest.blades[1].valid,"left handoff owns actual two-handed weapon collision and raw velocity with right tracking absent");const auto handoffDamage=damageCalls;checkSeed=true;Run();checkSeed=false;Check(damageCalls==handoffDamage,"handoff creates no contact damage spike");
 f.gripValid[0]=false;FrameAt(209);Check(!ContactMelee::latest.valid,"lost holding hand cancels physical contacts");f.gripValid[0]=f.gripValid[1]=true;held.hold={};held.handIndex=1;++NativeRifle::gripRevision;FrameAt(210);
 held.hand[5]=held.hand[10]=0;held.hand[6]=-1;held.hand[9]=1;++NativeRifle::gripRevision;ArmIkMath::M guardHead=ArmIkMath::Identity();ArmIkMath::Position(guardHead,{0,.5f,.35f});FrameAt(210);f.gripWorld[held.handIndex][3]=.1f;f.gripWorld[held.handIndex][7]=.5f;f.gripWorld[held.handIndex][11]=.35f;MotionProbe::latest=f;PhysicalGuard::Publish(true,guardHead.v);Check(PhysicalGuard::Active(),"production tracked melee pose enables positional native block");f.gripWorld[held.handIndex][3]=.3f;MotionProbe::latest=f;PhysicalGuard::Publish(true,guardHead.v);Check(!PhysicalGuard::Active(),"holding hand beyond17cm releases native block");f.gripWorld[held.handIndex][3]=.1f;MotionProbe::latest=f;PhysicalGuard::Publish(true,guardHead.v);Check(PhysicalGuard::Active(),"hand within15cm rearms native block");MapPanel::visible=1;PhysicalGuard::Publish(true,guardHead.v);Check(!PhysicalGuard::Active(),"menu releases positional block");MapPanel::visible=0;PhysicalGuard::Publish(true,guardHead.v);AdvanceFixtureMilliseconds(101);Check(!PhysicalGuard::Active(),"stale guard publication cannot hold native block");FrameAt(211);PhysicalGuard::Publish(false,guardHead.v);Check(!PhysicalGuard::Active(),"untracked headset releases positional block");
 // A hand calibration changes the rendered blade, never the raw velocity
 // basis. Check the production publisher, not only the pure matrix helper.
 FrameAt(212);f.rawGripValid[1]=true;memcpy(f.rawGripWorld[1],f.gripWorld[1],48);f.rawGripWorld[1][3]-=.12f;f.controllers.grip[1].pose.orientation.w=1;
 ContactMelee::Publish();Near(ContactMelee::latest.blades[1].motion.tip[0],ContactMelee::latest.blades[1].edge.tip[0]+.12f);
 // Physical blocking stays tied to the physical controller, not an offset
 // rendered grip that happens to pass near the headset.
 f.rawGripWorld[1][3]=.1f;f.rawGripWorld[1][7]=.5f;f.rawGripWorld[1][11]=.35f;f.gripWorld[1][3]=.3f;PhysicalGuard::Publish(true,guardHead.v);Check(PhysicalGuard::Active(),"calibration cannot move physical hand out of near-head block");
 f.rawGripWorld[1][3]=.3f;f.gripWorld[1][3]=.1f;PhysicalGuard::Publish(true,guardHead.v);Check(!PhysicalGuard::Active(),"offset visual hand cannot start physical block from afar");f.rawGripValid[1]=false;
 const auto menuQueries=collectCalls,menuDamage=damageCalls;ModOptions::menuBlocked=true;FrameAt(213);Run();Check(collectCalls==menuQueries&&damageCalls==menuDamage&&!ContactMelee::ready.valid,"mod panel blocks native contact queries and clears sweep readiness");
 Check(ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+0x15e3098),"mod panel suppresses owned local animated damage");Check(!ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+1),"mod panel never suppresses a foreign damage caller");
 ContactMelee::enabled=false;Check(ContactMelee::Gate(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,Ptr(game)+0x15e3098),"calibration/menu damage isolation also works with contact setting off");ModOptions::menuBlocked=false;
 ModCalibration::RequestSwing(ControllerMilliseconds());FrameAt(214,0);Run();FrameAt(215,.02f);Run();Check(ModCalibration::swingPeak>1&&collectCalls==menuQueries&&damageCalls==menuDamage,"real blade speed measured while contact off with zero collision or damage calls");ModCalibration::FinishSwing("fixture complete");ControllerButtons neutral;ModCalibration::ObserveNeutral(neutral);ContactMelee::enabled=true;ContactMelee::Invalidate();
 puts("PASS stage82 raw calibration blade-speed and physical-hand block basis; mod panel/swing measurement damage isolation and foreign-call forwarding");
 FrameAt(20);faultCollector=true;Run();Check(ContactMelee::faulted&&!ContactMelee::enabled,"native contract exception disables pilot for process");auto after=collectCalls;Run();Check(collectCalls==after,"fault cannot retry automatically");
 ContactSweep::Ledger ledger;Check(ledger.Touch(5,-1,-1,900),"generic native object contact sentinel ledger");Check(!ledger.Touch(6,-1,0,900),"mixed invalid negative identities rejected");Check(!ledger.Touch(1,2,0,1000,true)&&!ledger.Touch(1,2,0,1010),"existing overlap seed and dedup");Check(ledger.Touch(1,2,0,1120),"separation and reentry rearm");ledger.Reset();for(unsigned i=1;i<=128;++i)Check(ledger.Touch(i,2,0,2000),"bounded ledger insert");Check(!ledger.Touch(129,2,0,2000),"ledger overflow fails closed");
 TlsFree(tls);VirtualFree(game,0,MEM_RELEASE);VirtualFree(eng,0,MEM_RELEASE);
 puts("PASS production native contact: actual PE guards/regions18..23; generic (-1,-1) native object targets; exact owner/item/component generations; native scratch lifetimes; calibrated raw-LOCAL blade-point velocity independent of locomotion;10..100% native base damage; native64-byte SCollision world ray/material response with activation/dedup/reentry/stale/self guards; no input/attack initiation; paired contacts; gameplay TLS1 and successful-query readiness; existing menu/focus/tracking/recenter/teleport/item/overflow/fault guards and native forwarding. No live game calls.");
}
