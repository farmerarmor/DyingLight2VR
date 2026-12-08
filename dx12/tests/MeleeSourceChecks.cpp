// Offline production-header checks. No live game calls or memory writes.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <intrin.h>
#include "MinHook.h"
#include "XrControllers.h"
static FILE* logFile=stdout;static uintptr_t engine{};
template<class T>T Read(uintptr_t address){T v{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&v,sizeof(v),&n);return v;}
struct ScreenStub{XrControllers::Status ControllerStatus(){return {};}};static ScreenStub screen;
#include "MotionProbe.h"
#include "NativeRifle.h"
#include "NativeClaw.h"
#include "MeleeProbe.h"
#include "MeleeSource.h"
static void Check(bool v,const char* s){if(!v){fprintf(stderr,"FAIL %s\n",s);exit(1);}}
static void Near(float a,float b){Check(std::isfinite(a)&&fabsf(a-b)<.0002f,"independent numeric reference");}
static uintptr_t Ptr(const void* p){return reinterpret_cast<uintptr_t>(p);}
static void Put(void* p,unsigned off,uintptr_t v){memcpy(static_cast<char*>(p)+off,&v,8);}
static unsigned resets{},resolved{},forwards{},getters{};static void* expectedReset{};
static alignas(16) unsigned char player[0x440]{},fpp[0x900]{},controller[0x600]{},weapons[2][0x680]{},models[2][32]{};
static unsigned char skeleton[0x2c0]{},mesh[0x100]{},asset[16]{},entries[116*0xd0]{},names[116][32]{},registry[8]{};
static bool markersAvailable=true,badMarkers{};
static float observedHolder[12]{1,0,0,-12,0,1,0,9,0,0,1,11};
static float a[3]{.001781813f,.051298421f,.011209553f},b[3]{.001781830f,-.050603751f,.011209515f};
static int Id(void*,const char* name){if(!strcmp(name,"dtrailstart1"))return markersAvailable?1:-1;if(!strcmp(name,"dtrailend1"))return markersAvailable?2:-1;return -1;}
static const float* World(void* object,int index){Check(object==weapons[0]||object==weapons[1],"only owned weapon queried");if(index==0)return observedHolder;static thread_local float marker[12];memcpy(marker,observedHolder,48);auto point=index==1?a:b;for(unsigned i=0;i<3;++i)marker[i*4+3]+=badMarkers?0:point[i];return marker;}
static void Reset(void* state){Check(state==expectedReset,"native reset limited to validated local hit state");unsigned nativeMinusOne[3]{0xbf800000,0xbf800000,0xbf800000};memcpy(static_cast<char*>(state)+0x40,nativeMinusOne,12);++resets;}
static void* Resolve(void* pool,uint64_t handle){Check(pool==registry,"native component registry forwarded");++resolved;return handle==0x123456?skeleton:nullptr;}
static MeleeSource::Scope Begin(){return MeleeSource::Begin(Ptr(player),Ptr(controller)+0x40,Ptr(controller)+0x41c,MotionProbe::gameModule+0x15e3098);}
static void Select(int bone){MeleeSource::scope=Begin();float out[3]{};MeleeSource::Position(Ptr(fpp)+0x50,MotionProbe::gameModule+0xd15cf9,bone,out);}
static bool activeDamage{},nestedDamage{};
static uintptr_t NativeDamage(void* p,void* provider,void* state,unsigned flags){
 Check(p==player&&provider==controller+0x40&&state==controller+0x41c&&flags==0x87654321,"all four native arguments forwarded unchanged");++forwards;
 if(nestedDamage){Check(!MeleeSource::scope.owned,"nested unrelated transaction cannot inherit claw scope");return 0xfedcba9876543210ull;}
 Check(MeleeSource::scope.owned==activeDamage,"native transaction ownership");
 if(activeDamage){float position[3];Check(MeleeSource::Position(Ptr(fpp)+0x50,MotionProbe::gameModule+0xd15cf9,36,position),"real transaction source adapter");auto outer=MeleeSource::scope;
  nestedDamage=true;MeleeSource::enabled=false;
  Check(MeleeSource::InvokeDamage(p,provider,state,flags,MotionProbe::gameModule+1)==0xfedcba9876543210ull,"nested foreign full return");
  MeleeSource::enabled=true;nestedDamage=false;Check(!memcmp(&outer,&MeleeSource::scope,sizeof(outer)),"outer selected hand and latched pose restored");
 }
 return 0xfedcba9876543210ull;
}
static void* NativeGetter(void* object,void* out,int bone){Check(object==fpp&&bone==36,"getter arguments unchanged");++getters;static_cast<float*>(out)[0]=123;return reinterpret_cast<void*>(0x9876543210ull);}
static void Geometry(){
 auto& s=NativeRifle::state;MeleeSource::Pose right,left,swapped;Check(MeleeSource::WeaponPose(s,right),"production measured marker conversion");
 Near(right.center[0],10-1.f*.0017818215f);Near(right.center[1],20-1.f*.011209534f);Near(right.center[2],30-1.f*.000347335f);Near(right.direction[2],-1);
 float holder[12],first[3],last[3];Check(NativeRifle::PlacedPose(s,holder),"accepted visual holder basis");
 for(unsigned i=0;i<3;++i){first[i]=last[i]=holder[i*4+3];for(unsigned j=0;j<3;++j){first[i]+=holder[i*4+j]*a[j];last[i]+=holder[i*4+j]*b[j];}}
 Check(MeleeSource::ContactPose(holder,s.hand,first,last,swapped),"unordered marker contact");Check(MeleeSource::ContactPose(holder,s.hand,last,first,left),"reverse marker contact");
 for(unsigned i=0;i<3;++i){Near(swapped.center[i],left.center[i]);Near(swapped.tip[i],left.tip[i]);Near(swapped.direction[i],left.direction[i]);}
 Near(right.tip[2],30-1.f*a[1]);Check(MeleeSource::WeaponPose(NativeClaw::state,left),"independent left pose");Near(right.center[0]-left.center[0],.4f);
 float rotated[12]{0,0,-1,10,0,1,0,20,1,0,0,30};auto turn=s;memcpy(turn.hand,rotated,48);Check(MeleeSource::WeaponPose(turn,swapped),"quarter-turn contact");Near(swapped.direction[0],1);Near(swapped.center[0],10+1.f*.000347335f);
 badMarkers=true;Check(!MeleeSource::WeaponPose(s,swapped),"degenerate markers rejected");badMarkers=false;turn.hand[0]=NAN;Check(!MeleeSource::WeaponPose(turn,swapped),"nonfinite controller rejected");
}
static void BladeProfiles(){
 // Measured marker positions from the owned native model hierarchy captures:
 // Hussar wpn_1hs_mach_c_fpp, Enso wpn_15hs_b_fpp, Hog-Sticker knife.
 const float profiles[][6]{
 {.01541741658f,.69830298424f,-.10795213282f,-.000000001035f,.12755829096f,.02367321029f},
 {.000000001192f,.67634773254f,-.03385850787f,-.000000000894f,.09528774768f,.01281859167f},
 {0,.35496610403f,.04338474572f,0,.03105953336f,-.03204555809f},
 {0,2.4f,0,0,.15f,0}}; // Synthetic long-pole boundary, not a tested game asset.
 float savedA[3],savedB[3];memcpy(savedA,a,12);memcpy(savedB,b,12);
 auto state=NativeRifle::state;
 for(auto& profile:profiles){memcpy(a,profile,12);memcpy(b,profile+3,12);MeleeSource::Pose result,reversed,rotated;
  Check(MeleeSource::WeaponPose(state,result),"native long/short blade markers accepted without an asset-name allowlist");
  Near(result.center[0],10-1.f*(a[0]+b[0])*.5f);Near(result.center[1],20-1.f*(a[2]+b[2])*.5f);Near(result.center[2],30-1.f*(a[1]+b[1])*.5f);Near(result.tip[2],30-1.f*fmaxf(a[1],b[1]));Near(result.direction[2],-1);
  for(unsigned i=0;i<3;++i){const float v=a[i];a[i]=b[i];b[i]=v;}
  Check(MeleeSource::WeaponPose(state,reversed),"reversed native trail names");for(unsigned i=0;i<3;++i){Near(reversed.center[i],result.center[i]);Near(reversed.tip[i],result.tip[i]);}
  float turn[12]{0,0,-1,10,0,1,0,20,1,0,0,30};auto turned=state;memcpy(turned.hand,turn,48);Check(MeleeSource::WeaponPose(turned,rotated),"rotated blade shares controller and visual basis");Near(rotated.center[0],10+1.f*(a[1]+b[1])*.5f);Near(rotated.direction[0],1);
 }
 a[1]=100;MeleeSource::Pose invalid;Check(!MeleeSource::WeaponPose(state,invalid)&&!invalid.valid,"corrupt long blade rejected");
 a[0]=b[0]=100;a[1]=.2f;b[1]=.1f;Check(!MeleeSource::WeaponPose(state,invalid)&&!invalid.valid,"short span with remote corrupt pivot rejected");
 memcpy(a,savedA,12);memcpy(b,savedB,12);
}
static void NativePe(const char* path){
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"game PE opens");auto map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto data=static_cast<unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(data,"game PE mapped without executing it");
 Check(MeleeSource::QueryGuards(Ptr(data)),"all production exact query/reset/caller guards match native PE");
 const unsigned prologues[]{0xd79ba0,0x1047fe0,0x1047f40};const char* signatures[]{"\x40\x55\x53\x56\x41\x56\x41\x57\x48\x8d\xac\x24\xa0\xed\xff\xff","\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x50\x48\x8b\xda\x33\xc0","\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x20\x48\x8b\xda\x33\xc0"};
 Check(MH_Initialize()==MH_OK,"isolated MinHook init");
 for(unsigned i=0;i<3;++i){Check(!memcmp(data+prologues[i],signatures[i],i?15:16),"exact hook entry signature");auto clone=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);memcpy(clone,data+prologues[i],64);void* trampoline{};Check(MH_CreateHook(clone,reinterpret_cast<void*>(&Reset),&trampoline)==MH_OK,"real isolated prologue creates trampoline");Check(MH_EnableHook(clone)==MH_OK&&MH_DisableHook(clone)==MH_OK&&MH_RemoveHook(clone)==MH_OK,"isolated hook lifecycle");VirtualFree(clone,0,MEM_RELEASE);}
 MH_Uninitialize();UnmapViewOfFile(data);CloseHandle(map);CloseHandle(file);
}
int main(int argc,char** argv){
 Check(argc==2,"game PE path required");Check(!MeleeSource::enabled,"pilot defaults OFF");Check(sizeof(NativeRifle::State)%16==0,"attachment grip state aligned");NativePe(argv[1]);
 auto image=VirtualAlloc(nullptr,0x3800000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);Check(image,"synthetic registry image");MotionProbe::gameModule=Ptr(image);engine=0x100000000ull;
 Put(player,0,MotionProbe::gameModule+0x2479b40);Put(player,0x420,Ptr(fpp));Put(fpp,0,MotionProbe::gameModule+0x247b848);Put(fpp,0x40,Ptr(player));Put(fpp,0x888,Ptr(weapons[0]));Put(fpp,0x90,0x123456);Put(fpp,0x5b8,MotionProbe::gameModule+0x247c438);
 Put(controller,0,MotionProbe::gameModule+0x2932978);Put(controller,8,Ptr(player));expectedReset=controller+0x41c;MeleeSource::reset=Reset;MeleeSource::resolve=Resolve;Put(image,0x34b9360,Ptr(registry));Put(skeleton,0,engine+0x1a71710);unsigned count=116;memcpy(skeleton+0x2a8,&count,4);Put(skeleton,0x2b0,Ptr(mesh));Put(mesh,0,engine+0x1bdb3f0);Put(mesh,0x78,Ptr(asset));Put(asset,8,Ptr(entries));
 for(unsigned i=0;i<116;++i)Put(entries,i*0xd0+0x78,Ptr(names[i]));strcpy_s(reinterpret_cast<char*>(names[16]),32,"r_hand");strcpy_s(reinterpret_cast<char*>(names[36]),32,"r_handholder");strcpy_s(reinterpret_cast<char*>(names[52]),32,"l_hand");strcpy_s(reinterpret_cast<char*>(names[72]),32,"l_handholder");
 NativeRifle::installed=true;NativeClaw::installed=true;MotionProbe::nativeAimEnabled=true;NativeRifle::elementId=Id;NativeRifle::worldMatrix=World;
 auto& f=MotionProbe::latest;f.player=Ptr(player);f.fpp=Ptr(fpp);f.weapon=Ptr(weapons[0]);f.tick=GetTickCount64();f.controllers.focused=true;f.gripValid[0]=f.gripValid[1]=true;f.valid[0]=f.valid[1]=true;
 for(unsigned h=0;h<2;++h){Put(weapons[h],0,MotionProbe::gameModule+0x273b388);Put(weapons[h],8,Ptr(models[h]));Put(weapons[h],0x18,Ptr(models[h]));Put(weapons[h],0x128,Ptr(fpp)+0x5b8);auto& s=h?NativeClaw::state:NativeRifle::state;s.player=Ptr(player);s.fpp=Ptr(fpp);s.weapon=Ptr(weapons[h]);s.model=Ptr(models[h]);s.tick=GetTickCount64();s.kind=WeaponTypes::Kind::Melee;s.valid=s.holderApplied=s.bound=true;s.handIndex=h?0:1;float hand[12]{1,0,0,h?9.6f:10,0,1,0,20,0,0,1,30};memcpy(s.hand,hand,48);memcpy(s.native,hand,48);s.native[0]=s.native[5]=s.native[10]=.833f;}
 Put(weapons[0],0x640,Ptr(weapons[1]));Geometry();BladeProfiles();
 MeleeSource::enabled=true;auto good=Begin();Check(good.owned&&good.poses[0].valid&&good.poses[1].valid,"full production owner/paired assets/bone/pose resolution");Check(good.bones[0]==16&&good.bones[1]==36&&good.bones[2]==52&&good.bones[3]==72,"dynamic names not legacy render bone indices");
 auto reject=[&](uintptr_t p,uintptr_t provider,uintptr_t state,uintptr_t caller){Check(!MeleeSource::Begin(p,provider,state,caller).owned,"foreign native damage identity rejected");};auto game=MotionProbe::gameModule;
 reject(Ptr(player)+8,Ptr(controller)+0x40,Ptr(expectedReset),game+0x15e3098);reject(Ptr(player),Ptr(controller)+0x48,Ptr(expectedReset),game+0x15e3098);reject(Ptr(player),Ptr(controller)+0x40,Ptr(expectedReset)+8,game+0x15e3098);reject(Ptr(player),Ptr(controller)+0x40,Ptr(expectedReset),game+1);
 auto playerBefore=Read<uintptr_t>(Ptr(player)),fppBefore=Read<uintptr_t>(Ptr(fpp));const float nativeTiming[3]{.25f,.1f,.7f};memcpy(controller+0x41c+0x40,nativeTiming,12);
 float output[12];for(auto& v:output)v=777;MeleeSource::scope=good;
 Check(!MeleeSource::Position(Ptr(fpp),game+0xd15cf9,36,output)&&!MeleeSource::Position(Ptr(fpp)+0x50,game+1,36,output),"wrong FPP interface and caller bypass");Check(!MeleeSource::scope.selected&&output[0]==777,"rejection leaves source/output untouched");
 auto before=resets;Check(MeleeSource::Position(Ptr(fpp)+0x50,game+0xd15cf9,36,output),"native right holder source");Check(resets==before+1,"first mid-attack activation resets native sweep");Near(output[0],good.poses[1].center[0]);
 for(auto rva:{0xd15e29u,0xd15ff9u,0xd16026u}){Check(MeleeSource::Matrix(Ptr(fpp),game+rva,16,output),"all three native matrix paths");Near(output[3],good.poses[1].center[0]);Near(output[9],-1);}
 Check(!MeleeSource::Matrix(Ptr(fpp)+0x50,game+0xd15e29,36,output)&&!MeleeSource::Matrix(Ptr(fpp),game+0xd15e29,72,output),"matrix interface/other hand rejected");
 Check(MeleeSource::End(Ptr(weapons[0]),game+0xd15d8e,2,output),"native endpoint same right pose");Near(output[2],good.poses[1].tip[2]);Check(!MeleeSource::End(Ptr(weapons[1]),game+0xd15d8e,2,output),"unrelated endpoint view bypass");
 MeleeSource::previousDirection=&NativeRifle::BowDirection;Check(MeleeSource::Direction(Ptr(player),game+0xd15d52,output),"native melee direction");Near(output[2],-1);Check(!MeleeSource::Direction(Ptr(player)+8,game+0xd15d52,output),"other actor direction bypass");
 before=resets;Select(36);Check(resets==before,"same pose source preserves native attack history");Select(72);Check(resets==before+1&&MeleeSource::scope.hand==0,"native left attack selects left claw and resets cross-hand sweep");Near(MeleeSource::scope.poses[0].center[0],9.6f-1.f*.0017818215f);Check(MeleeSource::End(Ptr(weapons[0]),game+0xd15d8e,2,output),"native primary endpoint getter redirected to selected left weapon");Near(output[0],good.poses[0].tip[0]);
 f.gripValid[0]=false;before=resets;Select(72);Check(!MeleeSource::scope.used&&resets==before+1,"lost left tracking resets and never borrows right grip");f.gripValid[0]=true;Select(72);Check(MeleeSource::scope.used,"left reacquisition");
 f.gripValid[1]=false;Select(36);Check(!MeleeSource::scope.used,"right grip loss bypasses even with valid aim pose");f.gripValid[1]=true;
 Select(36);before=resets;NativeRifle::state.hand[3]+=1;Select(36);Check(resets==before+1,"large tracked displacement clears old sweep");NativeRifle::state.hand[3]-=1;
 before=resets;MeleeSource::enabled=false;Select(36);Check(!MeleeSource::scope.used&&resets==before+1,"toggle-off resets into native source");MeleeSource::enabled=true;
 Select(36);MotionProbe::nativeAimEnabled=false;before=resets;Select(36);Check(!MeleeSource::scope.used&&resets==before+1,"attachment-off restores native source");MotionProbe::nativeAimEnabled=true;
 f.controllers.focused=false;Select(36);Check(!MeleeSource::scope.used,"focus loss bypass");f.controllers.focused=true;f.tick=GetTickCount64()-101;Select(36);Check(!MeleeSource::scope.used,"stale XR sample bypass");f.tick=GetTickCount64();
 NativeRifle::state.tick=GetTickCount64()-101;Select(36);Check(!MeleeSource::scope.used,"stale visual weapon pose bypass");NativeRifle::state.tick=GetTickCount64();
 markersAvailable=false;Select(36);Check(!MeleeSource::scope.used,"missing native blade markers retain native damage sources");markersAvailable=true;
 Put(weapons[0],0x640,0);Select(36);Check(MeleeSource::scope.used&&!MeleeSource::scope.paired&&!MeleeSource::scope.poses[0].valid,"single weapon has right source without a paired child");
 before=resets;Select(72);Check(MeleeSource::scope.used&&MeleeSource::scope.hand==1&&MeleeSource::scope.boneHand==0&&resets==before,"single weapon left native query uses same right weapon and sweep history");
 Check(MeleeSource::Matrix(Ptr(fpp),game+0xd16026,52,output),"single weapon matrix accepts selected native left hand family");Near(output[3],good.poses[1].center[0]);Check(!MeleeSource::Matrix(Ptr(fpp),game+0xd16026,16,output),"foreign bone family still rejected");
 f.gripValid[0]=false;Select(72);Check(MeleeSource::scope.used,"single sword does not require left tracking");f.gripValid[0]=true;
 f.gripValid[1]=false;Select(72);Check(!MeleeSource::scope.used,"single sword cannot borrow valid left controller on right tracking loss");f.gripValid[1]=true;
 Put(weapons[0],0x640,Ptr(weapons[1]));Put(weapons[1],0x128,Ptr(fpp)+0x5c0);Check(!Begin().owned,"broken paired ownership does not silently become a single weapon");Put(weapons[1],0x128,Ptr(fpp)+0x5b8);
 Put(weapons[0],0x128,Ptr(fpp)+0x5c0);Check(!Begin().owned,"main melee owner identity required");Put(weapons[0],0x128,Ptr(fpp)+0x5b8);
 Put(weapons[0],0,game+0x273f3a0);Check(!Begin().owned,"firearm cannot enter native melee pose extension");Put(weapons[0],0,game+0x273b388);
 Put(fpp,0x40,Ptr(player)+8);Check(!Begin().owned,"reciprocal FPP owner enforced");Put(fpp,0x40,Ptr(player));
 MeleeSource::scope={};Check(MeleeSource::Hand(-1)==-1,"invalid bone cannot match empty mapping");Select(-1);Check(!MeleeSource::scope.used,"unknown native bone remains native");
 MeleeSource::damageOriginal=NativeDamage;MeleeSource::scope={};MeleeSource::history={};MeleeSource::enabled=false;activeDamage=false;
 Check(MeleeSource::InvokeDamage(player,controller+0x40,expectedReset,0x87654321,game+0x15e3098)==0xfedcba9876543210ull,"default-off native full return");
 MeleeSource::enabled=true;activeDamage=true;MeleeSource::scope.fpp=0x9876;Check(MeleeSource::InvokeDamage(player,controller+0x40,expectedReset,0x87654321,game+0x15e3098)==0xfedcba9876543210ull&&MeleeSource::scope.fpp==0x9876&&forwards==3,"four-argument real transaction, nested isolation and caller scope restoration");
 MeleeSource::scope={};MeleeSource::positionOriginal=MeleeSource::matrixOriginal=NativeGetter;Check(MeleeSource::FppPosition(fpp,output,36)==reinterpret_cast<void*>(0x9876543210ull)&&output[0]==123,"unscoped position original result and output retained");Check(MeleeSource::FppMatrix(fpp,output,36)==reinterpret_cast<void*>(0x9876543210ull)&&getters==2,"unscoped matrix native ABI retained");
 NativeRifle::shot.valid=true;NativeRifle::shot.player=Ptr(player);NativeRifle::shotPath=NativeRifle::ShotPath::Bow;NativeRifle::shot.kind=WeaponTypes::Kind::Bow;memcpy(NativeRifle::shot.direction,good.poses[1].direction,12);NativeRifle::shot.weapon=Ptr(weapons[0]);Put(weapons[0],0,game+0x273c2b8);Check(MeleeSource::Direction(Ptr(player),game+0x1e4c0ca,output),"existing bow direction adapter still chained");
 Check(!memcmp(controller+0x41c+0x40,nativeTiming,12),"spatial resets preserve exact native attack progress and window timings");Check(Read<uintptr_t>(Ptr(player))==playerBefore&&Read<uintptr_t>(Ptr(fpp))==fppBefore,"player/skeleton identity untouched");VirtualFree(image,0,MEM_RELEASE);
 puts("PASS production MeleeSource: measured Hussar/katana/knife/claw geometry, long blade bounds, single-weapon native hand routing, independent paired hands, exact native guards/trampolines, dynamic bone/owner/marker filtering, sweep reset timing, default-off/loss, four native args/full return/nested isolation, getter and bow forwarding; no live game calls");
}
