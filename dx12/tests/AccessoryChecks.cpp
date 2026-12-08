// Production adapters, isolated owned fixtures. Native PE is read-only and no
// game code is executed. Clock-controlled lifecycle tests do not depend on load.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <intrin.h>
#include "MinHook.h"
#include "XrControllers.h"
static ULONGLONG clockMs=10000;
static ULONGLONG Clock(){return clockMs;}
#define GetTickCount64 Clock
#define ControllerMilliseconds Clock
static FILE* logFile=stdout;static uintptr_t engine{};
template<class T>T Read(uintptr_t p){T v{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),&v,sizeof(v),&n);return v;}
struct ScreenStub {XrControllers::Status ControllerStatus(){return {};}};static ScreenStub screen;
#include "MotionProbe.h"
#include "NativeRifle.h"
#include "NativeClaw.h"
namespace MapPanel {inline std::atomic<unsigned> visible{};}
#include "NativeAccessory.h"
#include "AccessoryBindings.h"
#include "ContactMelee.h"
#include "ArmsIK.h"
using ArmIkMath::M;using ArmIkMath::V;using Mode=AccessoryControls::Mode;
static void Check(bool v,const char* why){if(!v){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Near(float a,float b){Check(std::isfinite(a)&&fabsf(a-b)<.0002f,"numeric reference");}
static uintptr_t Ptr(const void* p){return reinterpret_cast<uintptr_t>(p);}
static void Put(void* p,unsigned offset,uintptr_t v){memcpy(static_cast<unsigned char*>(p)+offset,&v,8);}
static M Pose(float x=0,float y=0,float z=0){auto m=ArmIkMath::Identity();ArmIkMath::Position(m,{x,y,z});return m;}
static void Gestures(){
 AccessoryControls::Gesture g;uint64_t seq=0,now=100;
 auto step=[&](float grip,float trigger,Mode mode,bool valid=true){g.Update(valid,++seq,now+=20,grip,trigger,mode);};
 step(1,1,Mode::Shot);Check(!g.held&&!g.nativeHold,"entry with pressed controls waits for neutral");step(0,0,Mode::Shot);step(1,0,Mode::Shot);Check(g.held&&g.nativeHold&&!g.fire,"shot grip readies without firing");step(1,1,Mode::Shot);Check(g.fire&&g.nativeHold,"shot trigger fires while still readied");step(1,0,Mode::Shot);Check(!g.fire&&g.nativeHold,"trigger release keeps accessory readied");step(0,0,Mode::Shot);Check(!g.Pending(now)&&!g.nativeHold,"shot grip release never creates a throw");
 step(1,1,Mode::Shot);Check(!g.fire,"trigger held before grip cannot fire on preparation");step(1,0,Mode::Shot);step(1,1,Mode::Shot);Check(g.fire,"release and press trigger rearms fire");step(0,0,Mode::Shot);
 step(1,0,Mode::Knife);Check(g.nativeHold,"knife grip prepares native held knife");step(1,1,Mode::Knife);auto serial=g.serial;Check(!g.nativeHold&&g.Pending(now)&&g.release==AccessoryControls::Release::Knife,"knife trigger press supplies one native release");step(1,1,Mode::Knife);Check(g.serial==serial,"held trigger cannot duplicate knife release");g.Update(true,++seq,now+=20,1,0,Mode::Knife,true);Check(!g.nativeHold&&g.knifeWaiting,"trigger release drains native throw instead of immediate re-preparation");g.Update(true,++seq,now+=150,1,0,Mode::Knife,false);Check(g.nativeHold&&!g.knifeWaiting,"next knife readies only after native throw drains");step(0,0,Mode::Knife);Check(g.serial==serial,"ungripping knife does not authorize another shot");
 step(1,0,Mode::Throwable);step(1,1,Mode::Throwable);Check(g.nativeHold,"grenade trigger does not release it");step(0,0,Mode::Throwable);Check(g.Pending(now)&&g.release==AccessoryControls::Release::Throw&&g.serial==serial+1,"grenade grip release authorizes one throw");
 step(1,0,Mode::Throwable);step(1,0,Mode::Throwable,false);Check(!g.Pending(now)&&!g.held,"focus/menu/tracking cancellation cannot throw");step(1,0,Mode::Throwable);Check(!g.held,"lost lifecycle requires neutral before regrip");step(0,0,Mode::Rope);step(1,0,Mode::Rope);Check(!g.fire&&!g.nativeHold,"hook grip alone never sends native shoot input");step(1,1,Mode::Rope);Check(g.fire&&g.release==AccessoryControls::Release::Rope,"hook trigger queues one press action");
 g.Update(true,seq,now+1,0,0,Mode::Rope);Check(g.fire,"repeat polls do not advance gestures");
 puts("PASS accessory gestures: neutral rearm, grip ready, independent firing, knife press release, grenade grip release, one event and cancellation");
}
static void Velocity(){
 AccessoryControls::Velocity v;v.Sample({0,0,0},1000000000,1);v.Sample({.02f,0,0},1020000000,2);Check(v.valid,"raw velocity sample");Near(v.value.x,1);
 float q[]{0,0,0,1};V speed;auto world=Pose(1000,2000,3000);Check(AccessoryControls::WorldVelocity(v.value,q,world,speed),"raw to world basis");Near(speed.x,1);Near(speed.y,0);world=Pose(-1000,-100,900);Check(AccessoryControls::WorldVelocity(v.value,q,world,speed),"walking/head translation excluded");Near(speed.x,1);
 world.v[0]=0;world.v[2]=1;world.v[8]=-1;world.v[10]=0;Check(AccessoryControls::WorldVelocity(v.value,q,world,speed),"rotated native heading");Near(speed.z,-1);
 auto before=v.value;v.Sample({9,9,9},1020000000,2);Near(v.value.x,before.x);v.Sample({100,0,0},1040000000,3);Check(!v.valid,"tracking spike adds no throw impulse");v.Sample({100,0,0},2000000000,4);Check(!v.valid,"stale history reseeds");q[3]=0;Check(!AccessoryControls::WorldVelocity({1,0,0},q,world,speed),"invalid rotation rejected");
 AccessoryControls::Velocity recent;recent.Sample({0,0,0},1000000000,1);recent.Sample({.04f,0,0},1020000000,2);recent.Sample({.04f,0,0},1040000000,3);Check(recent.ReleaseVelocity().x>1.9f,"release retains short pre-release motion peak");recent.Sample({.04f,0,0},1200000000,4);Near(recent.ReleaseVelocity().x,0);auto assist=AccessoryControls::ThrowAssist({2,0,0});Near(assist.x,6.4f);Near(ArmIkMath::Length(AccessoryControls::ThrowAssist({12,0,0})),20);Near(ArmIkMath::Length(AccessoryControls::ThrowAssist({0,0,0})),0);
 puts("PASS raw LOCAL throw velocity: known speed/heading, no head or stick translation, duplicate/stale/spike guards");
}
static void NativePe(const char* path){
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"native PE open");auto map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto image=static_cast<unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(image,"native PE map");
 auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(image);auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+dos->e_lfanew);const auto ib=nt->OptionalHeader.ImageBase;Check(MH_Initialize()==MH_OK,"MinHook fixture init");
 for(const auto& b:NativeAccessory::bindings){Check(!memcmp(image+b.rva,b.signature,b.size),"actual native hook signature");auto copy=VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);Check(copy,"isolated trampoline page");memcpy(copy,image+b.rva,512);void* original{};Check(MH_CreateHook(copy,b.replacement,&original)==MH_OK&&original,"native-prologue relocation");Check(MH_EnableHook(copy)==MH_OK&&MH_DisableHook(copy)==MH_OK&&MH_RemoveHook(copy)==MH_OK,"isolated hook lifecycle");VirtualFree(copy,0,MEM_RELEASE);}
 Check(!memcmp(image+0x1546640,NativeAccessory::ActionSignature,24),"native firearm action ABI");
 Check(!memcmp(image+0xfda610,NativeAccessory::RestoreSignature,16)&&Read<uintptr_t>(Ptr(image)+0x2479b40+0x998)==ib+0xfda300,"native saved primary restoration delegate and vtable");
 Check(Read<uintptr_t>(Ptr(image)+NativeAccessory::ThrowVtable+0x448)==ib+0x15c0e30&&Read<uintptr_t>(Ptr(image)+NativeAccessory::RopeVtable+0x450)==ib+0x15d50e0,"native throw gameplay update and grapple query phases");
 Check(!memcmp(image+0x15cffc2,"\x48\x8d\x88\xb0\x01\x00\x00",7)&&!memcmp(image+0x15cffcc,"\xff\x50\x50",3)&&!memcmp(image+0x15d16ae,"\xff\x50\x58",3),"actual grapple target search bypasses controller getters through player direction/position");
 struct Type {uintptr_t vt;const char* name;};for(auto t:{Type{NativeAccessory::FireVtable,".?AVWeaponFireRightController@@"},Type{NativeAccessory::ThrowVtable,".?AVWeaponThrowController@@"},Type{NativeAccessory::RopeVtable,".?AVRopeHookController@@"},Type{NativeAccessory::GrapnelVtable,".?AVGrapnel@@"},Type{0x293acb0,".?AVWeaponBowController@@"},Type{0x272bb08,".?AVItemDescThrowable@@"},Type{0x272e7a8,".?AVItemDescThrowableLiquid@@"},Type{0x29a1eb0,".?AVInventoryItem@@"}}){const auto col=Read<uintptr_t>(Ptr(image)+t.vt-8)-ib;auto desc=Read<unsigned>(Ptr(image)+col+12);Check(!strcmp(reinterpret_cast<char*>(image+desc+16),t.name),"independent native class metadata");}
 for(auto table:{NativeAccessory::FireVtable,NativeAccessory::ThrowVtable,NativeAccessory::RopeVtable}){Check(Read<uintptr_t>(Ptr(image)+table+0x368)==ib+0x1e4c0e0&&Read<uintptr_t>(Ptr(image)+table+0x370)==ib+0x1e4c0b0,"native controller vector virtual contracts");}
 Check(Read<uintptr_t>(Ptr(image)+NativeAccessory::FireVtable+0x460)==ib+0x1546640&&Read<uintptr_t>(Ptr(image)+NativeAccessory::RopeVtable+0x460)==ib+0x1543e00,"typed native action callbacks");
 Check(!memcmp(image+0x15d519d,"\xff\x90\x70\x03\x00\x00",6)&&!memcmp(image+0x15d521c,"\xff\x90\x68\x03\x00\x00",6),"native grapple target ray consumes guarded direction and position");
 Check(!memcmp(image+0x15d52b8,"\xf2\x0f\x11\x00",4)&&!memcmp(image+0x15d52cb,"\xf3\x44\x0f\x11",4),"grapple query packages those native vectors");
 Check(image[0x159c9f8]==0xe8&&0x159c9fd+Read<int>(Ptr(image)+0x159c9f9)==0x151fca0,"actual knife emitter calls late bow/head aiming helper");Check(!memcmp(image+0x151feaa,"\xf2\x41\x0f\x11\x36",5),"native no-target branch overwrites velocity with head direction");
 Check(image[0x15a2d58]==0xe8&&0x15a2d5d+Read<int>(Ptr(image)+0x15a2d59)==0x191fc50,"native grenade matrix-spawn caller retained unhooked");Check(!memcmp(image+0x15a2dd7,"\xf2\x0f\x10\x45\xa0",5)&&!memcmp(image+0x15a2def,"\xff\x90\x18\x06\x00\x00",6),"native grenade throw applies actual helper velocity through entity618");Check(Read<uintptr_t>(Ptr(image)+0x27041d8+0x2a8)==ib+0x9ee850,"actual descriptor context vtable/delegate");
 Check(!memcmp(image+0x1585730,"\x48\x8b\xc4\x53\x55\x56\x57\x48\x83\xec\x68",11)&&Read<uintptr_t>(Ptr(image)+0x2479b40+0x618)==ib+0xfa37a0,"actual native rope target setter and parameter getter");
 Check(image[0x153fe0f]==0xe8&&0x153fe14+Read<int>(Ptr(image)+0x153fe10)==0xf321a0,"actual forward grapple animation emitter");
 Check(!memcmp(image+0x153fc93,"\x48\x8d\x8f\xf8\x01\x00\x00",7)&&!memcmp(image+0x153fcb3,"\x0f\x44\xca",3),"native alternate destination selects1f8 before2e8");
 Check(image[0x15c57a2]==0xe8&&0x15c57a7+Read<int>(Ptr(image)+0x15c57a3)==0xf321a0&&image[0x15c4c22]==0xe8&&0x15c4c27+Read<int>(Ptr(image)+0x15c4c23)==0xf321a0,"actual native rope launch callers");
 MH_Uninitialize();UnmapViewOfFile(image);CloseHandle(map);CloseHandle(file);
 puts("PASS exact native PE:17 hook signatures and isolated relocations, native primary restoration, grapple target/launch and parameter ABI");
}
static unsigned char player[0x4000],fpp[0x900],mainWeapon[0x680],leftWeapon[0x680],model[0x440],controlTable[0x218],throwController[0x220],fireController[0x220],ropeController[0x400],bowController[0x100],header[24],item[0x180],descriptor[0x100];
static unsigned char tools[16],parameters[0x5800],parameterOwner[0x1410],ropeEntity[16];
static DWORD tls;static unsigned char tlsGlobal[8],tlsManager[16];static unsigned char selectedEntries[32]{},primaryEntries[32]{},replacementItem[0x180]{},foreignItem[0x180]{},foreignDescriptor[0x100]{};static uintptr_t modules[3];static MotionProbe::Frame frame;static M outer,localHolder,applied,barrel;static bool isFire=true;
static void Compose(){applied=ArmIkMath::Compose(outer,localHolder);}
static void SetRoot(void*,const void* m){memcpy(outer.v,m,48);Compose();}
static void SetLocal(void*,int,const float* m){memcpy(localHolder.v,m,48);Compose();}
static void SetWorld(void* object,int,const float* m){Check(object==leftWeapon,"only accessory model written");M value,inverse;memcpy(value.v,m,48);Check(ArmIkMath::Inverse(outer,inverse),"native root inverse");localHolder=ArmIkMath::Compose(inverse,value);Compose();}
static int Element(void*,const char* name){return !strcmp(name,"holder")?0:!strcmp(name,"barrel")&&isFire?1:-1;}
static const float* Local(void*,int id){return id?barrel.v:localHolder.v;}
static const float* World(void*,int id){static M muzzle;Check(id==0||id==1,"native element index");if(!id)return applied.v;muzzle=ArmIkMath::Compose(applied,barrel);return muzzle.v;}
static const float* Root(void*){return outer.v;}
static bool Prepare(const NativeRifle::State& s){Check(s.weapon==Ptr(leftWeapon),"accessory cache prepare owner");return true;}
static unsigned vectorCalls{},throwCalls{},pressCalls{},setCalls{},updateCalls{},actionCalls{},ropeCalls{},fireCalls{};static bool nullVector{},expectTransaction=true,lastEnabled{},lastActionRepeat{};
static void* OriginalVector(void*,void* out){++vectorCalls;if(out){V v{0,0,20};memcpy(out,&v,12);}return nullVector?nullptr:out;}
static float OriginalInput(void*,unsigned action){return action==0xfb?.8f:.2f;}
static unsigned lateAimCalls{};
static uintptr_t OriginalLateAim(void*,void* velocity,void* target){++lateAimCalls;V head{0,0,-1},point{80,30,4};memcpy(velocity,&head,12);memcpy(target,&point,12);return 0xfedcba9876543210ull;}
static void OriginalThrow(void* c){++throwCalls;if(!expectTransaction)return;Check(NativeAccessory::transactionController==Ptr(c),"exact frozen throw transaction");V p{},v{};Check(NativeAccessory::ThrowOrigin(c,&p)==&p&&NativeAccessory::ThrowVelocity(c,&v)==&v,"original native pointer ABI");const auto token=NativeAccessory::transaction;Near(p.x,token.position.x);Near(p.z,token.position.z);if(token.mode==Mode::Throwable){Near(v.x,token.velocity.x);Near(v.z,token.velocity.z);}else{Near(v.z,-20);V spread{.2f,0,-.9797959f},target{};auto first=spread;const auto expected=NativeAccessory::KnifeAim(bowController,&spread,&target,MotionProbe::gameModule+0x159c9fd);Check(expected==0,"tracked knife removes native head auto-aim target");Near(spread.x,first.x);Near(spread.z,first.z);Near(target.x,0);Check(NativeAccessory::KnifeAim(bowController,&spread,&target,MotionProbe::gameModule+1)==0xfedcba9876543210ull,"foreign knife-aim caller retains full native result");Near(spread.z,-1);}
 NativeAccessory::input.direction={1,0,0};V still{};NativeAccessory::ThrowVelocity(c,&still);Near(still.z,v.z);
}
static void OriginalPress(void*){++pressCalls;}
static void OriginalSet(void*,bool enabled,bool immediate,bool extra){++setCalls;lastEnabled=enabled;Check(immediate&&!extra,"full native firing setter arguments");}
static float expectedDelta=.02f;static void OriginalUpdate(void*,float delta){++updateCalls;Near(delta,expectedDelta);}
static void OriginalAction(void* c,unsigned action,float value,bool repeat){++actionCalls;Check(action==0xfb&&!repeat,"native action arguments");if(value>0)NativeAccessory::FirePress(c);}
static void OriginalRope(void*,unsigned action,float value,bool repeat){++ropeCalls;Check(action==0xfb,"rope native action arguments");lastEnabled=value>0;lastActionRepeat=repeat;}
static unsigned rayCalls{},targetCalls{},launchCalls{},nativeTargets{},nativePreparations{};static bool rayMiss{},targetScoped{},targetThrows{},queryCallsTarget{};static V lastStart{},lastFinish{},lastDirection{};static float lastSpeed{};static const void* lastAttachment{};static bool lastFlag{};
static bool OriginalRay(void* t,void* p,const float* start,float* end,NativeWorldContact::Collision* hit){Check(t==tools&&p==player,"native world ray exact tools and ignored player");++rayCalls;if(rayMiss)return false;for(unsigned n=0;n<3;++n)end[n]=start[n]+(end[n]-start[n])*.5f;hit->normal[1]=1;return true;}
static void OriginalTarget(void* c){
 ++nativeTargets;if(!targetScoped)return;
 Check(c==ropeController&&NativeAccessory::ropeQueryController==Ptr(c),"native target retains exact controller and hand scope");
 const auto input=NativeAccessory::Snapshot();V d{},p{};
 Check(MotionProbe::Direction(player+0x1b0,&d)==&d&&MotionProbe::Position(player+0x1b0,&p)==&p,"native target still consumes existing direct player getter adapters");
 Near(d.x,input.direction.x);Near(d.z,input.direction.z);Near(p.x,input.position.x);Near(p.y,input.position.y);Near(p.z,input.position.z);
 if(targetThrows)throw 7;
 // The real target routine readies the native item and requests activation
 // near15d1b82/15d1baa. A setter-only fixture previously missed this contract.
 ++nativePreparations;Put(ropeController,0x150,0x1234);Put(ropeController,0x304,1);
 const V forwardFallback{80,30,4};memcpy(ropeController+0x2e8,&forwardFallback,12);
}
static void OriginalRopeSet(void* c,const V* point,const V* normal,unsigned short flags,unsigned mode,uintptr_t entity,uintptr_t part,const V* alternate){Check(c==ropeController&&flags==0&&!entity&&!part&&(mode==1||mode==2),"native world rope setter complete argument contract");Check(point&&normal&&alternate,"native rope vectors");Check(ArmIkMath::Length(*alternate)==0,"static hit must not override its destination with the launch origin");++targetCalls;memcpy(ropeController+0x2e8,point,12);memcpy(ropeController+0x2f4,normal,12);memcpy(ropeController+0x1f8,alternate,12);Put(ropeController,0x304,mode);}
static uintptr_t OriginalRopeLaunch(void*,const V* start,const V* finish,const V* direction,float speed,const void* attachment,bool flag){++launchCalls;lastStart=*start;lastFinish=*finish;lastDirection=*direction;lastSpeed=speed;lastAttachment=attachment;lastFlag=flag;return 0xfedcba9876543210ull;}
static unsigned flightCalls{};static V lastTail{};static float flightTime{};static const V* lastSecondary{};
static void* OriginalFlight(void* object,void* out,const V* hand,float delta,const V* secondary){Check(object==ropeEntity,"flight owned object forwarding");++flightCalls;lastTail=*hand;lastSecondary=secondary;flightTime+=delta;if(out)memcpy(out,hand,12);return reinterpret_cast<void*>(0xfedcba9876543210ull);}
static unsigned throwUpdates{},restores{},queryCalls{},priorVectors{};static bool queryScoped{},restoreBlocked{};
static void OriginalThrowUpdate(void*,float delta){++throwUpdates;Near(delta,.02f);}
static void OriginalRestore(void* p){Check(p==player,"restore only local previous primary slot");++restores;if(!restoreBlocked)Put(fpp,0x888,Ptr(mainWeapon));}
static bool PreviousPlayerVector(uintptr_t,uintptr_t,void*){++priorVectors;return false;}
static void OriginalQuery(void* c,float delta){
 ++queryCalls;Near(delta,.02f);V d{},p{};
 Check(MotionProbe::Direction(player+0x1b0,&d)==&d&&MotionProbe::Position(player+0x1b0,&p)==&p,"existing player getter returns and adapters retained");
 if(queryScoped){Near(d.x,.6f);Near(d.z,-.8f);Near(p.x,-.4f);Near(p.y,.8f);Near(p.z,-.3f);}
 else{Near(d.x,0);Near(d.z,20);Near(p.z,20);}
 if(queryCallsTarget){const auto prior=NativeAccessory::ropeQuery;const auto controller=NativeAccessory::ropeQueryController;NativeAccessory::RopeTarget(c);Check(NativeAccessory::ropeQueryController==controller&&NativeAccessory::ropeQuery.sample==prior.sample,"nested target restores enclosing native query scope");}
}
static uintptr_t OriginalFire(void* c,void* target,bool flag){++fireCalls;Check(!target&&!flag,"firearm full native spawn arguments");auto& s=NativeRifle::shot;Check(s.accessoryLeft&&s.handIndex==0&&s.weapon==Ptr(leftWeapon),"left slot fire transaction independent of primary weapon");V p{},d{},m{};Check(NativeRifle::Position(Ptr(player),MotionProbe::gameModule+0x159b0bb,&p),"native actor origin replaced only in shot");Check(NativeRifle::Direction(Ptr(c),MotionProbe::gameModule+0x159b11e,&d),"native firing direction");Check(NativeRifle::ProjectileOrigin(Ptr(player),MotionProbe::gameModule+0x159afe0,1,&m),"left inventory muzzle origin");Near(p.x,s.position[0]);Near(p.z,s.position[2]);Near(d.z,s.direction[2]);Near(m.z,p.z);Check(!NativeRifle::ProjectileOrigin(Ptr(player),MotionProbe::gameModule+0x159afe0,0,&m),"accessory transaction cannot target right inventory");return 0xfedcba9876543210ull;}
static void Setup(){
 MotionProbe::gameModule=Ptr(VirtualAlloc(nullptr,0x2a90000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));Check(MotionProbe::gameModule,"isolated native sentinel region");engine=Ptr(VirtualAlloc(nullptr,0x19b1000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));Check(engine,"isolated TLS manager region");Put(reinterpret_cast<void*>(engine),0x19b09c8,Ptr(tlsGlobal));Put(tlsGlobal,0,Ptr(tlsManager));tls=TlsAlloc();Check(tls!=TLS_OUT_OF_INDEXES,"fixture TLS allocation");Put(tlsManager,8,tls);TlsSetValue(tls,reinterpret_cast<void*>(1));auto g=MotionProbe::gameModule;
 Put(player,0,g+0x2479b40);Put(player,0x420,Ptr(fpp));Put(fpp,0,g+0x247b848);Put(fpp,0x40,Ptr(player));Put(fpp,0x5b8,g+0x247c438);Put(fpp,0x888,Ptr(mainWeapon));Put(fpp,0x890,Ptr(leftWeapon));
 for(auto w:{mainWeapon,leftWeapon}){Put(w,0,g+0x273f3a0);Put(w,8,Ptr(model));Put(w,0x18,Ptr(model));Put(w,0x10,Ptr(controlTable));Put(w,0x128,Ptr(fpp)+0x5b8);}Put(controlTable,0x210,g+0x217ae0);
 modules[0]=Ptr(throwController);modules[1]=Ptr(fireController);modules[2]=Ptr(ropeController);Put(player,0x1c8,Ptr(modules)|(3ull<<48));Put(player,0x1d0,3ull|(3ull<<32));
 for(unsigned n=0;n<3;++n){Put(reinterpret_cast<void*>(modules[n]),0,g+(n==0?NativeAccessory::ThrowVtable:n==1?NativeAccessory::FireVtable:NativeAccessory::RopeVtable));Put(reinterpret_cast<void*>(modules[n]),8,Ptr(player));}
 Put(bowController,0,g+0x293acb0);Put(bowController,8,Ptr(player));Put(header,8,1);Put(item,0,g+0x29a1eb0);Put(item,0x48,Ptr(descriptor));Put(replacementItem,0,g+0x29a1eb0);Put(replacementItem,0x48,Ptr(descriptor));Put(foreignItem,0,g+0x29a1eb0);Put(foreignItem,0x48,Ptr(foreignDescriptor));Put(foreignDescriptor,0,g+0x271f328);Put(foreignDescriptor,0x84,0x1c<<8);Put(player,0x36c8,Ptr(selectedEntries));Put(player,0x36d0,1);Put(player,0x3700,0);Put(selectedEntries,8,Ptr(item));Put(descriptor,0,g+0x271f328);Put(throwController,0x168,Ptr(header));Put(throwController,0x170,Ptr(item));Put(fireController,0x1f8,1);fireController[0x10]=1;
 outer=Pose();outer.v[0]=outer.v[5]=outer.v[10]=.7f;localHolder=Pose();Compose();barrel=Pose(0,.1f,.6f);barrel.v[0]=barrel.v[10]=0;barrel.v[2]=1;barrel.v[8]=-1;
 NativeRifle::installed=true;MotionProbe::nativeAimEnabled=true;NativeRifle::rootMatrix=&Root;NativeRifle::elementId=&Element;NativeRifle::localMatrix=&Local;NativeRifle::worldMatrix=&World;NativeRifle::setLocal=&SetLocal;NativeRifle::setWorld=&SetWorld;NativeRifle::prepare=&Prepare;MotionProbe::transformOriginal=&SetRoot;
 NativeRifle::state={};NativeRifle::state.position[0]=42;NativeClaw::state={};NativeClaw::state.position[0]=77;
 NativeAccessory::installed=true;NativeAccessory::faulted=false;NativeAccessory::gesture={};NativeAccessory::input={};NativeAccessory::release={};NativeAccessory::velocity={};NativeAccessory::lastGripEpoch=NativeRifle::gripEpoch.load();NativeAccessory::moduleOwner=0;NativeAccessory::state={};NativeAccessory::throwLease={};NativeAccessory::consumedRelease=NativeAccessory::processedButtons=NativeAccessory::lastInputItem=0;NativeAccessory::cancelUntil=0;NativeAccessory::ropeQuery={};NativeAccessory::ropeQueryController=0;NativeRifle::supportConsumed=false;NativeAccessory::managedThrowDescriptor=0;NativeAccessory::fireSelection=false;
 NativeRifle::accessoryCurrent=&NativeAccessory::Current;NativeRifle::accessoryManaged=&NativeAccessory::ManagedFire;NativeRifle::accessoryCanFire=&NativeAccessory::FireAllowed;NativeRifle::accessoryUi=&NativeAccessory::AimForUi;NativeRifle::accessoryOwnsLeft=&NativeAccessory::OwnsLeft;
 NativeAccessory::positionOriginal=NativeAccessory::directionOriginal=NativeAccessory::ropeDirectionOriginal=NativeAccessory::throwOriginOriginal=NativeAccessory::throwVelocityOriginal=&OriginalVector;NativeAccessory::knifeAimOriginal=&OriginalLateAim;NativeAccessory::inputOriginal=&OriginalInput;NativeAccessory::throwOriginal=&OriginalThrow;NativeAccessory::firePressOriginal=&OriginalPress;NativeAccessory::fireSetOriginal=&OriginalSet;NativeAccessory::fireUpdateOriginal=&OriginalUpdate;NativeAccessory::fireAction=&OriginalAction;NativeAccessory::ropeActionOriginal=&OriginalRope;NativeRifle::spawnOriginal=&OriginalFire;NativeAccessory::throwUpdateOriginal=&OriginalThrowUpdate;NativeAccessory::restorePrimary=&OriginalRestore;NativeAccessory::ropeQueryOriginal=&OriginalQuery;NativeAccessory::ropeTargetOriginal=&OriginalTarget;NativeAccessory::ropeSet=&OriginalRopeSet;NativeAccessory::ropeLaunchOriginal=&OriginalRopeLaunch;NativeAccessory::ropeFlightOriginal=&OriginalFlight;NativeAccessory::ropeShot={};NativeWorldContact::installed=true;NativeWorldContact::ray=&OriginalRay;Put(player,0x38c8,Ptr(tools));Put(tools,0,MotionProbe::gameModule+0x2834290);Put(player,0x38e8,0);Put(player,0x6b0,Ptr(parameterOwner));Put(parameterOwner,0x1400,Ptr(parameters));float nativeRange=20,nativeQueryLength=10;memcpy(parameters+0x2b60,&nativeRange,4);memcpy(parameters+0x5780,&nativeQueryLength,4);Put(ropeEntity,0,MotionProbe::gameModule+NativeAccessory::GrapnelVtable);Put(ropeController,0x1a8,Ptr(ropeEntity));rayMiss=false;
 frame={};frame.player=Ptr(player);frame.fpp=Ptr(fpp);frame.weapon=Ptr(mainWeapon);auto b=Pose();memcpy(frame.base,b.v,48);frame.valid[0]=frame.valid[1]=frame.gripValid[0]=frame.gripValid[1]=true;frame.controllers.focused=true;frame.controllers.buttons.hand[0].active=frame.controllers.buttons.hand[1].active=true;
 auto left=Pose(-.4f,.8f,-.3f),right=Pose(.4f,.8f,-.3f);memcpy(frame.world[0],left.v,48);memcpy(frame.gripWorld[0],left.v,48);memcpy(frame.world[1],right.v,48);memcpy(frame.gripWorld[1],right.v,48);
 for(auto& p:frame.controllers.grip){p.active=p.valid=true;p.flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;}
 MotionProbe::localWeapon=frame.weapon;Put(player,0x35f0,Ptr(primaryEntries));Put(player,0x35f8,1);Put(primaryEntries,8,Ptr(foreignItem));Put(player,0x3628,0);
}
static ControllerButtons Sample(float grip,float trigger,bool refresh=false,bool nativeUpdate=true){clockMs+=20;frame.tick=clockMs;frame.controllers.time=int64_t(clockMs)*1000000;frame.controllers.sequence++;frame.controllers.buttons.sampledMs=clockMs;frame.controllers.buttons.hand[0].squeeze=grip;frame.controllers.buttons.hand[0].trigger=trigger;MotionProbe::latest=frame;ControllerButtons b=frame.controllers.buttons;b.motionMode=MotionProbe::nativeAimEnabled&&!MapPanel::visible;NativeAccessory::UpdateInput(b,frame.controllers.focused,true);if(refresh)NativeAccessory::Refresh();if(nativeUpdate)NativeAccessory::ThrowUpdate(throwController,.02f);return b;}
static void SetMode(Mode mode){if(NativeAccessory::state.holderApplied)NativeRifle::RestoreHolder(NativeAccessory::state);NativeAccessory::state={};NativeRifle::accessoryWeapon=0;isFire=mode==Mode::Shot;Put(leftWeapon,0,MotionProbe::gameModule+(isFire?0x273f3a0:0x273e378));throwController[0x10]=mode==Mode::Knife||mode==Mode::Throwable;ropeController[0x10]=mode==Mode::Rope;Put(descriptor,0,MotionProbe::gameModule+(mode==Mode::Shot?0x271f328:mode==Mode::Rope?0x2726210:0x272bb08));Put(descriptor,0x84,(mode==Mode::Shot?0x1e:mode==Mode::Rope?0x39:mode==Mode::Knife?0x2e:0x21)<<8);}
static void Runtime(){
 Setup();Sample(0,0);auto b=Sample(1,0,true);Check(b.hand[0].trigger==1&&!NativeAccessory::CanFire(Ptr(player)),"production grip readies but cannot fire");NativeRifle::State s;Check(NativeAccessory::Current(s)&&s.handIndex==0&&s.accessoryLeft,"typed local accessory refreshed on left");Near(s.hand[3],-.4f);Near(ArmIkMath::Length(ArmIkMath::Column(applied,0)),1);Near(ArmIkMath::Length(ArmIkMath::Column(applied,1)),1);Near(NativeRifle::state.position[0],42);Near(NativeClaw::state.position[0],77);
 auto before=pressCalls;NativeAccessory::FirePress(fireController);NativeAccessory::FireSet(fireController,true,true,false);Check(pressCalls==before&&!lastEnabled,"grip preparation cannot begin firing or spend native shot");
 b=Sample(1,1,true);Put(leftWeapon,8,Ptr(model)+8);Check(!NativeAccessory::FireAllowed(Ptr(player)),"unavailable visible pose blocks a shot instead of native head aim");Put(leftWeapon,8,Ptr(model));Check(NativeAccessory::FireAllowed(Ptr(player)),"restored matching model permits native shot");auto callbacks=actionCalls;expectedDelta=0;NativeAccessory::FireUpdate(fireController,0);expectedDelta=.02f;TlsSetValue(tls,reinterpret_cast<void*>(2));NativeAccessory::FireUpdate(fireController,.02f);Check(actionCalls==callbacks,"paused/render context cannot dispatch native fire actions");TlsSetValue(tls,reinterpret_cast<void*>(1));NativeAccessory::FireUpdate(fireController,.02f);Check(pressCalls==before+1&&NativeAccessory::CanFire(Ptr(player)),"raw trigger edge reaches gameplay native action");callbacks=actionCalls;TlsSetValue(tls,reinterpret_cast<void*>(2));NativeAccessory::FireUpdate(fireController,.02f);TlsSetValue(tls,reinterpret_cast<void*>(1));NativeAccessory::FireUpdate(fireController,.02f);Check(actionCalls==callbacks,"render visits cannot repeat an already dispatched trigger edge");Check(NativeRifle::Spawn(fireController,nullptr,false)==0xfedcba9876543210ull,"full native shot return preserved");float aim[3];Check(NativeRifle::AimForUi(aim),"accessory reticle provider");Near(aim[2],-1);M hand;uintptr_t held{};Check(ArmsIK::HolderTarget(frame,0,hand,held)&&held==Ptr(leftWeapon),"IK uses same accessory grip");
 Sample(1,0);NativeAccessory::FireUpdate(fireController,.02f);Check(!lastEnabled,"trigger release stops native firing but leaves grip held");auto fired=fireCalls;Check(NativeRifle::Spawn(fireController,nullptr,false)==0&&fireCalls==fired,"blocked shot never reaches native spawn");
 V out{};auto vectors=vectorCalls;Check(NativeAccessory::Position(ropeController,&out)==&out&&vectorCalls==vectors+1,"original vector always called once");Near(out.x,0);Near(out.z,20);nullVector=true;Check(NativeAccessory::Direction(ropeController,&out)==nullptr,"native null pointer result preserved");Near(out.z,20);nullVector=false;Near(NativeAccessory::InputValue(fireController,0xfb),0);Near(NativeAccessory::InputValue(fireController,0x123),.2f);
 auto oldOwner=Read<uintptr_t>(Ptr(ropeController)+8);Put(ropeController,8,Ptr(player)+8);NativeAccessory::Direction(ropeController,&out);Near(out.z,20);Put(ropeController,8,oldOwner);
 Sample(0,0);SetMode(Mode::Knife);Sample(0,0);Put(throwController,0x170,Ptr(foreignItem));auto unstable=Sample(1,0,true);Check(NativeAccessory::Snapshot().mode==Mode::Knife&&unstable.hand[0].trigger==1,"selected knives remain knives when temporary throw ref names a firearm");V foreignVector{};NativeAccessory::Direction(throwController,&foreignVector);Near(foreignVector.z,20);NativeAccessory::ThrowVelocity(throwController,&foreignVector);Near(foreignVector.z,20);auto nativePresses=pressCalls;NativeAccessory::FirePress(fireController);Check(pressCalls==nativePresses+1,"knife selection cannot block main firearm native press");expectTransaction=false;Put(throwController,0x120,0xca);auto nativeThrows=throwCalls;NativeAccessory::Throw(throwController);Check(throwCalls==nativeThrows+1,"unrelated native temporary throw item forwards without accessory cancellation");expectTransaction=true;Put(throwController,0x120,0xfb);NativeAccessory::Throw(throwController);Check(throwCalls==nativeThrows+1,"gadget action cannot throw unrelated primary weapon");Sample(0,0);Put(throwController,0x170,Ptr(item));Sample(1,0,true);Check(NativeAccessory::state.aimUtility,"native knife mesh aims with left aim pose");Sample(1,1);Put(throwController,0x170,Ptr(replacementItem));auto count=throwCalls;NativeAccessory::Throw(throwController);Check(throwCalls==count+1&&NativeAccessory::transactionController==0,"replacement inventory ref with same descriptor fires once and restores TLS");NativeAccessory::Throw(throwController);Check(throwCalls==count+1,"duplicate native callback cannot repeat a knife");auto draining=Sample(1,0);Check(draining.hand[0].trigger==0,"knife trigger release cannot restart active native throw");Sample(0,0);NativeAccessory::Throw(throwController);Check(throwCalls==count+1,"ungripping knife does not spend ammo");
 SetMode(Mode::Throwable);Sample(0,0);Sample(1,0,true);NativeAccessory::velocity.Reset();frame.controllers.grip[0].pose.position.x=.02f;Sample(1,0);frame.controllers.grip[0].pose.position.x=.04f;Sample(0,0);Check(NativeAccessory::release.valid,"production physical release captured");Near(NativeAccessory::release.velocity.x,3.2f);NativeAccessory::Throw(throwController);Check(throwCalls==count+2,"physical throw uses native inventory once");
 Sample(1,0);frame.controllers.focused=false;Sample(1,0);NativeAccessory::Throw(throwController);Check(throwCalls==count+2,"focus cancellation cannot launch grenade");frame.controllers.focused=true;Sample(1,0);Check(!NativeAccessory::Busy(),"held grip after focus loss cannot rearm");Sample(0,0);Sample(1,0);MapPanel::visible=1;Sample(1,0);NativeAccessory::Throw(throwController);Check(throwCalls==count+2,"menu cancellation cannot throw");MapPanel::visible=0;Sample(0,0);
 SetMode(Mode::Rope);ropeController[0x10]=0;auto prepared=Sample(1,0);Check(prepared.hand[0].trigger==0&&NativeAccessory::Snapshot().mode==Mode::Rope,"selected hook is known before activation and grip sends no native fire");auto rc=ropeCalls;NativeAccessory::RopeAction(ropeController,0xfb,1,false);Check(ropeCalls==rc,"inactive hook cannot fire from grip action");auto trigger=Sample(1,1);Check(trigger.hand[0].trigger==1,"hook trigger supplies actual native action");NativeAccessory::RopeAction(ropeController,0xfb,1,false);Check(ropeCalls==rc+1,"actual trigger starts hook exactly through native action");auto up=Sample(1,0);Check(up.hand[0].trigger==0,"hook trigger release preserves native release");Check(NativeRifle::AimForUi(aim),"hook reticle follows left aim before native activation");Near(aim[2],-1);
 Sample(0,0);SetMode(Mode::Throwable);
 const auto savedPrimary=NativeRifle::state;auto& primary=NativeRifle::state;primary.player=Ptr(player);primary.fpp=Ptr(fpp);primary.weapon=Ptr(mainWeapon);primary.model=Ptr(model);primary.valid=primary.holderApplied=true;primary.tick=clockMs;primary.handIndex=1;primary.grip.hasSupport=true;primary.grab.held=true;
 Sample(0,0);primary.tick=clockMs;auto support=Sample(1,0);Check(support.hand[0].trigger==0&&!NativeAccessory::Busy(),"existing authored support grip owns squeeze before accessory");NativeRifle::state=savedPrimary;Sample(0,0);
 Put(mainWeapon,0,MotionProbe::gameModule+0x273c2b8);Sample(1,0);Check(!NativeAccessory::Busy(),"left bow hand cannot ready an accessory");Put(mainWeapon,0,MotionProbe::gameModule+0x273f3a0);Sample(0,0);
 Sample(1,0);frame.gripValid[0]=false;Sample(1,0);Check(!NativeAccessory::Busy()&&!NativeAccessory::release.valid,"left tracking loss cancels without launch");frame.gripValid[0]=true;Sample(1,0);Check(!NativeAccessory::Busy(),"tracking return with held grip waits for neutral");Sample(0,0);Sample(1,0);
 ++NativeRifle::gripEpoch;Sample(1,0);Check(!NativeAccessory::Busy()&&!NativeAccessory::release.valid,"recenter/attachment epoch cancels preparation");Sample(0,0);Sample(1,0);clockMs+=101;Check(!NativeAccessory::Busy(),"stale pose cannot keep accessory readied");Sample(0,0);Sample(1,0);MotionProbe::nativeAimEnabled=false;auto native=Sample(0,.8f);Check(native.hand[0].trigger==.8f,"F3 off keeps native LT input");NativeAccessory::Throw(throwController);Check(throwCalls==count+2,"F3 disable cancels pending grip release");clockMs+=1001;expectTransaction=false;NativeAccessory::Throw(throwController);Check(throwCalls==count+3,"native F3-off throw forwarding restored after cancellation drain");
 TlsFree(tls);VirtualFree(reinterpret_cast<void*>(engine),0,MEM_RELEASE);VirtualFree(reinterpret_cast<void*>(MotionProbe::gameModule),0,MEM_RELEASE);
 puts("PASS stage77 selected-accessory classification, drained knife rearm, trigger-only hook, untouched native grenade transform and actual throw velocity; late knife aim/native spread and foreign forwarding; production accessory: independent typed left mesh/cache/IK/muzzle/reticle; shot/knife/throw/rope controls; native pointer/64-bit result and argument forwarding; foreign/null/focus/menu/F3 lifecycle and canceled/duplicate ammo guards; primary/claw poses unchanged");
}
static void HandoffAndGrapple(){
 Setup();SetMode(Mode::Throwable);Put(throwController,0x40,uintptr_t(-1));Sample(0,0);Sample(1,0);
 Check(NativeAccessory::throwLease.player==Ptr(player),"native accessory preparation owns one reversible primary lease");
 Put(fpp,0x888,0);auto before=restores;Sample(0,0);
 Check(restores==before&&NativeAccessory::release.valid,"release preserves pending real throw before primary handoff");
 NativeAccessory::Throw(throwController);Put(throwController,0x40,4);Sample(0,0);
 Check(restores==before,"committed native throw keeps its recovery before restoration");
 Put(throwController,0x40,uintptr_t(-1));Sample(0,0);
 Check(restores==before+1&&Read<uintptr_t>(Ptr(fpp)+0x888)==Ptr(mainWeapon),"recorded idle throw with missing primary restores native saved main slot");
 Sample(0,0);Check(!NativeAccessory::throwLease.player,"completed handoff retires lease");Sample(0,0);
 Sample(1,0);Put(fpp,0x888,0);Put(throwController,0x40,0);NativeRifle::supportConsumed=true;auto ammo=throwCalls;Sample(1,0);
 Check(NativeAccessory::Snapshot().held&&!NativeRifle::supportConsumed&&throwCalls==ammo,"readied accessory keeps left hand when it enters a primary support grip");
 frame.controllers.focused=false;Sample(1,0);frame.controllers.focused=true;
 Check(!NativeAccessory::Snapshot().held&&!NativeAccessory::release.valid,"focus cancellation requests native handoff without a throwable release token");
 Put(throwController,0x40,uintptr_t(-1));before=restores;auto updates=throwUpdates;
 TlsSetValue(tls,reinterpret_cast<void*>(2));NativeAccessory::ThrowUpdate(throwController,.02f);
 Check(restores==before&&throwUpdates==updates+1,"render visit runs original once without dispatching primary restoration");
 TlsSetValue(tls,reinterpret_cast<void*>(1));NativeAccessory::ThrowUpdate(fireController,.02f);
 Check(restores==before,"foreign native update cannot service the throw lease");
 NativeAccessory::ThrowUpdate(throwController,.02f);Sample(1,0);
 Check(restores==before+1&&throwCalls==ammo,"support handoff restores primary without spending grenade ammo");
 Check(!NativeAccessory::Busy(),"held support squeeze cannot start another accessory preparation during handoff");
 Sample(0,0);SetMode(Mode::Knife);Sample(0,0);Put(throwController,0x40,0);Sample(1,0);Sample(1,1);NativeAccessory::Throw(throwController);
 auto savedPrimary=NativeRifle::state;auto& primary=NativeRifle::state;primary.player=Ptr(player);primary.fpp=Ptr(fpp);primary.weapon=Ptr(mainWeapon);primary.model=Ptr(model);primary.valid=primary.holderApplied=true;primary.tick=clockMs;primary.handIndex=1;primary.grip.hasSupport=true;primary.grab.held=true;NativeRifle::supportConsumed=true;const auto knifeCount=throwCalls;const auto knifeSerial=NativeAccessory::gesture.serial;
 Sample(1,1);Check(NativeAccessory::Snapshot().held&&NativeAccessory::Snapshot().fire&&!NativeRifle::state.grab.held&&!NativeRifle::supportConsumed&&NativeAccessory::gesture.serial==knifeSerial&&!NativeAccessory::throwLease.releasedAt,"exact knife trigger-held/support-overlap sequence retains accessory ownership without cancel/release");NativeAccessory::Throw(throwController);Check(throwCalls==knifeCount,"support overlap cannot repeat knife ammo consumption");NativeRifle::state=savedPrimary;Sample(1,0);
 Check(NativeAccessory::gesture.knifeWaiting,"active native knife recovery retains release");
 clockMs+=121;Put(throwController,0x40,uintptr_t(-1));auto rearmed=Sample(1,0);
 Check(throwController[0x10]&&rearmed.hand[0].trigger==1&&!NativeAccessory::gesture.knifeWaiting,"native idle state rearms knife even while controller remains enabled");
 Sample(0,0);Sample(0,0);Sample(0,0);
 Put(fpp,0x888,0);Put(throwController,0x170,Ptr(foreignItem));before=restores;NativeAccessory::release={};
 NativeAccessory::throwLease={Ptr(player),Ptr(fpp),Ptr(throwController),Ptr(descriptor),clockMs};NativeAccessory::ThrowUpdate(throwController,.02f);
 Check(restores==before+1,"temporary native primary ref cannot abandon selected-knife handoff while primary model is missing");
 NativeAccessory::ThrowUpdate(throwController,.02f);Put(throwController,0x170,Ptr(item));
 Put(fpp,0x888,0);restoreBlocked=true;before=restores;NativeAccessory::release={};
 NativeAccessory::throwLease={Ptr(player),Ptr(fpp),Ptr(throwController),Ptr(descriptor),clockMs};
 for(unsigned n=0;n<3;++n){clockMs+=251;NativeAccessory::ThrowUpdate(throwController,.02f);}
 Check(restores==before+3,"failed native restoration has bounded attempts");clockMs+=501;NativeAccessory::ThrowUpdate(throwController,.02f);
 Check(!NativeAccessory::throwLease.player&&restores==before+3,"failed restoration cannot permanently suppress future accessory grips");
 restoreBlocked=false;Put(fpp,0x888,Ptr(mainWeapon));
 Sample(0,0);throwController[0x10]=0;NativeAccessory::release={};before=restores;auto nativeUpdateCount=throwUpdates;
 NativeAccessory::throwLease={Ptr(player),Ptr(fpp),Ptr(throwController),Ptr(descriptor),clockMs-5000,clockMs-4000,1};Sample(0,0,false,false);
 Check(!NativeAccessory::throwLease.player&&restores==before&&throwUpdates==nativeUpdateCount,"recorded inactive throw/returned rifle retires stale lease without any future native throw update");
 Sample(1,0);Check(NativeAccessory::Busy(),"accessory input works again after inactive-module handoff bookkeeping");Sample(0,0);Sample(0,0);
 Sample(0,0);SetMode(Mode::Rope);Sample(0,0);Sample(1,0);
 frame.world[0][2]=-.6f;frame.world[0][10]=.8f;Sample(1,0);
 NativeAccessory::previousPlayerDirection=NativeAccessory::previousPlayerPosition=&PreviousPlayerVector;
 MotionProbe::directionOriginal=MotionProbe::positionOriginal=&OriginalVector;
 MotionProbe::directionAdapter=&NativeAccessory::PlayerDirection;MotionProbe::positionAdapter=&NativeAccessory::PlayerPosition;
 auto prior=priorVectors,queries=queryCalls;queryScoped=true;NativeAccessory::RopeQuery(ropeController,.02f);
 Check(queryCalls==queries+1&&priorVectors==prior+2&&!NativeAccessory::ropeQueryController,"grapple native query runs once with left-hand direct player vectors and restores TLS/adapters");
 V outside{};MotionProbe::Direction(player+0x1b0,&outside);Near(outside.z,20);
 queryScoped=false;NativeAccessory::RopeQuery(throwController,.02f);
 Sample(0,0);NativeAccessory::RopeQuery(ropeController,.02f);
 Check(!NativeAccessory::ropeQueryController,"foreign or ungripped native query preserves native head inputs");
 Sample(1,0);Sample(1,1);auto rayCount=rayCalls;NativeAccessory::RopeAction(ropeController,0xfb,1,false);
 Check(rayCalls==rayCount+1&&NativeAccessory::ropeShot.hit,"grapple trigger performs one native left-hand world ray");
 auto nativeTargetCount=nativeTargets;auto preparations=nativePreparations;const auto scopeBefore=NativeAccessory::ropeQuery;const auto controllerBefore=NativeAccessory::ropeQueryController;targetScoped=true;
 NativeAccessory::RopeTarget(ropeController);Check(nativeTargets==nativeTargetCount+1&&nativePreparations==preparations+1&&Read<uintptr_t>(Ptr(ropeController)+0x150)==0x1234,"native grapple target/preparation routine runs exactly once before tracked target commit");
 Check(Read<unsigned>(Ptr(ropeController)+0x304)==2,"native target completion retains the frozen tracked hit");
 Check(NativeAccessory::ropeQueryController==controllerBefore&&NativeAccessory::ropeQuery.sample==scopeBefore.sample,"target restores prior player vector scope");
 targetThrows=true;bool caught=false;try{NativeAccessory::RopeTarget(ropeController);}catch(int value){caught=value==7;}targetThrows=false;
 Check(caught&&NativeAccessory::ropeQueryController==controllerBefore&&NativeAccessory::ropeQuery.sample==scopeBefore.sample,"target scope restores during native callback exception");
 queryCallsTarget=queryScoped=true;preparations=nativePreparations;NativeAccessory::RopeQuery(ropeController,.02f);Check(nativePreparations==preparations+1,"actual native query-to-target nesting preserves preparation");queryCallsTarget=queryScoped=targetScoped=false;
 V nativeStart{7,8,9},nativeFinish{},nativeDirection{0,1,0};const void* attached=descriptor;
 // Replay153fc93: a nonzero1f8 alternate wins over the primary2e8 hit.
 memcpy(&nativeFinish,ropeController+(ArmIkMath::Length(*reinterpret_cast<V*>(ropeController+0x1f8))>0?0x1f8:0x2e8),12);
 Near(nativeFinish.x,-.4f+.6f*10);Near(nativeFinish.z,-.3f-.8f*10);Check(ArmIkMath::Length(nativeFinish-NativeAccessory::ropeShot.pose.position)>9.9f,"native mesh destination reaches the wall rather than the old hand");
 NativeAccessory::input.position={.8f,1.3f,1.1f};
 Check(NativeAccessory::RopeLaunch(ropeEntity,&nativeStart,&nativeFinish,&nativeDirection,7.25f,attached,true,MotionProbe::gameModule+0x153fe14)==0xfedcba9876543210ull,"actual forward emission preserves native full64-bit result");
 Near(lastStart.x,.8f);Near(lastStart.y,1.3f);Near(lastFinish.x,nativeFinish.x);Near(lastFinish.z,nativeFinish.z);Near(lastDirection.y,1);Near(lastDirection.x,0);Near(lastSpeed,7.25f);Check(lastAttachment==attached&&lastFlag,"native destination/hit normal/speed/attachment/flag retained; current hand owns start");
 NativeAccessory::RopeLaunch(ropeEntity,&nativeStart,&nativeFinish,&nativeDirection,3.5f,nullptr,false,MotionProbe::gameModule+1);Near(lastStart.x,7);Near(lastFinish.x,nativeFinish.x);Near(lastSpeed,3.5f);Check(!lastAttachment&&!lastFlag,"foreign launch arguments remain native");
 TlsSetValue(tls,reinterpret_cast<void*>(2));NativeAccessory::RopeLaunch(ropeEntity,&nativeStart,&nativeFinish,&nativeDirection,3.5f,nullptr,false,MotionProbe::gameModule+0x15c57a7);Near(lastStart.x,7);auto targetCount=nativeTargets;NativeAccessory::RopeTarget(ropeController);Check(nativeTargets==targetCount+1,"non-gameplay grapple target/launch retain native behavior");TlsSetValue(tls,reinterpret_cast<void*>(1));
 // Existing native callbacks keep their native phase. Parameter substitution
 // performs no new ray, launch, or native dispatch on an animation callback.
 auto raysBefore=rayCalls;TlsSetValue(tls,nullptr);NativeAccessory::RopeLaunch(ropeEntity,&nativeStart,&nativeFinish,&nativeDirection,7.25f,attached,false,MotionProbe::gameModule+0x153fe14);Near(lastStart.x,.8f);Check(rayCalls==raysBefore,"forward callback on native worker thread dispatches no collision query");TlsSetValue(tls,reinterpret_cast<void*>(1));
 auto frozen=NativeAccessory::ropeShot;NativeAccessory::input.held=false;V tailOut{};V secondary{3,4,5};float priorTime=flightTime;auto priorFlights=flightCalls;
 for(auto caller:{0x15baa33,0x15c4c63,0x15c4f25,0x15cc8bd}){NativeAccessory::input.position.x+=1;const auto expected=NativeAccessory::input.position;Check(NativeAccessory::RopeFlight(ropeEntity,&tailOut,&nativeStart,.02f,&secondary,MotionProbe::gameModule+caller)==reinterpret_cast<void*>(0xfedcba9876543210ull),"flight full pointer result preserved");Near(lastTail.x,expected.x);Near(tailOut.x,expected.x);Check(lastSecondary==&secondary,"secondary native endpoint pointer retained");}
 Check(flightCalls==priorFlights+4&&fabsf(flightTime-priorTime-.08f)<.00001f&&!memcmp(&frozen,&NativeAccessory::ropeShot,sizeof(frozen)),"walking/released grip advances original flight once and retains frozen target/flight history");
 NativeAccessory::RopeFlight(ropeEntity,&tailOut,&nativeStart,.02f,&secondary,MotionProbe::gameModule+1);Near(lastTail.x,7);
 NativeAccessory::RopeFlight(ropeEntity,&tailOut,&nativeStart,.02f,&secondary,MotionProbe::gameModule+0x15bc1ae);Near(lastTail.x,7);
 MapPanel::visible=1;NativeAccessory::RopeFlight(ropeEntity,&tailOut,&nativeStart,.02f,&secondary,MotionProbe::gameModule+0x15c4f25);Near(lastTail.x,7);MapPanel::visible=0;
 Put(ropeEntity,0,MotionProbe::gameModule+1);NativeAccessory::RopeFlight(ropeEntity,&tailOut,&nativeStart,.02f,&secondary,MotionProbe::gameModule+0x15c4f25);Near(lastTail.x,7);Put(ropeEntity,0,MotionProbe::gameModule+NativeAccessory::GrapnelVtable);
 NativeAccessory::input.tick=clockMs-101;NativeAccessory::RopeFlight(ropeEntity,&tailOut,&nativeStart,.02f,&secondary,MotionProbe::gameModule+0x15c4f25);Near(lastTail.x,7);NativeAccessory::input.tick=clockMs;
 Put(ropeController,0xa0,9);Sample(1,0);Sample(1,1);rayMiss=true;auto busyRays=rayCalls;auto busyActions=ropeCalls;auto oldPoint=NativeAccessory::ropeShot.point;NativeAccessory::RopeAction(ropeController,0xfb,1,false);Check(rayCalls==busyRays&&ropeCalls==busyActions+1&&NativeAccessory::ropeShot.hit&&ArmIkMath::Length(NativeAccessory::ropeShot.point-oldPoint)==0&&NativeAccessory::InputValue(ropeController,0xfb)==1,"trigger during an attached grapple keeps its destination and forwards native reel/release");rayMiss=false;Put(ropeController,0xa0,-1);
 Sample(1,0);Sample(1,1);rayMiss=true;auto actionCount=ropeCalls;NativeAccessory::RopeAction(ropeController,0xfb,1,false);Check(ropeCalls==actionCount&&!NativeAccessory::ropeShot.hit&&NativeAccessory::InputValue(ropeController,0xfb)==0,"miss cannot reuse an old target or launch along native forward aim");rayMiss=false;
 NativeAccessory::RopeAction(ropeController,0xfb,1,true);Check(ropeCalls==actionCount,"native repeat cannot bypass failed grapple target acquisition");
 Sample(0,0);SetMode(Mode::Throwable);Sample(0,0);
 auto image=reinterpret_cast<void*>(MotionProbe::gameModule);const auto g=MotionProbe::gameModule;
 Put(image,0x272bb08-8,g+0x40000);Put(image,0x40000+12,0x40200);Put(image,0x272e7a8-8,g+0x40040);Put(image,0x40040,1);Put(image,0x40040+16,0x40100);Put(image,0x40100+8,2);Put(image,0x40100+12,0x40140);Put(image,0x40140,0x40180);Put(image,0x40144,0x401c0);Put(image,0x40180,0x40280);Put(image,0x401c0,0x40200);
 Put(descriptor,0,g+0x272e7a8);Put(descriptor,0x84,0x23<<8);Check(NativeAccessory::Selected(Ptr(player)).mode==Mode::Throwable,"actual Molotov-derived throwable hierarchy uses physical release mode");
 ammo=throwCalls;Sample(1,0,true);Sample(0,0);NativeAccessory::Throw(throwController);Check(throwCalls==ammo+1&&NativeAccessory::transactionController==0,"derived liquid throwable uses one native physical grip-release transaction");
 Put(descriptor,0,g+0x272e7b0);Check(NativeAccessory::Classify(Ptr(item),0)==Mode::Unknown,"unrelated native descriptor cannot borrow throwable behavior");
 MotionProbe::directionAdapter=&NativeRifle::BowDirection;MotionProbe::positionAdapter=&NativeRifle::Position;
 TlsFree(tls);VirtualFree(reinterpret_cast<void*>(engine),0,MEM_RELEASE);VirtualFree(reinterpret_cast<void*>(MotionProbe::gameModule),0,MEM_RELEASE);
 puts("PASS stage79 exact held-trigger knife/support overlap, inactive-module lease retirement, derived Molotov physical throw, native hand-ray grapple target/launch and full forwarding; gameplay/focus/ammo/native guards preserved");
 puts("PASS stage80 full native grapple target/preparation callback, scoped hand vectors, nested-query and exception restoration; tracked target committed afterward, launch ABI and foreign guards retained");
 puts("PASS stage81 recorded mesh-destination replay, native20m reach versus10m query length, actual forward-emission/hit-normal ABI, moving rope tail through released-grip locomotion, native integration history and active-rope target retention");
}
static void SettingsIsolation(){
 Setup();SetMode(Mode::Throwable);Sample(0,0);
 // Calibration rotates the rendered grip; release velocity still uses the
 // unmodified raw controller/world basis, with stick/head travel excluded.
 auto raw=Pose(-.4f,.8f,-.3f);memcpy(frame.rawGripWorld[0],raw.v,48);frame.rawGripValid[0]=true;
 auto calibrated=raw;calibrated.v[0]=calibrated.v[10]=0;calibrated.v[2]=1;calibrated.v[8]=-1;memcpy(frame.handWorld[0],calibrated.v,48);frame.handValid[0]=true;frame.controllers.grip[0].pose.orientation.w=1;NativeAccessory::velocity.Reset();
 Sample(1,0);frame.controllers.grip[0].pose.position.x+=.04f;Sample(1,0);Near(NativeAccessory::Snapshot().velocity.x,6.4f);Near(NativeAccessory::Snapshot().velocity.z,0);
 const auto throwsBefore=throwCalls;ModOptions::menuBlocked=true;Sample(1,1);Check(!NativeAccessory::Busy()&&!NativeAccessory::release.valid,"mod panel cancels prepared throwable without a release token");NativeAccessory::Throw(throwController);Check(throwCalls==throwsBefore,"menu navigation cannot emit a canceled throwable");ModOptions::menuBlocked=false;Sample(1,0);Check(!NativeAccessory::Busy(),"held grip after closing mod menu cannot rearm accessory");Sample(0,0);Sample(1,0);Check(NativeAccessory::Busy(),"neutral restores normal accessory preparation after mod menu");
 ModOptions::Set(ModOptions::Key::Accessories,0);Sample(0,0);Check(!NativeAccessory::Busy()&&!NativeAccessory::release.valid,"accessory setting off cancels preparation");clockMs+=1001;expectTransaction=false;auto native=Sample(0,.8f);Check(native.hand[0].trigger==.8f,"accessory setting off restores native LT after cancellation drain");ModOptions::Set(ModOptions::Key::Accessories,1);
 // No native gamepad poll occurs between menu close, neutral and preparation.
 // Worker observation must retain the real neutral sample without firing.
 NativeAccessory::throwLease={};NativeAccessory::gesture.Cancel();NativeAccessory::release={};Put(throwController,0x40,~uintptr_t(0));SetMode(Mode::Throwable);
 auto observe=[&](float grip,float trigger){clockMs+=20;frame.tick=clockMs;frame.controllers.time=int64_t(clockMs)*1000000;++frame.controllers.sequence;frame.controllers.buttons.sampledMs=clockMs;frame.controllers.buttons.hand[0].squeeze=grip;frame.controllers.buttons.hand[0].trigger=trigger;MotionProbe::latest=frame;NativeAccessory::ObserveControllerFrame(frame.controllers.buttons,true,true,true);};
 const auto originalThrows=throwCalls;const auto observedReadies=NativeAccessory::readies.load();ModOptions::menuBlocked=true;observe(0,0);Check(!NativeAccessory::Busy(),"menu observation cannot prepare gadget");ModOptions::menuBlocked=false;observe(0,0);Check((NativeAccessory::inputFlags&288)==288,"frame observer sees neutral and arms before first resumed pad poll");const auto earlierNeutral=frame.controllers.buttons;observe(1,0);Check(NativeAccessory::Busy()&&NativeAccessory::readies==observedReadies+1&&throwCalls==originalThrows,"first grip after observed neutral readies exactly once without native calls");
 NativeAccessory::ObserveControllerFrame(earlierNeutral,true,true,true);Check(NativeAccessory::Busy()&&!NativeAccessory::release.valid,"out-of-order neutral observation cannot release newer held grip");auto same=frame.controllers.buttons;same.motionMode=true;NativeAccessory::UpdateInput(same,true,true);Check(NativeAccessory::readies==observedReadies+1,"native pad poll cannot repeat already observed preparation");Near(NativeAccessory::Snapshot().position.x,raw.v[3]);Near(NativeAccessory::Snapshot().direction.z,-1);
 observe(0,0);Check(NativeAccessory::release.valid&&throwCalls==originalThrows,"frame observer queues physical release but does not execute native emission");expectTransaction=true;NativeAccessory::Throw(throwController);NativeAccessory::Throw(throwController);Check(throwCalls==originalThrows+1,"existing native throw callback consumes observed release once");
 observe(0,0);observe(1,0);ModOptions::menuBlocked=true;observe(0,0);NativeAccessory::Throw(throwController);Check(throwCalls==originalThrows+1&&!NativeAccessory::release.valid,"menu transition observed without pad polls cancels instead of throwing");ModOptions::menuBlocked=false;
 puts("PASS stage84 accessory frame observation: neutral retained across missing pad polls, one preparation/release, no native dispatch, duplicate poll/callback protection, unchanged raw hand aim and menu cancellation");
 VirtualFree(reinterpret_cast<void*>(MotionProbe::gameModule),0,MEM_RELEASE);VirtualFree(reinterpret_cast<void*>(engine),0,MEM_RELEASE);TlsFree(tls);
 puts("PASS stage82 calibrated release uses raw velocity basis, mod menu cancels without throwing, held-input release gate, accessory OFF native-input restoration");
}
static void Startup(const char* path){
 // Execute the real contact/accessory installers against an isolated relocated
 // PE copy. No instruction from that copy is called; native functions are only
 // bound. The paired source-order check covers the earlier source installer.
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"startup native PE open");
 auto map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto image=static_cast<unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(image,"startup native map");
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+reinterpret_cast<IMAGE_DOS_HEADER*>(image)->e_lfanew);
 auto copy=static_cast<unsigned char*>(VirtualAlloc(nullptr,nt->OptionalHeader.SizeOfImage,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));Check(copy,"isolated startup image");
 memcpy(copy,image,nt->OptionalHeader.SizeOfHeaders);auto sections=IMAGE_FIRST_SECTION(nt);
 for(unsigned n=0;n<nt->FileHeader.NumberOfSections;++n)memcpy(copy+sections[n].VirtualAddress,image+sections[n].VirtualAddress,sections[n].Misc.VirtualSize);
 const auto delta=Ptr(copy)-nt->OptionalHeader.ImageBase;const auto directory=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
 for(unsigned offset=0;offset<directory.Size;){auto block=reinterpret_cast<IMAGE_BASE_RELOCATION*>(copy+directory.VirtualAddress+offset);Check(block->SizeOfBlock>=8&&offset+block->SizeOfBlock<=directory.Size,"bounded PE relocation block");auto entries=reinterpret_cast<WORD*>(block+1);
  for(unsigned n=0;n<(block->SizeOfBlock-8)/2;++n){const auto type=entries[n]>>12;if(type==IMAGE_REL_BASED_DIR64){auto address=copy+block->VirtualAddress+(entries[n]&4095);uintptr_t value;memcpy(&value,address,8);value+=delta;memcpy(address,&value,8);}else Check(type==IMAGE_REL_BASED_ABSOLUTE,"supported PE relocation");}offset+=block->SizeOfBlock;
 }
 UnmapViewOfFile(image);CloseHandle(map);CloseHandle(file);MotionProbe::gameModule=Ptr(copy);
 NativeRifle::installed=true;NativeClaw::installed=true;MeleeProbe::installed=true;MeleeSource::installed=true;
 MeleeSource::previousDirection=&NativeRifle::BowDirection;MeleeProbe::positionAdapter=&MeleeSource::End;MotionProbe::directionAdapter=&MeleeSource::Direction;MotionProbe::positionAdapter=&NativeRifle::Position;
 ContactMelee::Install();Check(ContactMelee::installed&&ContactMelee::enabled&&NativeWorldContact::installed,"combined startup binds default contact damage and native world ray");
 Check(MH_Initialize()==MH_OK,"startup MinHook init");NativeAccessory::Install();
 Check(NativeAccessory::installed&&NativeAccessory::previousPlayerDirection==&MeleeSource::Direction,"accessory chains existing melee direction adapter");
 Check(MotionProbe::directionAdapter==&NativeAccessory::PlayerDirection&&MeleeProbe::positionAdapter==&MeleeSource::End&&MeleeSource::damageGate==&ContactMelee::Gate&&MeleeProbe::updateObserver==&ContactMelee::Tick&&ContactMelee::enabled,"accessory install retains native melee callbacks and default contact mode");
 MeleeSource::scope.used=true;MeleeSource::scope.player=0x40;MeleeSource::scope.hand=1;MeleeSource::scope.poses[1].direction[0]=.6f;MeleeSource::scope.poses[1].direction[1]=.8f;V out{};
 Check(MotionProbe::directionAdapter.load()(0x40,MotionProbe::gameModule+0xd15d52,&out),"melee direction remains reachable through installed accessory chain");Near(out.x,.6f);Near(out.y,.8f);
 Check(MH_Uninitialize()==MH_OK,"startup native-copy hooks removed");VirtualFree(copy,0,MEM_RELEASE);
 puts("PASS combined startup: real contact/accessory installers, default contact damage, native world-ray binding and melee direction chaining; no game code called");
}
int main(int argc,char** argv){Check(argc==2||argc==3,"native game DLL argument");if(argc==3){Check(!strcmp(argv[2],"--startup"),"startup check flag");Startup(argv[1]);return 0;}Gestures();Velocity();NativePe(argv[1]);Runtime();HandoffAndGrapple();SettingsIsolation();}
