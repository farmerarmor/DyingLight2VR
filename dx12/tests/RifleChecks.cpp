#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <intrin.h>
#include "MinHook.h"
#include "XrControllers.h"
static FILE* logFile=stdout;static uintptr_t engine{};
template<class T>T Read(uintptr_t address){T value{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&value,sizeof(value),&n);return value;}
struct ScreenStub {XrControllers::Status ControllerStatus(){return {};}};static ScreenStub screen;
#include "MotionProbe.h"
#include "NativeRifle.h"
#include "NativeClaw.h"
#include "MeleeProbe.h"
#include "CrosshairProjection.h"
static void Check(bool ok,const char* what){if(!ok){fprintf(stderr,"FAIL %s\n",what);exit(1);}}
static void Near(float a,float b){if(!(std::isfinite(a)&&fabsf(a-b)<.0002f))fprintf(stderr,"numeric actual=%.9g expected=%.9g delta=%.9g\n",double(a),double(b),double(a-b));Check(std::isfinite(a)&&fabsf(a-b)<.0002f,"numeric reference");}
static void Put(void* p,unsigned off,uintptr_t v){memcpy(static_cast<char*>(p)+off,&v,8);}
static float applied[12],outer[12],holderLocal[12]{1,0,0,0,0,1,0,0,0,0,1,0};static unsigned sets{};static uintptr_t lastWorldObject{};
static void Compose(){for(unsigned a=0;a<3;++a){for(unsigned b=0;b<3;++b){applied[a*4+b]=0;for(unsigned c=0;c<3;++c)applied[a*4+b]+=outer[a*4+c]*holderLocal[c*4+b];}applied[a*4+3]=outer[a*4+3];for(unsigned c=0;c<3;++c)applied[a*4+3]+=outer[a*4+c]*holderLocal[c*4+3];}}
static void Set(void*,const void* m){memcpy(outer,m,sizeof(outer));Compose();++sets;}
static uintptr_t restoredObject{};static unsigned restores{};
static bool deferred{};static unsigned commits{};static int fixtureHolder{};static bool smgAsset{},bowAsset{},smgShot{},crossbowShot{},leftBowShot{};
static void SetLocal(void* object,int index,const float* m){restoredObject=reinterpret_cast<uintptr_t>(object);++restores;Check(index==0||index==9,"only saved weapon holder restored");memcpy(holderLocal,m,sizeof(holderLocal));Compose();}
static void SetWorld(void* object,int index,const float* m){lastWorldObject=reinterpret_cast<uintptr_t>(object);Check(index==fixtureHolder,"only holder world set");for(unsigned a=0;a<3;++a){float norm=0;for(unsigned b=0;b<3;++b)norm+=outer[b*4+a]*outer[b*4+a];for(unsigned b=0;b<3;++b){holderLocal[a*4+b]=0;for(unsigned c=0;c<3;++c)holderLocal[a*4+b]+=outer[c*4+a]*m[c*4+b]/norm;}holderLocal[a*4+3]=0;for(unsigned c=0;c<3;++c)holderLocal[a*4+3]+=outer[c*4+a]*(m[c*4+3]-outer[c*4+3])/norm;}if(!deferred)Compose();}
static int barrelIndex=1;
static int Id(void*,const char* name){if(!strcmp(name,"holder"))return fixtureHolder;if(!strcmp(name,"barrel"))return bowAsset?-1:barrelIndex;if(!strcmp(name,"arrow_pose"))return bowAsset?barrelIndex:-1;if(!strcmp(name,"wpn_1hr_firearm_smg_a_fpp"))return smgAsset?14:-1;if(!strcmp(name,"wpn_1hr_firearm_rifle_b_fpp"))return 18;return -1;}
static float barrelLocal[12]{0,0,1,-.000752f,0,1,0,.103232f,-1,0,0,.61064f};
static const float* Local(void*,int index){return index==fixtureHolder?holderLocal:barrelLocal;}
static const float* World(void*,int index){if(index==fixtureHolder)return applied;static float out[12];for(unsigned a=0;a<3;++a){for(unsigned b=0;b<3;++b){out[a*4+b]=0;for(unsigned c=0;c<3;++c)out[a*4+b]+=applied[a*4+c]*barrelLocal[c*4+b];}out[a*4+3]=applied[a*4+3];for(unsigned c=0;c<3;++c)out[a*4+3]+=applied[a*4+c]*barrelLocal[c*4+3];}return out;}
static const float* Root(void*){return outer;}
static bool DeferredPrepare(const NativeRifle::State&){++commits;Compose();return true;}
static DWORD fixtureTls;static unsigned nativeCommits{};static bool commitFailure{};
static int Commit(void* h){Check(TlsGetValue(fixtureTls)==nullptr,"hierarchy evaluation uses native worker context 0");++nativeCommits;if(commitFailure)return 2;unsigned zero=0;memcpy(static_cast<char*>(h)+4,&zero,4);return 0;}
static bool expectShot{},changeFrame{};static float shotAnchorZ{};
static bool calibratedShot{};static float calibratedOrigin[3]{},calibratedDirection[3]{};
static uintptr_t Fire(void* controller,void*,bool){
 float p[3]{},d[3]{};auto player=Read<uintptr_t>(reinterpret_cast<uintptr_t>(controller)+8);
 Check(NativeRifle::Position(player,MotionProbe::gameModule+0x159b0bb,p)==expectShot,"spawn origin scope");
 if(changeFrame)MotionProbe::latest.controllers.focused=false;
 Check(NativeRifle::Direction(reinterpret_cast<uintptr_t>(controller),MotionProbe::gameModule+0x159b11e,d)==expectShot,"spawn direction scope");
 float muzzle[3]{-50,-50,-50};Check(NativeRifle::ProjectileOrigin(player,MotionProbe::gameModule+0x159afe0,0,muzzle)==expectShot,"native projectile origin scope");
 if(expectShot){if(calibratedShot){for(unsigned a=0;a<3;++a){Near(p[a],calibratedOrigin[a]);Near(d[a],calibratedDirection[a]);}}else{Near(p[2],30+shotAnchorZ-(smgShot?.306599f:crossbowShot?.45f:.61064f));Near(d[2],-1);}for(unsigned a=0;a<3;++a)Near(muzzle[a],p[a]);}
 Check(!NativeRifle::ProjectileOrigin(player,MotionProbe::gameModule+0x159afe0,1,muzzle),"fire rejects left slot");
 Check(!NativeRifle::ProjectileOrigin(player+1,MotionProbe::gameModule+0x159afe0,0,muzzle),"fire rejects other owner");
 Check(!NativeRifle::ProjectileOrigin(player,MotionProbe::gameModule+0x159a0ee,0,muzzle),"fire rejects bow caller");
 return 0x123456;
}
static uintptr_t BowFire(void* controller,void* target){
 float p[3]{},d[3]{};auto player=Read<uintptr_t>(reinterpret_cast<uintptr_t>(controller)+8);
 Check(NativeRifle::Position(player,MotionProbe::gameModule+0x159a0cf,p)==expectShot,"bow scoped origin");
 Check(NativeRifle::BowDirection(player,MotionProbe::gameModule+0x1e4c0ca,d)==expectShot,"bow scoped actor direction");
 Check(!NativeRifle::BowDirection(player,MotionProbe::gameModule+1,d),"unrelated bow direction caller bypass");
 float muzzle[3]{};Check(NativeRifle::ProjectileOrigin(player,MotionProbe::gameModule+0x159a0ee,1,muzzle)==expectShot,"bow projectile origin uses left slot");
 Check(!NativeRifle::ProjectileOrigin(player,MotionProbe::gameModule+0x159a0ee,0,muzzle),"bow rejects right slot");
 if(expectShot)for(unsigned a=0;a<3;++a)Near(muzzle[a],p[a]);
 if(expectShot){if(calibratedShot){for(unsigned a=0;a<3;++a){Near(p[a],calibratedOrigin[a]);Near(d[a],calibratedDirection[a]);}}else{Near(d[2],-1);if(leftBowShot){Near(p[0],9.7f);Near(p[2],30+.594f);}}Check(!target,"ordinary bow transaction");}
 return 0x456789;
}
static unsigned probeForwarded{};static int probeIndex{};
static void ProbeUpdate(void*,float dt){Near(dt,.02f);++probeForwarded;}
static void ProbeStart(void*,int index){probeIndex=index;++probeForwarded;}
static void* ProbeVector(void*,void* out,int index){static_cast<float*>(out)[0]=float(index);++probeForwarded;return out;}
static const float* ProbeMatrix(void*,int index){probeIndex=index;++probeForwarded;return applied;}
static void Signature(const char* path,unsigned rva,const char* bytes,unsigned size){
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"native PE opens");
 auto map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto data=static_cast<char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(data,"native PE maps");if(memcmp(data+rva,bytes,size)){fprintf(stderr,"Signature RVA=%x actual=",rva);for(unsigned i=0;i<size;++i)fprintf(stderr,"%02x",static_cast<unsigned char>(data[rva+i]));fputc('\n',stderr);}Check(!memcmp(data+rva,bytes,size),"actual native signature");
 void* code=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);memcpy(code,data+rva,64);void* trampoline{};
 Check(MH_CreateHook(code,reinterpret_cast<void*>(&Set),&trampoline)==MH_OK,"real MinHook prologue");Check(MH_EnableHook(code)==MH_OK&&MH_DisableHook(code)==MH_OK&&MH_RemoveHook(code)==MH_OK,"isolated hook lifecycle");VirtualFree(code,0,MEM_RELEASE);UnmapViewOfFile(data);CloseHandle(map);CloseHandle(file);
}
#include "WeaponGripIntegration.h"
static void CalibratedRanged(void* controller,unsigned handIndex,unsigned muzzleAxis,bool negative,bool bow){
 using namespace ArmIkMath;auto& f=MotionProbe::latest;NativeRifle::State s;Check(NativeRifle::Current(s),"typed calibrated ranged setup");M original,driver;NativeRifle::PlacedPose(s,original.v);memcpy(driver.v,f.world[handIndex],48);M fit=Compose(InverseRigid(driver),original);fit=Twist(fit,{0,1,0},.3f);Position(fit,Pos(fit)+V{.025f,-.01f,.04f});const uint64_t key=bow?0x88b000:0x88c000;NativeRifle::state.grip.assetKey=key;WeaponProfiles::Put(key,WeaponProfiles::Index(handIndex,false),fit);++f.controllers.sequence;f.tick=GetTickCount64();NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"typed calibrated ranged remains valid");const M expected=Compose(driver,fit);for(unsigned i=0;i<12;++i)Near(applied[i],expected.v[i]);M marker;memcpy(marker.v,barrelLocal,48);const auto muzzle=Compose(expected,marker);V direction=Column(muzzle,muzzleAxis);direction=Unit(direction)*(negative?-1.f:1.f);for(unsigned a=0;a<3;++a){calibratedOrigin[a]=muzzle.v[a*4+3];calibratedDirection[a]=a==0?direction.x:a==1?direction.y:direction.z;Near(s.position[a],calibratedOrigin[a]);Near(s.direction[a],calibratedDirection[a]);}expectShot=calibratedShot=true;if(bow)NativeRifle::SpawnBow(controller,nullptr);else NativeRifle::Spawn(controller,nullptr,false);expectShot=calibratedShot=false;WeaponProfiles::Remove(key);NativeRifle::state.grip.assetKey=0;NativeRifle::profilesPending=true;NativeRifle::RefreshFrame();
}
int main(int argc,char** argv){
 Check(argc==3,"game and engine PE paths required");Check(MH_Initialize()==MH_OK,"MinHook init");

 auto catalogFile=CreateFileA(argv[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);auto catalogMap=CreateFileMappingW(catalogFile,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto image=static_cast<unsigned char*>(MapViewOfFile(catalogMap,FILE_MAP_READ,0,0,0));Check(image,"weapon catalog PE");auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(image);auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+dos->e_lfanew);auto imageBase=nt->OptionalHeader.ImageBase;
 for(auto t:WeaponTypes::types){auto col=Read<uintptr_t>(reinterpret_cast<uintptr_t>(image)+t.vtable-8)-imageBase;Check(Read<unsigned>(reinterpret_cast<uintptr_t>(image)+col)==1&&Read<unsigned>(reinterpret_cast<uintptr_t>(image)+col+4)==0,"catalog primary RTTI identity");auto td=Read<unsigned>(reinterpret_cast<uintptr_t>(image)+col+12);Check(!memcmp(image+td+16,".?AV",4),"catalog typed class");}
 Check(Read<uintptr_t>(reinterpret_cast<uintptr_t>(image)+0x293acb0+0x370)==imageBase+0x1e4c0b0&&Read<uintptr_t>(reinterpret_cast<uintptr_t>(image)+0x293acb0+0x478)==imageBase+0x221700,"bow controller direction and owner ABI");Check(!memcmp(image+0x159a0c8,"\x4c\x8b\x01\x41\xff\x50\x58",7),"bow spawn origin caller");Check(!memcmp(image+0x1e4c0b0,"\x40\x53\x48\x83\xec\x20\x48\x8b\x49\x08\x48\x8b\xda\x48\x81\xc1\xb0\x01\x00\x00\x48\x8b\x01\xff\x50\x50",26),"bow shared actor direction caller");UnmapViewOfFile(image);CloseHandle(catalogMap);CloseHandle(catalogFile);
 Signature(argv[1],0x14fff00,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x50",15);
 Signature(argv[1],0x159af20,"\x44\x88\x44\x24\x18\x48\x89\x54\x24\x10\x55\x41\x54\x41\x57",15);
 Signature(argv[1],0x1599f70,"\x40\x55\x41\x54\x41\x56\x41\x57\x48\x8d\xac\x24\x68\xfe\xff\xff",16);
 Signature(argv[1],0xf9b1b0,"\x4c\x8b\xdc\x53\x55\x41\x54\x41\x55\x41\x56\x41\x57\x48\x81\xec\xa8\x00\x00\x00",20);
 Signature(argv[2],0x6c62e0,"\x48\x89\x5c\x24\x08\x48\x89\x6c\x24\x10\x48\x89\x74\x24\x18",15);
 Signature(argv[2],0x6a8010,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x20",15);MH_Uninitialize();
 // Current exact-build hierarchy evaluator and root getter, with real isolated
 // trampolines. No live game function is executed by this offline fixture.
 MH_Initialize();Signature(argv[2],0x79b4b0,"\x40\x53\x48\x81\xec\xf0\x00\x00\x00\x8b\x41\x04\x48\x8b\xd9",15);Signature(argv[2],0x6ad3d0,"\x48\x8b\x41\x08\x48\x8b\x88\x48\x01\x00\x00",11);MH_Uninitialize();
 float hand[12]{1,0,0,10,0,1,0,20,0,0,1,30},native[12]{.88f,0,0,10,0,.88f,0,20,0,0,.88f,30},out[12],pos[3],dir[3];
 Check(MakeRiflePose(hand,native,out),"right hand rifle pose");Near(out[0],-.88f);Near(out[5],.88f);Near(out[10],-.88f);Near(out[3],10);Set(nullptr,out);
 Check(RifleMuzzle(World(nullptr,1),hand,pos,dir),"model muzzle follows hand");Near(pos[0],10+.000752f*.88f);Near(pos[1],20+.103232f*.88f);Near(pos[2],30-.61064f*.88f);Near(dir[2],-1);
 native[0]=.5f;Check(!MakeRiflePose(hand,native,out),"nonuniform scale rejected");native[0]=.88f;
 hand[3]=100;Check(!MakeRiflePose(hand,native,out),"implausible pose rejected");hand[3]=10;
 // Verify a rotated hand against independent expected +X firing direction.
 float rotated[12]{0,0,-1,10,0,1,0,20,1,0,0,30};Check(MakeRiflePose(rotated,native,out),"rotated pose");Set(nullptr,out);Check(RifleMuzzle(World(nullptr,1),rotated,pos,dir),"rotated barrel");Near(dir[0],1);Near(dir[2],0);Near(pos[0],10+.61064f*.88f);
 alignas(16) unsigned char player[0x440]{},fpp[0x900]{},weapon[0x680]{},vtable[0x220]{},controller[0x200]{};
 static float targetSentinel[3]{};MotionProbe::gameModule=reinterpret_cast<uintptr_t>(targetSentinel)-0x2a80a50;Put(player,0,MotionProbe::gameModule+0x2479b40);Put(player,0x420,reinterpret_cast<uintptr_t>(fpp));Put(fpp,0,MotionProbe::gameModule+0x247b848);Put(fpp,0x888,reinterpret_cast<uintptr_t>(weapon));Put(weapon,0,MotionProbe::gameModule+0x273f3a0);Put(weapon,8,0x1234);Put(weapon,0x18,0x1234);Put(weapon,0x10,reinterpret_cast<uintptr_t>(vtable));Put(vtable,0x210,MotionProbe::gameModule+0x217ae0);Put(controller,8,reinterpret_cast<uintptr_t>(player));
 auto& f=MotionProbe::latest;f.player=reinterpret_cast<uintptr_t>(player);f.fpp=reinterpret_cast<uintptr_t>(fpp);f.weapon=reinterpret_cast<uintptr_t>(weapon);f.tick=GetTickCount64();f.valid[1]=true;f.controllers.focused=true;memcpy(f.world[1],hand,sizeof(hand));
 NativeRifle::elementId=Id;NativeRifle::localMatrix=Local;NativeRifle::worldMatrix=World;NativeRifle::setLocal=SetLocal;NativeRifle::setWorld=SetWorld;NativeRifle::rootMatrix=Root;NativeRifle::prepare=DeferredPrepare;NativeRifle::installed=true;MotionProbe::nativeAimEnabled=true;MotionProbe::transformOriginal=Set;MotionProbe::localWeapon=f.weapon;
 NativeRifle::Transform(weapon+0x10,native);NativeRifle::State s;Check(NativeRifle::Current(s),"native model and shot pose committed together");Near(s.direction[2],-1);Near(s.position[2],30-.61064f*1.f);
 // Exercise the actual TLS/identity wrapper separately from the deferred-cache
 // math fixture. Other models, bad layouts and failure preserve the context.
 unsigned char modelData[0x430]{},meshData[0x30]{},hierarchy[0x90]{},element[48]{},manager[16]{};uintptr_t managerAddress=reinterpret_cast<uintptr_t>(manager),managerSlot=reinterpret_cast<uintptr_t>(&managerAddress);engine=reinterpret_cast<uintptr_t>(&managerSlot)-0x19b09c8;
 fixtureTls=TlsAlloc();Check(fixtureTls!=TLS_OUT_OF_INDEXES,"fixture TLS allocated");memcpy(manager+8,&fixtureTls,4);TlsSetValue(fixtureTls,reinterpret_cast<void*>(2));
 Put(modelData,0x428,reinterpret_cast<uintptr_t>(meshData));Put(meshData,0x20,reinterpret_cast<uintptr_t>(hierarchy));unsigned short boneCount=1;memcpy(meshData+0x28,&boneCount,2);unsigned one=1;memcpy(hierarchy+0x10,&one,4);for(unsigned off:{0x50u,0x58u,0x60u,0x70u,0x80u})Put(hierarchy,off,reinterpret_cast<uintptr_t>(element));Put(hierarchy,0x78,reinterpret_cast<uintptr_t>(element));Put(element,0x20,reinterpret_cast<uintptr_t>(hierarchy));
 auto owned=s;owned.model=reinterpret_cast<uintptr_t>(modelData);Put(weapon,8,owned.model);Put(weapon,0x18,owned.model);NativeRifle::commitHierarchy=Commit;
 Check(NativeRifle::PrepareNative(owned)&&nativeCommits==1&&TlsGetValue(fixtureTls)==reinterpret_cast<void*>(2),"native commit and exact render context restoration");commitFailure=true;Check(!NativeRifle::PrepareNative(owned)&&TlsGetValue(fixtureTls)==reinterpret_cast<void*>(2),"failed native commit restores render context");commitFailure=false;
 Put(element,0x20,0);Check(!NativeRifle::PrepareNative(owned)&&nativeCommits==2,"foreign hierarchy rejected before evaluation");TlsSetValue(fixtureTls,nullptr);Check(!NativeRifle::PrepareNative(owned)&&nativeCommits==2,"simulation context does not enter render preparation");TlsFree(fixtureTls);engine=0;Put(weapon,8,s.model);Put(weapon,0x18,s.model);
 Check(!memcmp(outer,native,sizeof(native)),"outer model root stays native");
 // A newly published render frame can arrive inside the same simulation tick.
 // Refresh its frozen hand pose once before both eyes instead of reusing the
 // previous base camera's translation during locomotion.
 deferred=true;auto commitsBefore=commits;f.simulation=42;f.controllers.sequence=10;f.world[1][3]+=.12f;NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"frame refresh valid");Near(s.hand[3],10.12f);Near(s.position[0],10.12f+.000752f*1.f);Check(!memcmp(outer,native,sizeof(native)),"late pose does not write native root");Check(commits==commitsBefore+1,"native cache preparation runs before refreshed pose is accepted");Near(applied[3],10.12f);auto left=s;
 NativeRifle::RefreshFrame();Check(NativeRifle::Current(s)&&!memcmp(s.hand,left.hand,sizeof(s.hand)),"same sampled pose for both eyes");
 f.controllers.sequence=11;f.world[1][3]-=.24f;NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"reverse movement refresh");Near(s.hand[3],9.88f);Near(s.position[0]-s.hand[3],.000752f*1.f);
 f.world[1][3]=10;NativeRifle::RefreshFrame();deferred=false;

 for(unsigned step=0;step<6;++step){native[3]+=.02f;NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s),"holder survives repeated native root updates");Near(s.position[2],30-.61064f*1.f);Near(s.direction[2],-1);Near(s.holder[0],1);Near(s.holder[3],0);Check(!memcmp(outer,native,sizeof(native)),"root not overwritten by hand");}
 NativeRifle::shot=s;NativeRifle::shotPath=NativeRifle::ShotPath::Fire;float output[3]{};Check(NativeRifle::Position(f.player,MotionProbe::gameModule+0x159b0bb,output),"rifle shot origin");Near(output[2],s.position[2]);Check(!NativeRifle::Position(f.player,1,output),"unrelated aim origin unchanged");
 Check(NativeRifle::Direction(reinterpret_cast<uintptr_t>(controller),MotionProbe::gameModule+0x159b11e,output),"rifle direction");Near(output[2],-1);Check(!NativeRifle::Direction(reinterpret_cast<uintptr_t>(controller),1,output),"unrelated direction unchanged");NativeRifle::shot={};NativeRifle::shotPath=NativeRifle::ShotPath::None;
 Check(!NativeRifle::Position(f.player,MotionProbe::gameModule+0x159b0bb,output),"no shot no override");
 NativeRifle::spawnOriginal=Fire;expectShot=true;changeFrame=true;Check(NativeRifle::Spawn(controller,nullptr,false)==0x123456,"spawn return preserved");Check(!NativeRifle::shot.valid,"shot scope cleared");f.controllers.focused=true;changeFrame=false;
 expectShot=false;NativeRifle::Spawn(controller,reinterpret_cast<void*>(1),false);Check(!memcmp(applied,native,sizeof(native)),"targeted shot restores native model before firing");
 NativeRifle::Transform(weapon+0x10,native);MotionProbe::nativeAimEnabled=false;NativeRifle::Spawn(controller,nullptr,false);Check(!memcmp(applied,native,sizeof(native)),"immediate toggle-off firing restores model");MotionProbe::nativeAimEnabled=true;
 NativeRifle::Transform(weapon+0x10,native);MotionProbe::localWeapon=0;auto saved=f;f={};NativeRifle::Transform(weapon+0x10,native);Check(!memcmp(applied,native,sizeof(native))&&!NativeRifle::state.holderApplied,"leaving tracked gameplay restores holder on next native update");f=saved;MotionProbe::localWeapon=f.weapon;
 f.controllers.focused=false;NativeRifle::Transform(weapon+0x10,native);Check(!NativeRifle::Current(s)&&!memcmp(applied,native,sizeof(native)),"focus loss restores native model");f.controllers.focused=true;
 f.tick=GetTickCount64()-101;NativeRifle::Transform(weapon+0x10,native);Check(!NativeRifle::Current(s),"stale tracking disabled");f.tick=GetTickCount64();
 NativeRifle::Transform(weapon+0x10,native);Put(fpp,0x888,0);Check(!NativeRifle::Current(s),"weapon switch invalidates aim");Put(fpp,0x888,reinterpret_cast<uintptr_t>(weapon));
 MotionProbe::nativeAimEnabled=false;NativeRifle::Transform(weapon+0x10,native);Check(!memcmp(applied,native,sizeof(native)),"off preserves native matrix");MotionProbe::nativeAimEnabled=true;
 barrelLocal[0]=barrelLocal[4]=barrelLocal[8]=0;NativeRifle::Transform(weapon+0x10,native);Check(!NativeRifle::Current(s)&&!memcmp(applied,native,sizeof(native)),"malformed muzzle geometry rejected");barrelLocal[8]=-1;
 // A different firearm class and muzzle index/basis use native metadata.
 Put(weapon,0,MotionProbe::gameModule+0x27402d8);barrelIndex=37;barrelLocal[0]=0;barrelLocal[2]=3.225f;barrelLocal[5]=3.225f;barrelLocal[8]=-3.225f;barrelLocal[10]=0;NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s)&&s.barrelIndex==37,"alternate firearm and scaled muzzle marker");Near(s.direction[2],-1);
 float crossbowMarker[12]{3.225f,0,0,0,0,0,-3.225f,.085f,0,3.225f,0,.45f};memcpy(barrelLocal,crossbowMarker,sizeof(barrelLocal));Put(weapon,0,MotionProbe::gameModule+0x273d340);Put(controller,0,MotionProbe::gameModule+0x2915070);
 NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s)&&s.kind==WeaponTypes::Kind::Bow,"crossbow holder and barrel detection");Near(applied[0],-1);Near(applied[5],1);Near(applied[10],-1);
 expectShot=true;crossbowShot=true;auto fireBefore=NativeRifle::fireTransactions.load();NativeRifle::Spawn(controller,nullptr,false);Check(NativeRifle::fireTransactions==fireBefore+1&&!NativeRifle::shot.valid&&NativeRifle::shotPath==NativeRifle::ShotPath::None,"crossbow uses fire transaction and clears both scopes");crossbowShot=false;expectShot=false;
 CalibratedRanged(controller,1,1,false,false);
 NativeRifle::Spawn(controller,reinterpret_cast<void*>(1),false);Check(!memcmp(applied,native,sizeof(native)),"targeted crossbow restores native placement");
 NativeRifle::bowSpawnOriginal=BowFire;Put(controller,0,MotionProbe::gameModule+0x293acb0);


 // A native bow occupies the left equipped slot and has arrow_pose, not
 // barrel. A sleeping right controller must not disable left-hand bow aiming.
 alignas(16) unsigned char leftWeapon[0x30]{};Put(leftWeapon,0,MotionProbe::gameModule+0x273c2b8);Put(leftWeapon,8,0x9876);Put(leftWeapon,0x18,0x9876);Put(leftWeapon,0x10,reinterpret_cast<uintptr_t>(vtable));Put(fpp,0x888,0);Put(fpp,0x890,reinterpret_cast<uintptr_t>(leftWeapon));f.weapon=reinterpret_cast<uintptr_t>(leftWeapon);MotionProbe::localWeapon=f.weapon;f.valid[0]=true;f.valid[1]=false;memcpy(f.world[0],hand,sizeof(hand));f.world[0][3]-=.3f;
 bowAsset=true;barrelIndex=2;float arrowMarker[12]{1,0,0,0,0,1,0,.005f,0,0,1,-.594f};memcpy(barrelLocal,arrowMarker,sizeof(barrelLocal));NativeRifle::Transform(leftWeapon+0x10,native);Check(NativeRifle::Current(s)&&s.handIndex==0&&s.barrelIndex==2,"bow binds left slot and arrow pose with right tracking absent");Near(s.hand[3],9.7f);Near(s.direction[2],-1);Near(applied[0],-1);Near(applied[5],1);Near(applied[10],-1);expectShot=true;leftBowShot=true;NativeRifle::SpawnBow(controller,nullptr);leftBowShot=false;expectShot=false;
 CalibratedRanged(controller,0,2,false,true);puts("PASS stage88 calibrated crossbow+Y and left-bow arrow+Z native projectile origins/directions match the visible weapon; handed profiles remain isolated");
 f.valid[0]=false;f.valid[1]=true;NativeRifle::RefreshFrame();Check(!NativeRifle::Current(s)&&!memcmp(applied,native,sizeof(native)),"lost left bow tracking restores instead of using right hand");Put(fpp,0x890,0);Put(fpp,0x888,reinterpret_cast<uintptr_t>(weapon));f.weapon=reinterpret_cast<uintptr_t>(weapon);MotionProbe::localWeapon=f.weapon;bowAsset=false;barrelIndex=1;
 float rifleMarker[12]{0,0,1,-.000752f,0,1,0,.103232f,-1,0,0,.61064f};memcpy(barrelLocal,rifleMarker,sizeof(barrelLocal));Put(weapon,0,MotionProbe::gameModule+0x273b388);f.gripValid[1]=true;memcpy(f.gripWorld[1],hand,sizeof(hand));f.gripWorld[1][3]+=.2f;NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s)&&s.kind==WeaponTypes::Kind::Melee&&s.barrelIndex==-1,"melee holder needs no barrel");Near(s.hand[3],10.2f);Near(applied[9],-1);Near(applied[6],-1);Near(applied[5],0);float meleeAim[3];Check(!NativeRifle::AimForUi(meleeAim),"melee attachment does not pretend to have projectile muzzle");
 // Knife idle has a stretched native axis, while its two other axes retain
 // the model scale. The hand output remains rigid and never loses the holder.
 native[5]=.973f;NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s),"knife idle stretch does not reject attachment");Near(applied[9],-1);Near(applied[6],-1);
 NativeRifle::state.tick=GetTickCount64()-1000;f.tick=GetTickCount64();NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"idle refresh survives no root callbacks for over 100ms");
 native[5]=.88f;Set(nullptr,native);
 f.gripValid[1]=false;NativeRifle::RefreshFrame();Check(!NativeRifle::Current(s)&&!memcmp(applied,native,sizeof(native)),"lost melee grip restores native holder");f.gripValid[1]=true;NativeRifle::Transform(weapon+0x10,native);MotionProbe::nativeAimEnabled=false;NativeRifle::Transform(weapon+0x10,native);Check(!memcmp(applied,native,sizeof(native)),"melee toggle restores baseline");MotionProbe::nativeAimEnabled=true;

 // Holstering must restore the previous object even after the equipped pointer
 // changes; otherwise a cached model retains a compensating holder on reuse.
 f.tick=GetTickCount64();NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s),"melee prepared before switch");unsigned beforeRestore=restores;alignas(16) unsigned char nextWeapon[0x30]{};Put(nextWeapon,0,MotionProbe::gameModule+0x273f3a0);Put(nextWeapon,8,0x5678);Put(nextWeapon,0x18,0x5678);Put(nextWeapon,0x10,reinterpret_cast<uintptr_t>(vtable));Put(fpp,0x888,reinterpret_cast<uintptr_t>(nextWeapon));f.weapon=reinterpret_cast<uintptr_t>(nextWeapon);MotionProbe::localWeapon=f.weapon;
 NativeRifle::RefreshFrame();Check(restores==beforeRestore+1&&restoredObject==reinterpret_cast<uintptr_t>(weapon)&&NativeRifle::state.holderApplied&&NativeRifle::state.weapon==f.weapon,"holstered holder restored and idle new weapon binds without root callback");
 NativeRifle::Transform(nextWeapon+0x10,native);Check(NativeRifle::Current(s)&&s.weapon==f.weapon,"new weapon attaches after switch");Put(fpp,0x888,reinterpret_cast<uintptr_t>(weapon));f.weapon=reinterpret_cast<uintptr_t>(weapon);MotionProbe::localWeapon=f.weapon;NativeRifle::Transform(weapon+0x10,native);Check(restoredObject==reinterpret_cast<uintptr_t>(nextWeapon)&&NativeRifle::Current(s),"switch back restores other holder and rebinds");

 // SMG skin bones outside holder must follow the complete model root too.
 // The old holder-only implementation moves the muzzle but fails this root test.
 Put(weapon,0,MotionProbe::gameModule+0x273f3a0);fixtureHolder=9;barrelIndex=10;smgAsset=true;float smgMarker[12]{0,0,1,0,0,1,0,.075223f,-1,0,0,.306599f};memcpy(barrelLocal,smgMarker,sizeof(barrelLocal));MotionProbe::nativeAimEnabled=true;NativeRifle::Transform(weapon+0x10,native);Check(NativeRifle::Current(s)&&s.wholeModel&&s.rootApplied&&s.holderApplied,"SMG entire model and muzzle committed");Near(outer[0],-1);Near(outer[5],1);Near(outer[10],-1);Near(outer[3],hand[3]);Near(applied[3],outer[3]);Near(s.position[2],30-.306599f*1.f);
 expectShot=true;smgShot=true;NativeRifle::Spawn(controller,nullptr,false);smgShot=false;expectShot=false;
 // Translation-only palm anchoring must move the entire SMG, its muzzle and
 // actual native projectile origin together, retaining the accepted rotation.
 const float correction[3]{-.04f,-.07f,-.02f};float muzzleBefore[3];memcpy(muzzleBefore,s.position,12);
 for(unsigned a=0;a<3;++a)f.world[1][a*4+3]+=correction[a];f.tick=GetTickCount64();NativeRifle::RefreshFrame();Check(NativeRifle::Current(s)&&s.wholeModel,"fitted SMG grip commits whole mesh");Near(outer[0],-1);Near(outer[5],1);Near(outer[10],-1);for(unsigned a=0;a<3;++a){Near(outer[a*4+3],f.world[1][a*4+3]);Near(s.position[a],muzzleBefore[a]+correction[a]);}
 expectShot=smgShot=true;shotAnchorZ=correction[2];NativeRifle::Spawn(controller,nullptr,false);shotAnchorZ=0;expectShot=smgShot=false;
 for(unsigned a=0;a<3;++a)f.world[1][a*4+3]-=correction[a];NativeRifle::RefreshFrame();puts("PASS stage85 SMG palm anchor moves full mesh, muzzle and native shot origin together without rotating aim");
 // A saved6DOF grip drives the actual root, barrel, crosshair and native shot
 // transaction together. The test expectation uses independent model math.
 using namespace ArmIkMath;const uint64_t profileKey=0x88001122;NativeRifle::state.grip.assetKey=profileKey;M profile=Identity();profile.v[0]=profile.v[10]=-1;profile=Twist(profile,{0,1,0},.4f);Position(profile,{.04f,.02f,-.01f});Check(WeaponProfiles::Put(profileKey,1,profile),"save owned SMG test grip");
 ++f.controllers.sequence;f.tick=GetTickCount64();NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"calibrated SMG remains active");M driver;memcpy(driver.v,f.world[1],48);const auto expectedHolder=Compose(driver,profile);for(unsigned i=0;i<12;++i)Near(applied[i],expectedHolder.v[i]);M marker;memcpy(marker.v,barrelLocal,48);auto expectedMuzzle=Compose(expectedHolder,marker);for(unsigned a=0;a<3;++a){calibratedOrigin[a]=expectedMuzzle.v[a*4+3];calibratedDirection[a]=-expectedMuzzle.v[a*4];Near(s.position[a],calibratedOrigin[a]);Near(s.direction[a],calibratedDirection[a]);}M uiBase=Identity();memcpy(f.base,uiBase.v,48);float calibratedUi[3];Check(NativeRifle::AimForUi(calibratedUi),"calibrated native reticle available");for(unsigned a=0;a<3;++a)Near(calibratedUi[a],calibratedDirection[a]);expectShot=calibratedShot=true;NativeRifle::Spawn(controller,nullptr,false);expectShot=calibratedShot=false;
 M nextProfile=profile;nextProfile.v[3]+=.03f;Check(WeaponProfiles::Put(profileKey,1,nextProfile),"queue changed test profile");NativeRifle::Transform(weapon+0x10,native);for(unsigned i=0;i<12;++i)Near(applied[i],expectedHolder.v[i]);Check(NativeRifle::Current(s),"same controller sample retains profile snapshot for both eyes");
 NativeRifle::profilesPending=true;NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"shared first-eye boundary applies pending fit even with same XR sample");const auto nextHolder=Compose(driver,nextProfile);for(unsigned i=0;i<12;++i)Near(applied[i],nextHolder.v[i]);WeaponProfiles::Remove(profileKey);NativeRifle::state.grip.assetKey=0;NativeRifle::profilesPending=true;NativeRifle::RefreshFrame();
 puts("PASS stage88 calibrated SMG6DOF holder/muzzle/reticle and actual native shot origin/direction agree; profile snapshot frozen across native callbacks/both eyes and applied only at shared scene boundary");
 f.world[1][3]+=.08f;NativeRifle::RefreshFrame();Check(NativeRifle::Current(s),"SMG frame refresh with whole model");Near(outer[3],10.08f);Near(s.native[3],native[3]);NativeRifle::RefreshFrame();Near(outer[3],10.08f);Near(NativeRifle::state.native[3],native[3]);
 MotionProbe::nativeAimEnabled=false;NativeRifle::RefreshFrame();Check(!memcmp(outer,native,sizeof(native))&&!NativeRifle::state.rootApplied,"idle toggle restores native outer model too");MotionProbe::nativeAimEnabled=true;fixtureHolder=0;barrelIndex=1;smgAsset=false;f.world[1][3]=10;
 TrackingOrigin origin;origin.valid=true;origin.q[3]=1;TrackedEye eyes[2]{};for(auto& e:eyes){e.quaternion[3]=1;e.fov[0]=-.7f;e.fov[1]=.8f;e.fov[2]=.75f;e.fov[3]=-.65f;}
 float ui[16]{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},clip[16],aim[3]{.6f,0,-.8f};
 for(unsigned eye=0;eye<2;++eye){Check(MakeAimUiClip(eyes,eye,origin,ui,clip,aim),"controller reticle");float l=tanf(-.7f),r=tanf(.8f);Near(clip[3],(1.2f-(r+l)*.8f)/((r-l)*.8f));}
 // A secondary paired WeaponVis is owned through main+640 and the exact FPP
 // weapon-owner interface. Left tracking stays independent of the right hand.
 alignas(16) unsigned char claw[0x680]{};
 Put(weapon,0,MotionProbe::gameModule+0x273b388);Put(fpp,0x5b8,MotionProbe::gameModule+0x247c438);Put(weapon,0x128,f.fpp+0x5b8);Put(weapon,0x640,reinterpret_cast<uintptr_t>(claw));
 Put(claw,0,MotionProbe::gameModule+0x273b388);Put(claw,8,0x9999);Put(claw,0x18,0x9999);Put(claw,0x10,reinterpret_cast<uintptr_t>(vtable));Put(claw,0x128,f.fpp+0x5b8);
 Check(MotionProbe::SecondaryMelee(f.fpp)==reinterpret_cast<uintptr_t>(claw)&&MotionProbe::Equipped(f.fpp,reinterpret_cast<uintptr_t>(claw)),"paired claw resolves outside left bow slot");
 f.tick=GetTickCount64();f.controllers.focused=true;f.gripValid[0]=true;f.gripValid[1]=false;memcpy(f.gripWorld[0],hand,sizeof(hand));f.gripWorld[0][3]-=.4f;Set(nullptr,native);NativeClaw::installed=true;NativeRifle::secondaryAdapter=&NativeClaw::Transform;
 auto savedPrimary=NativeRifle::state;NativeClaw::RefreshFrame();Check(NativeClaw::state.valid&&NativeClaw::state.handIndex==0&&lastWorldObject==reinterpret_cast<uintptr_t>(claw),"left claw uses left grip and only sets left model");Near(NativeClaw::state.hand[3],9.6f);Check(!memcmp(&savedPrimary,&NativeRifle::state,sizeof(savedPrimary)),"left placement leaves primary aiming state untouched");
 NativeRifle::Transform(claw+0x10,native);Check(NativeClaw::state.valid&&NativeRifle::secondaryWeapon==reinterpret_cast<uintptr_t>(claw),"left native root callback reapplies its own grip");
 f.gripWorld[0][3]-=.2f;NativeClaw::RefreshFrame();Near(NativeClaw::state.hand[3],9.4f);
 f.gripValid[0]=false;NativeClaw::RefreshFrame();Check(!NativeClaw::state.valid&&!NativeClaw::state.holderApplied&&restoredObject==reinterpret_cast<uintptr_t>(claw),"left tracking loss restores its native holder");
 f.gripValid[0]=true;NativeClaw::RefreshFrame();Check(NativeClaw::state.valid,"idle left claw rebinds");MotionProbe::nativeAimEnabled=false;NativeClaw::RefreshFrame();Check(!NativeClaw::state.valid&&!NativeRifle::secondaryWeapon,"F3 off restores idle left claw");MotionProbe::nativeAimEnabled=true;
 NativeClaw::RefreshFrame();Put(weapon,0x640,0);NativeClaw::RefreshFrame();Check(!NativeClaw::state.valid&&restoredObject==reinterpret_cast<uintptr_t>(claw),"paired weapon removal restores previous secondary");Put(weapon,0x640,reinterpret_cast<uintptr_t>(claw));
 Put(claw,0x128,0);Check(!MotionProbe::SecondaryMelee(f.fpp),"foreign secondary owner rejected");Put(claw,0x128,f.fpp+0x5b8);Put(claw,0x640,reinterpret_cast<uintptr_t>(weapon));Check(!MotionProbe::SecondaryMelee(f.fpp),"secondary ownership cycle rejected");Put(claw,0x640,0);
 f.tick=GetTickCount64()-101;NativeClaw::RefreshFrame();Check(!NativeClaw::state.valid,"stale controller frame never attaches left claw");f.tick=GetTickCount64();
 // Dormant diagnostics forward native ABI values and do not replace poses.
 MeleeProbe::armed=false;MeleeProbe::updateOriginal=&ProbeUpdate;MeleeProbe::startOriginal=&ProbeStart;MeleeProbe::worldPosOriginal=&ProbeVector;MeleeProbe::worldSkeletonOriginal=&ProbeVector;MeleeProbe::modelOriginal=&ProbeMatrix;
 MeleeProbe::Update(controller,.02f);MeleeProbe::Start(controller,6);Check(probeIndex==6,"native melee attack index forwarded");float probeOutput[12]{};Check(MeleeProbe::WorldPos(claw,probeOutput,2)==probeOutput&&probeOutput[0]==2,"native weapon position return preserved");Check(MeleeProbe::SkeletonWorld(claw,probeOutput,52)==probeOutput&&probeOutput[0]==52,"native skeleton world return preserved");Check(MeleeProbe::SkeletonModel(claw,16)==applied&&probeIndex==16&&probeForwarded==5,"native skeleton model return preserved");
 MeleeProbe::player=f.player;MeleeProbe::weapon=f.weapon;MeleeProbe::count=0;memset(MeleeProbe::counts,0,sizeof(MeleeProbe::counts));MeleeProbe::deadline=GetTickCount64()+8000;MeleeProbe::armed=true;
 f.tick=GetTickCount64();MeleeProbe::Capture(0,f.weapon,1,0,nullptr,0);Check(MeleeProbe::count==1,"bounded probe records owned melee source");for(unsigned i=0;i<10000;++i)MeleeProbe::Capture(0,f.weapon,1,0,nullptr,0);Check(MeleeProbe::count<=2,"hot repeated native queries are throttled");
 auto probeCount=MeleeProbe::count;MeleeProbe::player=f.player+8;MeleeProbe::Capture(0,f.weapon,2,0,nullptr,0);Check(MeleeProbe::count==probeCount,"probe rejects foreign player");MeleeProbe::player=f.player;f.controllers.focused=false;MeleeProbe::Capture(0,f.weapon,2,0,nullptr,0);Check(MeleeProbe::count==probeCount,"focus loss stops pose capture");f.controllers.focused=true;MeleeProbe::deadline=GetTickCount64()-1;MeleeProbe::Capture(0,f.weapon,2,0,nullptr,0);Check(MeleeProbe::count==probeCount,"capture deadline enforced");MeleeProbe::armed=false;
 // Check every new native probe entry using real isolated MinHook trampolines.
 MH_Initialize();Signature(argv[1],0x15c0770,"\x40\x53\x41\x57\x48\x83\xec\x58\x0f\x29\x74\x24\x40",13);Signature(argv[1],0x159e770,"\x48\x8b\xc4\x55\x53\x57\x48\x8d\x68\xa1\x48\x81\xec\xd0\x00\x00\x00",17);
 Signature(argv[2],0x6a8a30,"\x48\x89\x5c\x24\x08\x48\x89\x6c\x24\x10\x48\x89\x74\x24\x18",15);Signature(argv[2],0x4ef8b0,"\x48\x89\x5c\x24\x08\x48\x89\x6c\x24\x10\x48\x89\x74\x24\x18\x48\x89\x7c\x24\x20",20);Signature(argv[2],0x4e9340,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x20",15);MH_Uninitialize();
 GripIntegration();
 puts("PASS rifle model/muzzle/firing guards, lifecycle, actual PE hooks and controller reticle");
}
