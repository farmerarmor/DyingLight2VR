#include <windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include "MinHook.h"
static FILE* logFile=stdout;
static std::atomic<bool> stereoEnabled{true},vrRequested{true};
template<class T>T Read(uintptr_t p){T v{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),&v,sizeof(v),&n);return v;}
namespace MotionProbe {inline uintptr_t gameModule=0x100000000ull;inline bool LocalPlayer(uintptr_t p){return p&&Read<uintptr_t>(p)==gameModule+0x2479b40;}}
namespace MapPanel {inline std::atomic<unsigned> visible{};}
#include "FirstPersonProjection.h"
static void Check(bool ok,const char* why){if(!ok){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Put(void* p,unsigned offset,uintptr_t value){memcpy(static_cast<char*>(p)+offset,&value,8);}
struct Value {unsigned type=1;float value=.8f;unsigned tail[2]{0x12345678,0x87654321};};
static unsigned calls{};static bool succeeds=true;static void* lastView{};static unsigned lastProperty{};
static bool Native(void* view,unsigned property,void*){++calls;lastView=view;lastProperty=property;return succeeds;}
static void Near(double a,double b,double tolerance=1e-5){Check(std::abs(a-b)<tolerance,"numeric geometry reference");}
// Independent reference to the captured VS: view transform, eye-space XY scale,
// then inverse view. A rigid stationary gun must reconstruct to its world pose.
struct Vec {double x,y,z;};
static Vec Apparent(Vec world,Vec eye,double yaw,double pitch,double scale){
 const double cy=cos(yaw),sy=sin(yaw),cp=cos(pitch),sp=sin(pitch);
 const double basis[3][3]{{cy,sy*sp,sy*cp},{0,cp,-sp},{-sy,cy*sp,cy*cp}};
 const double delta[3]{world.x-eye.x,world.y-eye.y,world.z-eye.z};double local[3]{},out[3]{eye.x,eye.y,eye.z};
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)local[a]+=basis[b][a]*delta[b];local[0]*=scale;local[1]*=scale;
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)out[a]+=basis[a][b]*local[b];return {out[0],out[1],out[2]};
}
static double Length(Vec a,Vec b){return sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));}
int main(int argc,char** argv){
 Check(argc==2,"game PE path required");auto file=CreateFileA(argv[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"native PE opens");
 auto mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);Check(mapping,"PE mapping");auto pe=static_cast<unsigned char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));Check(pe,"PE view");
 using namespace FirstPersonProjection;
 Check(!memcmp(pe+functionRva,signature,sizeof(signature)),"actual property getter prologue");Check(!memcmp(pe+branchRva,branchSignature,sizeof(branchSignature)),"actual float result layout and AntiFovScale field");Check(Read<unsigned>(reinterpret_cast<uintptr_t>(pe)+tableRva+antiFovProperty*4)==branchRva,"property55 jump-table branch");
 auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(pe);auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(pe+dos->e_lfanew);const auto imageBase=nt->OptionalHeader.ImageBase;
 Check(Read<uintptr_t>(reinterpret_cast<uintptr_t>(pe)+0x247c3b0+0x70)==imageBase+functionRva,"actual FPP virtual method identity");
 Check(MH_Initialize()==MH_OK,"MinHook init");void* code=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);memcpy(code,pe+functionRva,64);void* trampoline{};
 Check(MH_CreateHook(code,reinterpret_cast<void*>(&Property),&trampoline)==MH_OK,"native prologue trampoline");Check(MH_EnableHook(code)==MH_OK&&MH_DisableHook(code)==MH_OK&&MH_RemoveHook(code)==MH_OK,"isolated hook lifecycle");MH_Uninitialize();VirtualFree(code,0,MEM_RELEASE);UnmapViewOfFile(pe);CloseHandle(mapping);CloseHandle(file);
 alignas(16) unsigned char fpp[0x600]{},player[0x430]{};auto game=MotionProbe::gameModule;void* view=fpp+0x5b0;Put(fpp,0,game+0x247b848);Put(fpp,0x5b0,game+0x247c3b0);Put(fpp,0x40,reinterpret_cast<uintptr_t>(player));Put(player,0,game+0x2479b40);Put(player,0x420,reinterpret_cast<uintptr_t>(fpp));original=Native;
 Value value;Check(Property(view,antiFovProperty,&value)&&value.value==1,"local FPP scale neutralized");Check(value.type==1&&value.tail[0]==0x12345678&&value.tail[1]==0x87654321,"variant type and unrelated values preserved");Check(calls==1&&lastView==view&&lastProperty==antiFovProperty,"original called once with exact arguments");
 auto unchanged=[&](unsigned property=antiFovProperty){Value v;Check(Property(view,property,&v)==succeeds,"native success preserved");Check(v.value==.8f,"native scalar preserved outside scope");};
 unchanged(antiFovProperty+1);enabled=false;unchanged();enabled=true;stereoEnabled=false;unchanged();stereoEnabled=true;vrRequested=false;unchanged();vrRequested=true;MapPanel::visible=4;unchanged();MapPanel::visible=0;
 Put(player,0x420,0);unchanged();Put(player,0x420,reinterpret_cast<uintptr_t>(fpp));Put(player,0,game+1);unchanged();Put(player,0,game+0x2479b40);Put(fpp,0,game+2);unchanged();Put(fpp,0,game+0x247b848);Put(fpp,0x5b0,game+3);unchanged();Put(fpp,0x5b0,game+0x247c3b0);
 succeeds=false;unchanged();succeeds=true;value={};value.type=2;Property(view,antiFovProperty,&value);Check(value.value==.8f,"non-float output untouched");value={};value.value=NAN;Property(view,antiFovProperty,&value);Check(std::isnan(value.value),"malformed float untouched");Check(Property(view,antiFovProperty,nullptr),"null output forwarded");
 value={};Property(view,antiFovProperty,&value);Vec a{.2,.1,-1.4},b{.3,.1,-.7};const auto distance=Length(a,b);double wrongLength=0,wrongMotion=0;
 for(double yaw:{-.8,0.,.65})for(double pitch:{-.4,.0,.5})for(double x:{-.12,.04}){
  Vec eye{x,.08,-.05};auto p=Apparent(a,eye,yaw,pitch,value.value),q=Apparent(b,eye,yaw,pitch,value.value);Near(Length(p,a),0);Near(Length(q,b),0);Near(Length(p,q),distance);
  auto badA=Apparent(a,eye,yaw,pitch,.8),badB=Apparent(b,eye,yaw,pitch,.8);wrongMotion=fmax(wrongMotion,Length(badA,a));wrongLength=fmax(wrongLength,fabs(Length(badA,badB)-distance));
 }
 Check(wrongMotion>.1&&wrongLength>.01,"captured native XY scale reproduces apparent motion and stretching");
 puts("PASS current PE getter/vtable/property branch, variant ABI, exact forwarding and owner/VR/menu/toggle guards; independent shader geometry preserves stationary position and length across head rotation/translation");
}
