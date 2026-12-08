// Actual production math and native adapter, isolated owned-model fixtures.
// Native PE is mapped read-only. No live game access or native code execution.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <intrin.h>
#include "MinHook.h"
#include "XrControllers.h"
static FILE* logFile=stdout;static uintptr_t engine{};
template<class T>T Read(uintptr_t p){T v{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),&v,sizeof(v),&n);return v;}
struct ScreenStub {XrControllers::Status ControllerStatus(){return {};}};static ScreenStub screen;
#include "MotionProbe.h"
#include "NativeRifle.h"
#include "NativeClaw.h"
namespace MapPanel {inline std::atomic<unsigned> visible{};}
#include "ArmsIK.h"
#include "ArmsIkRecordedCases.h"
#include "ArmsIkSwitchCases.h"
#include "ArmsIkPositionCases.h"
using ArmIkMath::M;using ArmIkMath::V;
static void Check(bool b,const char* why){if(!b){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Near(float a,float b,float epsilon=.0002f){Check(std::isfinite(a)&&fabsf(a-b)<epsilon,"independent numeric reference");}
static uintptr_t Ptr(const void* p){return reinterpret_cast<uintptr_t>(p);}
static void Put(void* p,unsigned off,uintptr_t v){memcpy(static_cast<unsigned char*>(p)+off,&v,8);}
static M Pose(float x,float y,float z){M m=ArmIkMath::Identity();ArmIkMath::Position(m,{x,y,z});return m;}
static void Math(){
 M chain[]{Pose(0,0,0),Pose(.16f,0,0),Pose(.46f,0,0),Pose(.72f,0,0)};ArmIkMath::Result out;
 auto verify=[&](){Near(ArmIkMath::Length(ArmIkMath::Pos(out.upper)-ArmIkMath::Pos(out.clavicle)),.16f);Near(ArmIkMath::Length(ArmIkMath::Pos(out.forearm)-ArmIkMath::Pos(out.upper)),.3f);Near(ArmIkMath::Length(ArmIkMath::Pos(out.wrist)-ArmIkMath::Pos(out.forearm)),.26f);for(const auto* m:{&out.clavicle,&out.upper,&out.forearm,&out.wrist}){for(unsigned i=0;i<3;++i)Near(ArmIkMath::Length(ArmIkMath::Column(*m,i)),1);}};
 auto target=Pose(.45f,.2f,-.2f);Check(ArmIkMath::Solve(chain,target,{.1f,-1,-.2f},out),"reachable analytic arm solve");verify();Check(out.error<.005f&&!out.clamped,"reachable wrist at requested target");
 target=Pose(.8f,0,0);Check(ArmIkMath::Solve(chain,target,{0,-1,0},out),"clavicle-assisted boundary solve");verify();Check(out.clamped&&out.error>.08f,"impossible reach clamps without stretching arm");
 V adjustment;Check(ArmIkMath::SolveTracked(chain,target,{0,-1,0},out,nullptr,&adjustment),"controller-priority boundary solve");verify();Near(out.error,0);Check(!out.clamped&&ArmIkMath::Length(adjustment)>.08f,"tracked wrist reaches weapon without changing arm dimensions");
 target=Pose(1.3f,0,0);Check(ArmIkMath::SolveTracked(chain,target,{0,-1,0},out,nullptr,&adjustment),"extreme tracked reach stays bounded");verify();Near(ArmIkMath::Length(adjustment),.35f);Check(out.clamped&&out.error>.2f,"extreme tracker cannot translate the shoulder without limit");
 target=Pose(.16f,0,0);Check(ArmIkMath::Solve(chain,target,{0,-1,0},out),"folded/zero-axis target remains finite");verify();
 target=Pose(-.3f,.2f,0);Check(ArmIkMath::Solve(chain,target,{0,-1,.2f},out),"opposite direction arm solve");verify();
 auto turned=ArmIkMath::Rotate({1,0,0},{1,0,0},{-1,0,0});Near(turned.x,-1);Near(ArmIkMath::Length(turned),1);
 auto invalid=target;invalid.v[0]=NAN;Check(!ArmIkMath::Solve(chain,invalid,{0,-1,0},out),"invalid target rejected");invalid=target;invalid.v[0]=-1;Check(!ArmIkMath::Solve(chain,invalid,{0,-1,0},out),"mirrored pose rejected");
 M holder=Pose(.3f,.4f,.5f),local=Pose(.08f,-.006f,.03f);auto wrist=ArmIkMath::Compose(holder,ArmIkMath::InverseRigid(local));auto back=ArmIkMath::Compose(wrist,local);for(unsigned i=0;i<12;++i)Near(back.v[i],holder.v[i]);
 target=Pose(.16f,-.45f,.002f);Check(ArmIkMath::Solve(chain,target,{.16f,-1,0},out),"pole crossing first pose");const auto previous=out.bend;
 target=Pose(.16f,-.45f,-.002f);Check(ArmIkMath::Solve(chain,target,{.16f,-1,0},out,&previous),"pole crossing preserves continuous elbow plane");verify();Check(ArmIkMath::Dot(previous,out.bend)>.96f&&out.error<.005f,"near-singular pole cannot flip elbow while wrist remains tracked");
 puts("PASS pure IK lengths, reachable/clamped/folded/opposite solutions, tracked wrist priority with35cm accommodation bound, finite rigid orientations and exact hand-holder inverse");
}

static alignas(16) unsigned char player[0x440]{},fpp[0x900]{},skeleton[0x300]{},entity[32]{},mesh[0x90]{},asset[16]{},entries[116*0xd0]{},names[116][64]{},weapon[0x680]{},weaponModel[32]{},tlsGlobal[8]{},tlsManager[16]{},registry[16]{},shadowCaster[4096]{};
static M renderModels[116],simulationModels[116],locals[116],root,heldTarget;
static DWORD tls;static unsigned forwards{},resolves{};static bool badGeneration{},throwResolve{};static const float* overrideSource{};
static void* Resolve(void* r,uint64_t handle){Check(r==registry,"real native ComponentsPool receiver");++resolves;if(throwResolve)RaiseException(EXCEPTION_ACCESS_VIOLATION,0,0,nullptr);return badGeneration?nullptr:handle==0x1234?skeleton:handle==0x5678?entity:nullptr;}
static const float* Original(void* p){Check(p==skeleton||p==skeleton+16,"original receiver forwarded");++forwards;return overrideSource?overrideSource:renderModels[0].v;}
static const float* WeaponWorld(void* p,int id){Check(p==weapon&&id==0,"accepted tracked weapon holder query");return heldTarget.v;}
static void Setup(){
 ModOptions::Set(ModOptions::Key::PalmForward,0); // Keep the86 reference cases exact; fit tested separately.
 ArmsIK::cache={};ArmsIK::published={};ArmsIK::localSkeleton=0;badGeneration=throwResolve=false;overrideSource=nullptr;
 auto g=MotionProbe::gameModule;Put(player,0,g+0x2479b40);Put(player,0x420,Ptr(fpp));Put(fpp,0,g+0x247b848);Put(fpp,0x40,Ptr(player));Put(fpp,0x90,0x1234);Put(fpp,0x888,Ptr(weapon));Put(weapon,0,g+0x273b388);Put(weapon,8,Ptr(weaponModel));Put(weapon,0x18,Ptr(weaponModel));
 Put(skeleton,0,engine+ArmsIK::SkeletonVtableRva);Put(skeleton,8,0x1234);Put(skeleton,0x10,Ptr(entity));Put(entity,8,0x5678);Put(skeleton,0x240,Ptr(locals));Put(skeleton,0x2a0,Ptr(simulationModels));Put(skeleton,0x2c0,Ptr(renderModels));Put(skeleton,0x2c8,116);Put(skeleton,0x2d0,Ptr(mesh));skeleton[0x2d8]=1;Put(mesh,0,engine+0x1bdb3f0);Put(mesh,0x78,Ptr(asset));Put(asset,8,Ptr(entries));
 root=Pose(2000,50,900);root.v[0]=0;root.v[2]=1;root.v[8]=-1;root.v[10]=0;memcpy(skeleton+0xe0,root.v,48);
 for(unsigned i=0;i<116;++i){Put(entries,i*0xd0+0x78,Ptr(names[i]));short parent=i?0:-1;memcpy(entries+i*0xd0+0xc6,&parent,2);sprintf_s(reinterpret_cast<char*>(names[i]),64,"other%u",i);renderModels[i]=ArmIkMath::Identity();}
 const int indices[2][5]={{44,45,46,52,72},{9,10,11,16,36}};const char* labels[2][5]={{"l_clavicle","l_upperarm","l_forearm","l_hand","l_handholder"},{"r_clavicle","r_upperarm","r_forearm","r_hand","r_handholder"}};
 for(unsigned h=0;h<2;++h){float side=h?-1.f:1.f;for(unsigned b=0;b<5;++b){auto id=indices[h][b];strcpy_s(reinterpret_cast<char*>(names[id]),64,labels[h][b]);short parent=b?short(indices[h][b-1]):0;memcpy(entries+id*0xd0+0xc6,&parent,2);}
 renderModels[indices[h][0]]=Pose(.04f*side,1.3f,0);renderModels[indices[h][1]]=Pose(.2f*side,1.3f,0);renderModels[indices[h][2]]=Pose(.24f*side,1.02f,0);renderModels[indices[h][3]]=Pose(.28f*side,.78f,0);renderModels[indices[h][4]]=ArmIkMath::Compose(renderModels[indices[h][3]],Pose(.08f,0,.025f));}
 short finger=16;memcpy(entries+20*0xd0+0xc6,&finger,2);finger=20;memcpy(entries+21*0xd0+0xc6,&finger,2);renderModels[20]=ArmIkMath::Compose(renderModels[16],Pose(.02f,0,0));renderModels[21]=ArmIkMath::Compose(renderModels[20],Pose(.025f,0,0));
 strcpy_s(reinterpret_cast<char*>(names[20]),64,"r_finger10");strcpy_s(reinterpret_cast<char*>(names[21]),64,"r_finger11");
 const char* twistNames[2][2]={{"l_foretwist","l_foretwist1"},{"r_foretwist","r_foretwist1"}};const unsigned twistIds[2][2]={{47,48},{12,13}};
 for(unsigned h=0;h<2;++h)for(unsigned t=0;t<2;++t){unsigned id=twistIds[h][t];short parent=t?short(twistIds[h][0]):short(indices[h][2]);memcpy(entries+id*0xd0+0xc6,&parent,2);strcpy_s(reinterpret_cast<char*>(names[id]),64,twistNames[h][t]);renderModels[id]=ArmIkMath::Compose(renderModels[indices[h][2]],Pose(t?.15f:.075f,0,0));}
 for(unsigned i=0;i<116;++i){const short parent=Read<short>(Ptr(entries)+i*0xd0+0xc6);M local=renderModels[i],inverse;if(parent>=0){Check(ArmIkMath::Inverse(renderModels[parent],inverse),"fixture reference parent invertible");local=ArmIkMath::Compose(inverse,renderModels[i]);}memcpy(entries+i*0xd0,local.v,48);}
 memcpy(simulationModels,renderModels,sizeof(renderModels));memcpy(locals,renderModels,sizeof(renderModels));memset(shadowCaster,0xa5,sizeof(shadowCaster));Put(fpp,0x20,Ptr(shadowCaster));
 auto& f=MotionProbe::latest;f={};f.player=Ptr(player);f.fpp=Ptr(fpp);f.weapon=Ptr(weapon);f.controllers.focused=true;f.controllers.sequence=1;f.gripValid[0]=f.gripValid[1]=f.valid[0]=f.valid[1]=true;
 for(unsigned h=0;h<2;++h){auto grip=ArmIkMath::Compose(root,Pose(h?-.3f:.3f,1.1f,.25f));memcpy(f.gripWorld[h],grip.v,48);}
 heldTarget=ArmIkMath::Compose(root,Pose(-.3f,1.1f,.25f));auto& s=NativeRifle::state;s={};s.player=f.player;s.fpp=f.fpp;s.weapon=f.weapon;s.model=Ptr(weaponModel);s.valid=s.holderApplied=true;s.handIndex=1;s.holderIndex=0;
 NativeRifle::installed=NativeClaw::installed=true;NativeClaw::state={};NativeRifle::worldMatrix=WeaponWorld;MotionProbe::nativeAimEnabled=true;ArmsIK::original=Original;ArmsIK::resolve=Resolve;ArmsIK::installed=true;ArmsIK::enabled=true;ArmsIK::faulted=false;
}
static void Fresh(){MotionProbe::latest.tick=NativeRifle::state.tick=GetTickCount64();++MotionProbe::latest.controllers.sequence;ArmsIK::Frame(true);}
static const float* ReadPose(bool dxrt=false){return ArmsIK::Invoke(skeleton,engine+(dxrt?0x4dac2f:0x4ec3fb));}
static void RecordedCases(){
 for(unsigned which=0;which<2;++which){Setup();
  const auto& recorded=which?RecordedIk68::scorpio:RecordedIk68::oneHand;
  for(unsigned i=0;i<116;++i){renderModels[i]=recorded[i];strcpy_s(reinterpret_cast<char*>(names[i]),64,RecordedIk68::names[i]);memcpy(entries+i*0xd0,RecordedIk68::bind[i].v,48);memcpy(entries+i*0xd0+0xc6,&RecordedIk68::parents[i],2);}
  heldTarget=ArmIkMath::Compose(root,Pose(-.35f,1.15f,.25f));auto left=ArmIkMath::Compose(root,Pose(.35f,1.15f,.25f));memcpy(MotionProbe::latest.gripWorld[0],left.v,48);Fresh();
  M before[116];memcpy(before,renderModels,sizeof(before));auto result=ReadPose();Check(result!=renderModels[0].v,"actual recorded weapon pose supports reference IK");const auto pose=reinterpret_cast<const M*>(result);
  for(auto chain:{std::array<unsigned,4>{9,10,11,16},std::array<unsigned,4>{44,45,46,52}}){for(auto id:chain)for(unsigned c=0;c<3;++c)Near(ArmIkMath::Length(ArmIkMath::Column(pose[id],c)),1,.0005f);Near(ArmIkMath::Length(ArmIkMath::Pos(pose[chain[2]])-ArmIkMath::Pos(pose[chain[1]])),.29905f,.0005f);Near(ArmIkMath::Length(ArmIkMath::Pos(pose[chain[3]])-ArmIkMath::Pos(pose[chain[2]])),.25904f,.0005f);}
  for(unsigned id:{12u,13u,47u,48u})for(unsigned c=0;c<3;++c)Near(ArmIkMath::Length(ArmIkMath::Column(pose[id],c)),1,.0005f);
  Near(ArmIkMath::Length(ArmIkMath::Column(pose[14],0)),.124114f,.0005f);Check(ArmsIK::twistPlacements>=4,"actual foretwist helpers are posed from tracked wrist");
  for(unsigned id:{20u,21u,56u,57u}){const auto parent=RecordedIk68::parents[id];Near(ArmIkMath::Length(ArmIkMath::Pos(pose[id])-ArmIkMath::Pos(pose[parent])),ArmIkMath::Length(ArmIkMath::Pos(RecordedIk68::bind[id])),.0005f);M inverse,nativeCurl,posedCurl;Check(ArmIkMath::Inverse(before[parent],inverse)&&ArmIkMath::Normalize(ArmIkMath::Compose(inverse,before[id]),nativeCurl),"recorded native finger curl valid");Check(ArmIkMath::Inverse(pose[parent],inverse)&&ArmIkMath::Normalize(ArmIkMath::Compose(inverse,pose[id]),posedCurl),"posed finger curl valid");for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)Near(nativeCurl.v[r*4+c],posedCurl.v[r*4+c],.0005f);}
  Check(!memcmp(before,renderModels,sizeof(before)),"actual recorded native pose remains unchanged");
  M frame[116];memcpy(frame,result,sizeof(frame));const auto wrist=pose[16];renderModels[11]=ArmIkMath::Twist(renderModels[11],{1,0,0},1.4f);renderModels[12]=ArmIkMath::Twist(renderModels[12],{1,0,0},2.1f);Fresh();const auto after=reinterpret_cast<const M*>(ReadPose());
  for(unsigned i=0;i<12;++i)Near(after[16].v[i],wrist.v[i],.0005f);for(unsigned id:{9u,10u,11u,12u,13u})for(unsigned i=0;i<12;++i)Near(after[id].v[i],frame[id].v[i],.0005f);
 }
 auto neutral=ArmIkMath::Identity();for(float angle:{-3.14159f,-1.7f,0.f,1.7f,3.14159f,4.7f}){auto desired=ArmIkMath::Twist(neutral,{1,0,0},angle);auto restored=ArmIkMath::Twist(neutral,{1,0,0},ArmIkMath::AxialTwist(neutral,desired,{1,0,0}));for(unsigned i=0;i<12;++i)Near(restored.v[i],desired.v[i],.0005f);}
 puts("PASS recorded one-handed/Scorpio shrink regression: reference0.299/0.259m lengths, unit hand scale despite0.882/0.738 animation, fixed finger lengths/native curl, reference helper/FX scale, tracked axial foretwists and native-animation-roll independence.");
}
static void NativePe(const char* path){
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"engine opens");auto map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);auto image=static_cast<unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(image,"actual native PE maps data only");
 Check(ArmsIK::Guards(Ptr(image)),"actual model getter, two skinning caller sites and generation resolver guards");
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+reinterpret_cast<IMAGE_DOS_HEADER*>(image)->e_lfanew);
 const auto defaultGetter=Read<uintptr_t>(Ptr(image)+0x1bdb3f0+0xc8);Check(defaultGetter==nt->OptionalHeader.ImageBase+0x1138520||defaultGetter==Ptr(image)+0x1138520,"actual CCompactMesh reference-local getter slot");
 auto col=Read<uintptr_t>(Ptr(image)+ArmsIK::SkeletonVtableRva-8);auto base=col>=Ptr(image)&&col<Ptr(image)+nt->OptionalHeader.SizeOfImage?Ptr(image):nt->OptionalHeader.ImageBase;auto td=Read<unsigned>(Ptr(image)+col-base+12);Check(!strcmp(reinterpret_cast<char*>(image+td+16),".?AVCoSkeleton@@"),"real native skeleton RTTI");
 auto code=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));Check(code,"isolated trampoline buffer");memcpy(code,image+ArmsIK::ModelGetterRva,96);void* trampoline{};
 Check(MH_Initialize()==MH_OK,"MinHook initializes");Check(MH_CreateHook(code,reinterpret_cast<void*>(&ArmsIK::Models),&trampoline)==MH_OK&&trampoline,"actual native getter prologue supports isolated trampoline");Check(MH_EnableHook(code)==MH_OK&&MH_DisableHook(code)==MH_OK&&MH_RemoveHook(code)==MH_OK,"isolated hook lifecycle");MH_Uninitialize();VirtualFree(code,0,MEM_RELEASE);
 UnmapViewOfFile(image);CloseHandle(map);CloseHandle(file);
}
static void GripRegressions(){
 Setup();auto local=Pose(.035f,-.02f,.06f);renderModels[36]=ArmIkMath::Compose(renderModels[16],local);NativeRifle::state.gripMesh=0x1111;Fresh();auto result=ReadPose();Check(result!=renderModels[0].v,"authored grip regression uses private pose");
 M reference;memcpy(reference.v,entries+36*0xd0,48);
 for(unsigned i=0;i<12;++i)Near(ArmsIK::cache.grip[1].local.v[i],reference.v[i]);
 Check(ArmsIK::cache.grip[1].asset==0x1111,"grip cache still tracks weapon asset");
 local=Pose(.055f,.012f,.04f);renderModels[36]=ArmIkMath::Compose(renderModels[16],local);NativeRifle::state.gripMesh=0x2222;Fresh();ReadPose();
 for(unsigned i=0;i<12;++i)Near(ArmsIK::cache.grip[1].local.v[i],reference.v[i]);
 Check(ArmsIK::cache.grip[1].asset==0x2222,"asset changes retain fixed anatomical grip");
 Setup();renderModels[72]=ArmIkMath::Compose(renderModels[52],Pose(-.09f,.04f,-.01f));Fresh();ReadPose();memcpy(reference.v,entries+72*0xd0,48);
 for(unsigned i=0;i<12;++i)Near(ArmsIK::cache.grip[0].local.v[i],reference.v[i]);
 Check(!ArmsIK::cache.grip[0].weapon,"free left hand ignores native weapon-animation grip frame");
 auto& state=NativeRifle::state;state.kind=WeaponTypes::Kind::Melee;state.grip.twoHandedMelee=true;state.hold.valid=true;state.hold.epoch=NativeRifle::gripEpoch;state.hold.owner=1;state.hold.held[1]=true;state.hold.local[1]=Pose(.02f,.08f,0);Fresh();ReadPose();memcpy(reference.v,entries+36*0xd0,48);
 Check(ArmsIK::cache.grip[1].role==3,"captured arbitrary grip has distinct anatomical calibration role");for(unsigned i=0;i<12;++i)Near(ArmsIK::cache.grip[1].local.v[i],reference.v[i]);
 puts("PASS stage86 fixed anatomical palm for held/free/captured hands despite animated translation and asset changes; reference dimensions unchanged");
}
static void StablePositionRegressions(){
 for(const auto& sample:RecordedIk86::poses)for(unsigned holding=0;holding<2;++holding){Setup();
  root=sample.root;memcpy(skeleton+0xe0,root.v,48);
  for(unsigned i=0;i<116;++i){renderModels[i]=RecordedIk85::smgNative[i];strcpy_s(reinterpret_cast<char*>(names[i]),64,RecordedIk68::names[i]);memcpy(entries+i*0xd0,RecordedIk85::smgBind[i].v,48);memcpy(entries+i*0xd0+0xc6,&RecordedIk68::parents[i],2);}
  renderModels[6]=sample.torso;auto& f=MotionProbe::latest;auto& s=NativeRifle::state;s.handIndex=holding;
  for(unsigned h=0;h<2;++h){memcpy(f.gripWorld[h],sample.grip[h].v,48);memcpy(f.handWorld[h],sample.fitted[h].v,48);f.handValid[h]=true;renderModels[h?16:52]=sample.nativeWrist[h];renderModels[h?36:72]=sample.nativeHolder[h];}
  heldTarget=sample.grip[holding];M expected[2];
  for(unsigned h=0;h<2;++h){M canonical,native=ArmIkMath::Identity();ArmIkMath::Position(native,ArmIkMath::Pos(sample.fitted[h]));Check(MakeWeaponPose(sample.fitted[h].v,native.v,nullptr,canonical.v,WeaponAxes::BladePlusY),"recorded anatomical target");expected[h]=ArmIkMath::Compose(canonical,ArmIkMath::InverseRigid(RecordedIk85::smgBind[h?36:72]));}
  // Actual mine preparation crossed from +10cm to -7.86cm in wrist-local X.
  // Re-equip, action, support/captured role and invalid->valid transitions may
  // never redefine the already calibrated anatomical palm.
  const V animated[]{{.07188f,-.00382f,.0428f},{-.07860f,-.01450f,.05934f},{.11167f,.00642f,.03173f},{.10311f,.00548f,.03291f},{.7f,0,0},{.09999f,0,.03004f}};
  for(unsigned variant=0;variant<6;++variant){M local=ArmIkMath::Twist(ArmIkMath::Identity(),{1,0,0},float(variant)*1.3f);ArmIkMath::Position(local,animated[variant]);renderModels[holding?36:72]=ArmIkMath::Compose(renderModels[holding?16:52],local);s.gripMesh=0x1000+variant;s.hold={};
   if(variant==3){s.hold.valid=true;s.hold.epoch=NativeRifle::gripEpoch;s.hold.held[holding]=true;s.hold.owner=holding;s.hold.local[holding]=ArmIkMath::Identity();}if(variant==4)ArmsIK::Invalidate();
   M before[116];memcpy(before,renderModels,sizeof(before));Fresh();const auto result=ReadPose();Check(result!=renderModels[0].v,"recorded tracked pose is private");const auto pose=reinterpret_cast<const M*>(result);
   for(unsigned h=0;h<2;++h){const auto wrist=ArmIkMath::Compose(root,pose[h?16:52]);Near(ArmIkMath::Length(ArmIkMath::Pos(wrist)-ArmIkMath::Pos(expected[h])),0,.001f);for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)Near(wrist.v[r*4+c],expected[h].v[r*4+c],.0006f);
    auto grip=ArmIkMath::Compose(root,pose[h?36:72]);Near(ArmIkMath::Length(ArmIkMath::Pos(grip)-ArmIkMath::Pos(sample.fitted[h])),0,.001f);
   }
   for(auto chain:{std::array<unsigned,4>{9,10,11,16},std::array<unsigned,4>{44,45,46,52}}){Near(ArmIkMath::Length(ArmIkMath::Pos(pose[chain[2]])-ArmIkMath::Pos(pose[chain[1]])),.29905f,.0006f);Near(ArmIkMath::Length(ArmIkMath::Pos(pose[chain[3]])-ArmIkMath::Pos(pose[chain[2]])),.25904f,.0006f);for(auto id:chain)for(unsigned c=0;c<3;++c)Near(ArmIkMath::Length(ArmIkMath::Column(pose[id],c)),1,.0006f);}
   Check(!memcmp(before,renderModels,sizeof(before)),"stable grip leaves native skeleton untouched");
  }
 }
 puts("PASS stage86 recorded SMG reach and mine palm transitions: calibrated wrists/grips stay within1mm across animation, asset, role, epoch and invalid->valid changes on both hands; fixed0.299/0.259m arms, unit scale, native banks unchanged");
}
static void PalmFitRegressions(){
 for(unsigned holding=0;holding<2;++holding){Setup();NativeRifle::state.handIndex=holding;Fresh();auto& f=MotionProbe::latest;M zero,fit,freeBefore,freeAfter;uintptr_t owner{};
  Check(ArmsIK::HolderTarget(f,holding,zero,owner)&&ArmsIK::HolderTarget(f,holding^1,freeBefore,owner),"baseline held/free targets");const auto original=f;const auto state=NativeRifle::state;
  for(float cm:{1.f,-1.f,0.f}){ModOptions::Set(ModOptions::Key::PalmForward,cm);Check(ArmsIK::HolderTarget(f,holding,fit,owner)&&ArmsIK::HolderTarget(f,holding^1,freeAfter,owner),"independent held palm fit target");for(unsigned r=0;r<3;++r)Near(fit.v[r*4+3]-zero.v[r*4+3],-f.gripWorld[holding][r*4+2]*cm*.01f,.0004f);for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)Near(fit.v[r*4+c],zero.v[r*4+c]);Check(!memcmp(freeBefore.v,freeAfter.v,48),"held palm fit cannot change calibrated free hand");Check(!memcmp(&f,&original,sizeof(f))&&!memcmp(&NativeRifle::state,&state,sizeof(state)),"visual palm fit leaves physical tracking/weapon state unchanged");}
 }
 for(unsigned holding=0;holding<2;++holding){Setup();NativeRifle::state.handIndex=holding;Fresh();auto& f=MotionProbe::latest;M raw;memcpy(raw.v,f.gripWorld[holding],48);const std::array<float,6> p{0,0,0,-23,-171,90};ModOptions::SetMany(ModCalibration::Changes(holding,p));const auto fitted=ArmIkMath::Compose(raw,ModCalibration::Pose(p));memcpy(f.handWorld[holding],fitted.v,48);f.handValid[holding]=true;ModOptions::Set(ModOptions::Key::PalmForward,1);M before,after;uintptr_t owner{};Check(ArmsIK::HolderTarget(f,holding,before,owner),"fitted palm forward target");const auto moved=ArmIkMath::Twist(raw,{0,1,0},1.2f);memcpy(f.gripWorld[holding],moved.v,48);Check(ArmsIK::HolderTarget(f,holding,after,owner),"guided frozen hand with live rotating controller");for(unsigned i=0;i<12;++i)Near(before.v[i],after.v[i],.0004f);ModOptions::SetMany(ModCalibration::Changes(holding,{}));}
 ModOptions::Set(ModOptions::Key::PalmForward,0);puts("PASS stage87 independent +/-1cm held-palm fit on both hands: weapon/tracking/unarmed target/rotation unchanged; guided fitted-hand freeze retains offset despite live rotation");
}
static void WeaponGuideRegressions(){
 Setup();Fresh();auto& f=MotionProbe::latest;auto& s=NativeRifle::state;s.grip.assetKey=0x8800;f.controllers.buttons.hand[0].active=f.controllers.buttons.hand[1].active=true;
 auto context=NativeRifle::CalibrationContext(s,f,heldTarget);Check(WeaponCalibration::Request(context,false),"weapon guide accepts stable native context");f.gripWorld[1][3]+=.08f;M target;uintptr_t owner{};Check(ArmsIK::HolderTarget(f,1,target,owner)&&!owner,"weapon guide releases visible hand from frozen weapon");Near(target.v[3],f.gripWorld[1][3]);
 WeaponCalibration::Cancel("test finished");WeaponCalibration::Observe(true,f.player,f.weapon,f.gripValid,f.controllers.buttons);Check(!WeaponCalibration::Active(),"guide cancellation releases only its own gate");
 s.fit.slots[1]={ArmIkMath::Identity(),true};ModOptions::Set(ModOptions::Key::PalmForward,1);Check(ArmsIK::HolderTarget(f,1,target,owner)&&owner==f.weapon,"configured grip returns held anatomical target");for(unsigned axis:{3u,7u,11u})Near(target.v[axis],heldTarget.v[axis],.0004f);Check(!ModCalibration::Active(),"weapon guide never starts hand calibration");ModOptions::Set(ModOptions::Key::PalmForward,0);
 puts("PASS stage88 live IK hands during weapon freeze, independent calibration gate, saved grip bypasses generic palm fudge; hand profile and physical weapon unchanged");
}
static void WeaponSwitchRegressions(){
 Setup();
 for(unsigned i=0;i<116;++i){renderModels[i]=RecordedIk83::bowNative[i];strcpy_s(reinterpret_cast<char*>(names[i]),64,RecordedIk68::names[i]);memcpy(entries+i*0xd0,RecordedIk83::bowBind[i].v,48);memcpy(entries+i*0xd0+0xc6,&RecordedIk68::parents[i],2);}
 // Use one unchanged calibrated controller pose. The bow's mesh axes and
 // native handholder animation must not rotate either physical wrist.
 M baseline[2];auto& f=MotionProbe::latest;auto& state=NativeRifle::state;
 // Include a large pre-existing mixed calibration, not only identity poses.
 // These synthetic offsets stress quarter-turn compensation on the left.
 const std::array<float,6> profiles[2]{{-1,-3,2,30,-15,93},{-5,0,4,-15,-3,-6}};
 for(unsigned h=0;h<2;++h){M raw;memcpy(raw.v,f.gripWorld[h],48);const auto calibrated=ArmIkMath::Compose(raw,ModCalibration::Pose(profiles[h]));memcpy(f.gripWorld[h],calibrated.v,48);}
 for(unsigned h=0;h<2;++h){M ref;memcpy(ref.v,entries+(h?36:72)*0xd0,48);M nativePose=ArmIkMath::Identity();ArmIkMath::Position(nativePose,{f.gripWorld[h][3],f.gripWorld[h][7],f.gripWorld[h][11]});M canonical;Check(MakeWeaponPose(f.gripWorld[h],nativePose.v,nullptr,canonical.v,WeaponAxes::BladePlusY),"known canonical controller frame");baseline[h]=ArmIkMath::Compose(canonical,ArmIkMath::InverseRigid(ref));}
 for(unsigned holding=0;holding<2;++holding){
  state.handIndex=holding;state.grab={};state.hold={};state.grip={};state.grip.primary=ArmIkMath::Identity();heldTarget=ArmIkMath::Identity();ArmIkMath::Position(heldTarget,{f.gripWorld[holding][3],f.gripWorld[holding][7],f.gripWorld[holding][11]});
  const unsigned handId=holding?16:52,holderId=holding?36:72;M authored=RecordedIk83::bowBind[holderId];
  for(float angle:{0.f,1.5707963f,-1.5707963f,3.05f,-3.05f}){
   // Asset switches force re-reading the native handholder. Rotation noise is
   // deliberate and reproduces the old quarter-turn weapon-switch defect.
   renderModels[holderId]=ArmIkMath::Compose(renderModels[handId],ArmIkMath::Twist(authored,{1,0,0},angle));heldTarget=ArmIkMath::Twist(heldTarget,{0,1,0},angle);state.gripMesh+=1;
   Fresh();const auto result=ReadPose();Check(result!=renderModels[0].v,"recorded bow produces private IK");const auto pose=reinterpret_cast<const M*>(result);
   for(unsigned h=0;h<2;++h){auto world=ArmIkMath::Compose(root,pose[h?16:52]);for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)Near(world.v[r*4+c],baseline[h].v[r*4+c],.0006f);}
   for(auto chain:{std::array<unsigned,4>{9,10,11,16},std::array<unsigned,4>{44,45,46,52}}){Near(ArmIkMath::Length(ArmIkMath::Pos(pose[chain[2]])-ArmIkMath::Pos(pose[chain[1]])),.29905f,.0006f);Near(ArmIkMath::Length(ArmIkMath::Pos(pose[chain[3]])-ArmIkMath::Pos(pose[chain[2]])),.25904f,.0006f);}
  }
 }
 // A profile rotation remains authoritative; changing native mesh axes may
 // not erase it. No weapon, shadow or native skeleton is written by IK.
 auto controller=ArmIkMath::Twist(ArmIkMath::Identity(),{0,0,1},.4f);ArmIkMath::Position(controller,{f.gripWorld[1][3],f.gripWorld[1][7],f.gripWorld[1][11]});memcpy(f.gripWorld[1],controller.v,48);Fresh();auto rotated=reinterpret_cast<const M*>(ReadPose());M expected,ref,nativePose=ArmIkMath::Identity();memcpy(ref.v,entries+36*0xd0,48);ArmIkMath::Position(nativePose,ArmIkMath::Pos(controller));Check(MakeWeaponPose(controller.v,nativePose.v,nullptr,expected.v,WeaponAxes::BladePlusY),"calibrated wrist frame");expected=ArmIkMath::Compose(expected,ArmIkMath::InverseRigid(ref));auto actual=ArmIkMath::Compose(root,rotated[16]);for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)Near(actual.v[r*4+c],expected.v[r*4+c],.0006f);
 // Fractional forearm helpers must pass the +/-pi branch continuously, not
 // jump by half a revolution when the wrist rolls through180 degrees.
 float previous=0;bool valid=false;for(int degrees=0;degrees<=720;++degrees){const float a=degrees*.01745329252f,principal=std::remainder(a,6.28318530718f),unwrapped=ArmIkMath::ContinuousTwist(principal,previous,valid);if(valid)Check(fabsf(unwrapped-previous)<.018f,"continuous forearm twist across repeated wrist turns");Near(unwrapped,a,.0001f);previous=unwrapped;valid=true;}
 const auto& rig=ArmsIK::cache.rig;for(unsigned h=0;h<2;++h){const auto& ids=rig.bones[h];const auto* posed=reinterpret_cast<const M*>(ArmsIK::output);const auto axis=ArmIkMath::Pos(posed[ids[3]])-ArmIkMath::Pos(posed[ids[2]]);for(unsigned helper=0;helper<2;++helper){const int id=rig.twist[h][helper];const auto neutral=ArmIkMath::Compose(posed[ids[2]],rig.twistRelative[h][helper]);const auto boneAxis=ArmIkMath::Pos(rig.bindLocal[ids[3]]);const float fraction=ArmIkMath::Dot(ArmIkMath::Pos(rig.twistRelative[h][helper]),boneAxis)/ArmIkMath::Dot(boneAxis,boneAxis);Check(fraction>.1f&&fraction<.9f,"twist distributed inside forearm rather than all at elbow");const auto wanted=ArmIkMath::Twist(neutral,axis,ArmsIK::cache.twistAngle[h]*fraction);for(unsigned i=0;i<12;++i)Near(posed[id].v[i],wanted.v[i],.0006f);}}
 puts("PASS recorded bow/cross-hand weapon switches: shared calibrated wrist orientation independent of mesh/native handholder quarter-turns, fixed anatomical grip and arm lengths; proportional forearm roll and continuous +/-pi crossings");
}
static void GripAnchorRegressions(){
 for(unsigned recorded=0;recorded<2;++recorded)for(unsigned holding=0;holding<2;++holding){Setup();
  if(recorded)for(unsigned i=0;i<116;++i){renderModels[i]=RecordedIk85::smgNative[i];strcpy_s(reinterpret_cast<char*>(names[i]),64,RecordedIk68::names[i]);memcpy(entries+i*0xd0,RecordedIk85::smgBind[i].v,48);memcpy(entries+i*0xd0+0xc6,&RecordedIk68::parents[i],2);}
  auto& f=MotionProbe::latest;auto& state=NativeRifle::state;state.handIndex=holding;
  M raw;memcpy(raw.v,f.gripWorld[holding],48);const auto fit=ArmIkMath::Compose(raw,ModCalibration::Pose({-4,-7,-2,-23,-171,90}));
  f.handValid[holding]=true;memcpy(f.handWorld[holding],fit.v,48);memcpy(f.rawGripWorld[holding],raw.v,48);f.rawGripValid[holding]=true;
  // The publisher supplies fitted position and original tracked rotation to
  // the weapon. A fit is applied once; wrist rotation never rotates the gun.
  for(unsigned axis=0;axis<3;++axis)f.gripWorld[holding][axis*4+3]=fit.v[axis*4+3];heldTarget=raw;ArmIkMath::Position(heldTarget,ArmIkMath::Pos(fit));const auto physical=heldTarget;
  M target;uintptr_t owner{};Check(ArmsIK::HolderTarget(f,holding,target,owner),"common grip anchor produces held hand target");for(unsigned axis:{3u,7u,11u})Near(target.v[axis],heldTarget.v[axis],.0004f);
  Check(!memcmp(heldTarget.v,physical.v,48),"IK does not apply the fitted position to the weapon twice");for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)Near(heldTarget.v[r*4+c],raw.v[r*4+c]);
  Fresh();const auto result=ReadPose();Check(result!=renderModels[0].v,"common anchor reaches private skinning");const auto pose=reinterpret_cast<const M*>(result);const auto rendered=ArmIkMath::Compose(root,pose[holding?36:72]);Near(ArmIkMath::Length(ArmIkMath::Pos(rendered)-ArmIkMath::Pos(heldTarget)),0,.006f);
  // During guided repositioning the hand is frozen but the weapon stays live.
  f.handWorld[holding][3]-=.04f;Check(ArmsIK::HolderTarget(f,holding,target,owner),"frozen hand preview remains valid");Near(target.v[3],heldTarget.v[3]-.04f,.0004f);Check(!memcmp(heldTarget.v,physical.v,48),"guided preview never freezes or moves actual weapon");
 }
 puts("PASS stage85 common grip anchor: synthetic and recorded SMG on both hands; rendered palm/weapon grip coincide under large mixed fit; original weapon rotation, no double offset, guided hand freeze with live weapon");
}
static void HiddenRegressions(){
 Setup();ArmsIK::hideBody=true;ArmsIK::enabled=false;ArmsIK::Invalidate();MotionProbe::nativeAimEnabled=false;MotionProbe::latest.gripValid[0]=MotionProbe::latest.gripValid[1]=false;
 M native[116],sim[116],local[116];memcpy(native,renderModels,sizeof(native));memcpy(sim,simulationModels,sizeof(sim));memcpy(local,locals,sizeof(local));const auto held=heldTarget;
 Fresh();auto pose=ReadPose();Check(pose!=renderModels[0].v,"hidden body works with IK off, motion attachment off and no controller hand poses");auto matrices=reinterpret_cast<const M*>(pose);
 for(unsigned i=0;i<116;++i){Near(matrices[i].v[0],.000001f,.0000001f);Near(matrices[i].v[7],-100);for(float v:matrices[i].v)Check(std::isfinite(v),"hidden private skinning matrices finite");}
 M frozen[116];memcpy(frozen,pose,sizeof(frozen));Check(ReadPose(true)!=renderModels[0].v&&!memcmp(frozen,ArmsIK::output,sizeof(frozen)),"both eye CPU/DXRT reads share the same hidden body pose");
 Check(ArmsIK::Invoke(skeleton,engine+0x517866)!=renderModels[0].v&&!memcmp(frozen,ArmsIK::output,sizeof(frozen)),"native render history receives the matching private hidden pose");
 Check(!memcmp(native,renderModels,sizeof(native))&&!memcmp(sim,simulationModels,sizeof(sim))&&!memcmp(local,locals,sizeof(local))&&!memcmp(held.v,heldTarget.v,48),"hiding never modifies native banks, animation or the weapon");for(auto value:shadowCaster)Check(value==0xa5,"hiding keeps the separate shadow buffer untouched");
 Check(ArmsIK::Invoke(skeleton,engine+1)==renderModels[0].v&&ArmsIK::Invoke(skeleton+16,engine+0x4ec3fb)==renderModels[0].v,"foreign caller and foreign skeleton remain native when hidden");
 ArmsIK::Frame(false);Check(ReadPose()==renderModels[0].v,"hidden pose requires current tracked gameplay owner");
 ArmsIK::hideBody=false;ArmsIK::Invalidate();Check(ReadPose()==renderModels[0].v,"hidden mode off restores original pointer immediately");ArmsIK::enabled=true;MotionProbe::nativeAimEnabled=true;Setup();Fresh();Check(ReadPose()!=renderModels[0].v&&ArmsIK::cache.models[16].v[7]>-10,"tracked body can return after hiding without collapsed history");
 puts("PASS stage82 coupled IK-off/body-hide: local private CPU/DXRT/history, fixed stereo pose, finite collapse, no native bank/shadow/weapon writes, owner/foreign/OFF restoration");
}
int main(int argc,char** argv){
 Check(argc==2,"engine PE argument");Check(!ArmsIK::enabled,"IK starts OFF");Math();NativePe(argv[1]);
 auto game=VirtualAlloc(nullptr,0x3ba7000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE),eng=VirtualAlloc(nullptr,0x2d70000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);Check(game&&eng,"fixture modules");engine=Ptr(eng);MotionProbe::gameModule=Ptr(game);Put(game,0x34b9360,Ptr(registry));tls=TlsAlloc();Put(eng,0x19b09c8,Ptr(tlsGlobal));Put(tlsGlobal,0,Ptr(tlsManager));memcpy(tlsManager+8,&tls,4);TlsSetValue(tls,reinterpret_cast<void*>(2));Setup();Fresh();
 RecordedCases();GripRegressions();StablePositionRegressions();PalmFitRegressions();WeaponGuideRegressions();WeaponSwitchRegressions();GripAnchorRegressions();HiddenRegressions();Setup();Fresh();
 auto& heldState=NativeRifle::state;heldState.grip.hasSupport=true;heldState.grip.primary=Pose(0,-.14f,0);heldState.grip.support=Pose(0,0,.25f);heldState.grab.held=true;
 M target;uintptr_t targetWeapon{};Check(ArmsIK::HolderTarget(MotionProbe::latest,1,target,targetWeapon)&&targetWeapon==Ptr(weapon),"lower primary weapon supplies right IK grip target");auto wanted=ArmIkMath::Compose(heldTarget,heldState.grip.primary);for(unsigned i:{3u,7u,11u})Near(target.v[i],wanted.v[i]);
 Check(ArmsIK::HolderTarget(MotionProbe::latest,0,target,targetWeapon)&&targetWeapon==Ptr(weapon),"grabbed support supplies left IK target from same weapon");wanted=ArmIkMath::Compose(heldTarget,heldState.grip.support);for(unsigned i:{3u,7u,11u})Near(target.v[i],wanted.v[i]);
 heldState.grab.held=false;Check(ArmsIK::HolderTarget(MotionProbe::latest,0,target,targetWeapon)&&!targetWeapon,"released support returns to independent tracked hand");
 heldState.kind=WeaponTypes::Kind::Melee;heldState.grip.twoHandedMelee=true;heldState.hold.valid=true;heldState.hold.epoch=NativeRifle::gripEpoch;heldState.hold.owner=0;heldState.handIndex=0;heldState.hold.held[0]=true;heldState.hold.local[0]=Pose(.03f,.28f,-.02f);
 Check(ArmsIK::HolderTarget(MotionProbe::latest,0,target,targetWeapon)&&targetWeapon==Ptr(weapon),"left ownership supplies captured arbitrary IK grip");wanted=ArmIkMath::Compose(heldTarget,heldState.hold.local[0]);for(unsigned i:{3u,7u,11u})Near(target.v[i],wanted.v[i]);
 Check(ArmsIK::HolderTarget(MotionProbe::latest,1,target,targetWeapon)&&!targetWeapon,"released right hand is independent while left owns weapon");heldState.hold.held[1]=true;heldState.hold.local[1]=Pose(-.02f,-.31f,.01f);Check(ArmsIK::HolderTarget(MotionProbe::latest,1,target,targetWeapon)&&targetWeapon==Ptr(weapon),"regripped right hand uses its new captured IK grip");wanted=ArmIkMath::Compose(heldTarget,heldState.hold.local[1]);for(unsigned i:{3u,7u,11u})Near(target.v[i],wanted.v[i]);
 Setup();Fresh();ArmsIK::placed=0;
 MotionProbe::nativeAimEnabled=false;ArmsIK::Attachment(false);Check(!ArmsIK::enabled&&ReadPose()==renderModels[0].v,"F3 off restores native arms");
 MotionProbe::nativeAimEnabled=true;auto attachmentEpoch=ArmsIK::epoch.load();ArmsIK::Attachment(true);Check(ArmsIK::enabled&&ArmsIK::epoch>attachmentEpoch,"F3 on enables visible IK and invalidates history");Fresh();Check(ReadPose()!=renderModels[0].v,"F3 on renders private IK without CtrlF5");
 ArmsIK::Toggle();Check(!ArmsIK::enabled&&ReadPose()==renderModels[0].v,"CtrlF5 comparison can disable IK during attachment");ArmsIK::Attachment(false);ArmsIK::Attachment(true);Check(ArmsIK::enabled,"next F3 cycle restores IK default-on");ArmsIK::faulted=true;ArmsIK::enabled=false;ArmsIK::Attachment(true);Check(!ArmsIK::enabled,"F3 cannot re-enable faulted IK");ArmsIK::faulted=false;ArmsIK::installed=false;ArmsIK::Attachment(true);Check(!ArmsIK::enabled,"F3 cannot enable missing IK hooks");ArmsIK::installed=true;Setup();Fresh();ArmsIK::placed=0;
 M native[116],sim[116],local[116];memcpy(native,renderModels,sizeof(native));memcpy(sim,simulationModels,sizeof(sim));memcpy(local,locals,sizeof(local));auto held=heldTarget;
 ArmsIK::enabled=false;auto before=resolves;Check(ReadPose()==renderModels[0].v&&resolves==before,"OFF forwards native pointer without extra native owner queries");ArmsIK::enabled=true;
 auto posed=ReadPose();Check(posed!=renderModels[0].v&&ArmsIK::placed==1,"CPU skinning receives a private IK pose");Check(Ptr(posed)%16==0,"native SSE matrix alignment");auto matrices=reinterpret_cast<const M*>(posed);Check(ArmsIK::cache.rig.bones[1][3]==16&&ArmsIK::cache.rig.bones[0][3]==52,"CBS116 wrist indices dynamically resolved");
 auto worldHolder=ArmIkMath::Compose(root,matrices[36]);Near(ArmIkMath::Length(ArmIkMath::Pos(worldHolder)-ArmIkMath::Pos(heldTarget)),0,.006f);
 Near(ArmIkMath::Length(ArmIkMath::Pos(matrices[11])-ArmIkMath::Pos(matrices[10])),ArmIkMath::Length(ArmIkMath::Pos(native[11])-ArmIkMath::Pos(native[10])));Near(ArmIkMath::Length(ArmIkMath::Pos(matrices[16])-ArmIkMath::Pos(matrices[11])),ArmIkMath::Length(ArmIkMath::Pos(native[16])-ArmIkMath::Pos(native[11])));
 M inv;Check(ArmIkMath::Inverse(matrices[16],inv),"posed wrist invertible");auto finger=ArmIkMath::Compose(inv,matrices[20]);Near(ArmIkMath::Pos(finger).x,.02f);Check(!memcmp(matrices[80].v,native[80].v,48),"unrelated torso/neck bones retain native pose");
 Check(!memcmp(native,renderModels,sizeof(native))&&!memcmp(sim,simulationModels,sizeof(sim))&&!memcmp(local,locals,sizeof(local))&&!memcmp(held.v,heldTarget.v,48),"neither skeleton bank, shared animation locals nor weapon mutated");for(auto value:shadowCaster)Check(value==0xa5,"legacy shadow caster untouched");
 M frozen[116];memcpy(frozen,posed,sizeof(frozen));auto placedBefore=ArmsIK::placed.load();renderModels[16]=Pose(-.1f,.5f,0);Check(ReadPose(true)!=renderModels[0].v&&ArmsIK::placed==placedBefore&&!memcmp(frozen,ArmsIK::output,sizeof(frozen)),"DXRT and second-eye reads share same frozen pose even if native source changes");memcpy(renderModels,native,sizeof(native));
 Fresh();Check(ArmsIK::Invoke(skeleton,engine+0x517866)!=renderModels[0].v&&ArmsIK::placed==placedBefore&&!memcmp(frozen,ArmsIK::output,sizeof(frozen)),"native previous-frame copy receives last rendered IK pose before new sample is solved");ReadPose();Check(ArmsIK::placed==placedBefore+1,"new controller sequence creates a new current render pose");
 before=resolves;Check(ArmsIK::Invoke(skeleton+16,engine+0x4ec3fb)==renderModels[0].v&&resolves==before,"foreign skeleton fast path retains native pointer");Check(ArmsIK::Invoke(skeleton,engine+1)==renderModels[0].v,"non-skinning caller retains native pointer");
 TlsSetValue(tls,reinterpret_cast<void*>(1));Check(ReadPose()==renderModels[0].v,"gameplay context1 never substitutes IK");TlsSetValue(tls,nullptr);Check(ReadPose()==renderModels[0].v,"worker context0 never substitutes IK");TlsSetValue(tls,reinterpret_cast<void*>(2));
 MapPanel::visible=1;Check(ReadPose()==renderModels[0].v,"menu immediately retains native");MapPanel::visible=0;MotionProbe::nativeAimEnabled=false;Check(ReadPose()==renderModels[0].v,"F3 OFF immediate native");MotionProbe::nativeAimEnabled=true;
 ArmsIK::published.tick=GetTickCount64()-101;Check(ReadPose()==renderModels[0].v,"stale pose retains native");Fresh();MotionProbe::latest.controllers.focused=false;ArmsIK::Frame(true);Check(ReadPose()==renderModels[0].v,"focus loss invalidates publication");MotionProbe::latest.controllers.focused=true;Fresh();
 badGeneration=true;Check(ReadPose()==renderModels[0].v,"stale skeleton generation retains native");badGeneration=false;auto generation=Read<uint64_t>(Ptr(skeleton)+8);Put(skeleton,8,999);Check(ReadPose()==renderModels[0].v,"reused native skeleton address rejected");Put(skeleton,8,generation);
 MotionProbe::latest.gripValid[0]=false;Fresh();posed=ReadPose();Check(posed!=renderModels[0].v&&!memcmp(posed+52*12,renderModels[52].v,48),"left tracking loss preserves native left arm independently");MotionProbe::latest.gripValid[0]=true;
 Setup();Fresh();short cycle=11;memcpy(entries+10*0xd0+0xc6,&cycle,2);Check(ReadPose()==renderModels[0].v,"invalid parent cycle rejected");Setup();Fresh();skeleton[0x2d8]=2;Check(ReadPose()==renderModels[0].v,"native unavailable render bank rejected");skeleton[0x2d8]=1;
 Setup();Fresh();overrideSource=simulationModels[0].v;Check(ReadPose()==simulationModels[0].v,"simulation array cannot be presented as render source");overrideSource=nullptr;Setup();Fresh();throwResolve=true;Check(ReadPose()==renderModels[0].v&&ArmsIK::faulted&&!ArmsIK::enabled,"native owner-resolution fault disables IK and preserves original return");throwResolve=false;
 M scaled=root;for(unsigned c=0;c<3;++c)ArmIkMath::SetColumn(scaled,c,ArmIkMath::Column(scaled,c)*.9f);Check(ArmIkMath::Inverse(scaled,inv),"scaled root inverse");auto round=ArmIkMath::Compose(inv,scaled);for(unsigned i=0;i<12;++i)Near(round.v[i],ArmIkMath::Identity().v[i],.0003f);
 TlsFree(tls);VirtualFree(game,0,MEM_RELEASE);VirtualFree(eng,0,MEM_RELEASE);
 puts("PASS production CBS IK: real PE guards/trampoline; dynamic116-bone hierarchy, private CPU/DXRT pose, frozen stereo reads, native lengths and finger descendants, world/root/grip conversion, unchanged native banks/locals/shadow/weapon, OFF/foreign/context/menu/stale/focus/generation/parent/layout/fault fallbacks. No live game calls.");
}
