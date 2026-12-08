#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <mutex>
#include <cstring>
#include <vector>
#include "MinHook.h"
#include "XrScreen.h"
#include "WeaponTypes.h"
#include "WeaponGrip.h"
static FILE* logFile=stdout;static uintptr_t engine{};
template<class T>T Read(uintptr_t address){T value{};SIZE_T n{};ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&value,sizeof(value),&n);return value;}
struct SceneState{void* game{};unsigned token{},counter{};void* a{};void* b{};uintptr_t camera{};alignas(16) float inverse[12]{};bool valid{},tracked{},mapPanel{};float projection[16]{},frustum[12]{};alignas(16) float right[12]{};float rightProjection[16]{};TrackedEye eyes[2]{};};
static SceneState last;static SRWLOCK stateLock=SRWLOCK_INIT;
namespace NativeRifle {
struct State {uintptr_t player{},fpp{},weapon{},model{};unsigned simulation{};ULONGLONG tick{};float hand[12]{},native[12]{},position[3]{},direction[3]{},holder[12]{};bool valid{},holderApplied{},bound{};unsigned char handIndex{1};int holderIndex{},barrelIndex{-1};WeaponTypes::Kind kind{};float localBarrel[12]{};bool wholeModel{},rootApplied{},accessoryLeft{},aimUtility{};WeaponGrip::Layout grip;WeaponGrip::Grab grab;uintptr_t gripMesh{};WeaponGrip::Hold hold;};
inline State fixture;inline bool available=true;inline bool Current(State& out){out=fixture;return available;}
}
namespace TemporalPort {inline std::atomic<unsigned> renderEye{1};}
namespace ShadowPort {inline bool Constants(uint64_t,unsigned bytes,void* output){memset(output,0,bytes);return false;}}
namespace UiPort {using Observer=void(*)(void*,unsigned,void*,void*,const void*);inline std::atomic<Observer> materialObserver{};}
namespace WaterDrawPort {using Observer=void(*)(uintptr_t);inline std::atomic<Observer> drawObserver{};}
static uint64_t ShaderHash(const void*,unsigned){return 42;}
#include "RifleRenderProbe.h"
static void Check(bool ok,const char* why){if(!ok){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static unsigned setupCalls{},skinCalls{},flushCalls{};static bool expectScope{};
static uintptr_t fixtureMesh{};static unsigned char skinData[32],packet[24];
static int OriginalSetup(void* context,void* item){++setupCalls;Check(context&&item,"setup arguments");Check(bool(RifleRenderProbe::scope.context)==expectScope,"exact mesh draw scope");if(expectScope)RifleRenderProbe::Draw(0);return 73;}
static void OriginalFlush(void* renderer,void* p){++flushCalls;Check(renderer==reinterpret_cast<void*>(0x1234)&&p==packet,"flush arguments preserved");}
static void OriginalSkin(void* p){++skinCalls;Check(p==skinData,"skin input preserved");RifleRenderProbe::Flush(reinterpret_cast<void*>(0x1234),packet);}
static void Put(void* p,unsigned off,uintptr_t v){memcpy(static_cast<char*>(p)+off,&v,8);}
static void Signature(const char* path,unsigned rva,const char* bytes,unsigned size){
 auto file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(file!=INVALID_HANDLE_VALUE,"native PE opens");
 auto mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);Check(mapping,"mapping");auto data=static_cast<char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));Check(data,"map view");Check(!memcmp(data+rva,bytes,size),"native hook signature");
 void* code=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);memcpy(code,data+rva,64);void* trampoline{};
 Check(MH_CreateHook(code,reinterpret_cast<void*>(&OriginalSetup),&trampoline)==MH_OK,"MinHook actual prologue");Check(MH_EnableHook(code)==MH_OK&&MH_DisableHook(code)==MH_OK&&MH_RemoveHook(code)==MH_OK,"hook lifecycle");VirtualFree(code,0,MEM_RELEASE);UnmapViewOfFile(data);CloseHandle(mapping);CloseHandle(file);
}
int main(int argc,char** argv){
 Check(argc==2,"engine path");Check(MH_Initialize()==MH_OK,"hook init");
 Signature(argv[1],0x735370,"\x48\x8b\xc4\x53\x48\x81\xec\xc0\x00\x00\x00",11);
 Signature(argv[1],0x725ca0,"\x41\x55\x48\x83\xec\x70",6);
 Signature(argv[1],0x10e6330,"\x40\x53\x48\x83\xec\x40\x48\x8b\xda",9);MH_Uninitialize();
 using namespace RifleRenderProbe;setupOriginal=OriginalSetup;skinOriginal=OriginalSkin;flushOriginal=OriginalFlush;
 unsigned char model[0x430]{},context[0x2200]{},item[32]{};float palette[32][24]{};unsigned short indices[32]{};
 fixtureMesh=0x5678;Put(model,0x428,fixtureMesh);NativeRifle::fixture.model=reinterpret_cast<uintptr_t>(model);Put(item,0x10,fixtureMesh+0x30);Put(skinData,0,fixtureMesh);Put(skinData,0x10,reinterpret_cast<uintptr_t>(indices));Put(packet,0x10,reinterpret_cast<uintptr_t>(palette));unsigned n=2;memcpy(skinData+0x18,&n,4);palette[0][0]=1.25f;palette[1][23]=3.5f;
 Check(Setup(context,item)==73,"dormant forwarding");Check(draws.empty(),"no dormant capture");installed=true;Arm();expectScope=true;Check(Setup(context,item)==73,"active forwarding");Check(draws.size()==1&&scope.context==0,"bounded draw and scope restoration");
 Setup(context,item);Check(draws.size()==1,"rate limit");Skin(skinData);Check(skins.size()==1&&skins[0].palette[0][0]==1.25f&&skins[0].palette[1][23]==3.5f,"actual upload bytes captured before native flush");Check(scope.skin==0,"skin scope restored");
 auto copy=skins[0];skinTick=0;n=33;memcpy(skinData+0x18,&n,4);Skin(skinData);Check(skins.size()==1,"oversized palette rejected");Check(palette[0][0]==1.25f&&palette[1][23]==3.5f,"native palette untouched");
 expectScope=false;Put(item,0x10,fixtureMesh+0x40);Setup(context,item);Check(draws.size()==1,"unrelated mesh bypass");Put(item,0x10,fixtureMesh+0x30);NativeRifle::available=false;Setup(context,item);Check(draws.size()==1,"owner loss bypass");NativeRifle::available=true;
 deadline=0;Setup(context,item);Check(draws.size()==1,"expiry bypass");armed=false;UiPort::materialObserver=nullptr;WaterDrawPort::drawObserver=nullptr;
 Check(flushCalls==2&&skinCalls==2&&setupCalls==6,"all original calls forwarded once");
 printf("PASS rifle-only scope, native signatures/trampolines, forwarding, bounded upload/draw capture, expiry, ownership loss; drawBytes=%zu skinBytes=%zu sceneOffset=%zu rifleOffset=%zu paletteOffset=%zu\n",sizeof(DrawSample),sizeof(SkinSample),offsetof(DrawSample,scene),offsetof(DrawSample,rifle),offsetof(SkinSample,palette));
}
