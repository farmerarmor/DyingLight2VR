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
static void Check(bool value,const char* why){if(!value){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static unsigned vectorCalls{},transformCalls{};static const void* forwarded{};
static void* Vector(void*,void* output){++vectorCalls;float value[3]{.1f,.2f,-.9f};memcpy(output,value,sizeof(value));return output;}
static void Transform(void*,const void* matrix){++transformCalls;forwarded=matrix;}
static void Signature(const char* file,unsigned rva,const char* bytes,unsigned size){
 HANDLE f=CreateFileA(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);Check(f!=INVALID_HANDLE_VALUE,"open actual native module");
 HANDLE map=CreateFileMappingW(f,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);Check(map!=nullptr,"map native PE without execution");
 auto image=static_cast<const unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));Check(image!=nullptr,"map image");
 Check(memcmp(image+rva,bytes,size)==0,"exact production signature");
 auto code=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);Check(code!=nullptr,"allocate trampoline fixture");memcpy(code,image+rva,64);
 void* original{};Check(MH_CreateHook(code,reinterpret_cast<void*>(&Transform),&original)==MH_OK,"native prologue trampoline");
 Check(MH_EnableHook(code)==MH_OK&&MH_DisableHook(code)==MH_OK&&MH_RemoveHook(code)==MH_OK,"enable and remove isolated hook");
 VirtualFree(code,0,MEM_RELEASE);UnmapViewOfFile(image);CloseHandle(map);CloseHandle(f);
}
int main(int argc,char** argv){
 Check(argc==3,"supply game and engine module paths");Check(MH_Initialize()==MH_OK,"MinHook initialization");
 Signature(argv[1],0xf9f9f0,"\x40\x53\x48\x83\xec\x20\x48\x81\xc1\xf0\x09\x00\x00\x48\x8b\xda",16);
 Signature(argv[1],0xf9fba0,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x30\x48",16);
 Signature(argv[2],0x6c9840,"\x48\x8b\x49\x08\xe9\x57\xff\xff\xff",9);MH_Uninitialize();
 using namespace MotionProbe;directionOriginal=positionOriginal=Vector;transformOriginal=::Transform;gameModule=0x10000000;
 alignas(16) unsigned char player[0x1c0]{};uintptr_t type=gameModule+0x2479b40;memcpy(player,&type,sizeof(type));float out[3]{};
 Check(Direction(player+0x1b0,out)==out&&Position(player+0x1b0,out)==out&&vectorCalls==2,"native getter forwarding");
 Check(out[0]==.1f&&out[1]==.2f&&out[2]==-.9f&&count==0,"unarmed output unchanged");
 latest.player=reinterpret_cast<uintptr_t>(player);latest.tick=GetTickCount64();
 Arm();Direction(player+0x1b0,out);Check(count==1&&kindCounts[0]==1,"exact player captured");
 type=0;memcpy(player,&type,sizeof(type));Direction(player+0x1b0,out);Check(count==1,"unknown player type ignored");
 alignas(16) unsigned char weapon[0x20]{};type=gameModule+0x273f3a0;memcpy(weapon,&type,sizeof(type));
 alignas(16) float matrix[12]{1,0,0,1,0,1,0,2,0,0,1,3};float saved[12];memcpy(saved,matrix,sizeof(saved));
 latest.weapon=reinterpret_cast<uintptr_t>(weapon);
 MotionProbe::Transform(weapon+0x10,matrix);Check(transformCalls==1&&forwarded==matrix&&memcmp(saved,matrix,sizeof(saved))==0,"native weapon matrix forwarded unchanged");Check(kindCounts[2]==1,"exact weapon captured");
 for(unsigned i=0;i<200;++i)Capture(1,latest.player,i,out,3);Check(kindCounts[1]==32&&count<=128,"capture bounded per kind");
 // An unequipped world weapon cannot exhaust the capture.
 latest.weapon=0;auto captured=count;MotionProbe::Transform(weapon+0x10,matrix);Check(count==captured,"world weapon excluded");
 latest.tick=GetTickCount64()-101;Capture(3,latest.player,0,matrix,12);Check(count==captured,"stale previous frame rejected");
 latest.tick=GetTickCount64();Capture(3,latest.player,0,matrix,12);Check(count==captured+1,"recent complete frame retained across updates");
 Capture(3,latest.player,0,matrix,12);Check(count==captured+1,"per caller time spacing");
 // Resolve the local player through exact camera owner, then reciprocal FPP link.
 alignas(16) unsigned char level[0x13c0]{},native[0x340]{},wrapper[0x50]{},fpp[0x900]{},localPlayer[0x440]{};
 auto put=[](unsigned char* p,unsigned off,uintptr_t value){memcpy(p+off,&value,8);};
 put(level,0x1390,reinterpret_cast<uintptr_t>(native));put(native,0,engine+0x1a472b8);put(native,0x328,reinterpret_cast<uintptr_t>(wrapper));
 put(wrapper,0,gameModule+0x28864e0);put(wrapper,0x40,reinterpret_cast<uintptr_t>(fpp+0x5b0));
 put(fpp,0,gameModule+0x247b848);put(fpp,0x5b0,gameModule+0x247c3b0);put(fpp,0x40,reinterpret_cast<uintptr_t>(localPlayer));
 put(localPlayer,0,gameModule+0x2479b40);put(localPlayer,0x420,reinterpret_cast<uintptr_t>(fpp));put(fpp,0x888,reinterpret_cast<uintptr_t>(weapon));
 Frame identified;Identify(identified,reinterpret_cast<uintptr_t>(level+0x13b0));Check(identified.player==reinterpret_cast<uintptr_t>(localPlayer)&&identified.weapon==reinterpret_cast<uintptr_t>(weapon),"exact local player and held rifle resolution");
 alignas(16) unsigned char bow[0x20]{};put(bow,0,gameModule+0x273c2b8);put(fpp,0x890,reinterpret_cast<uintptr_t>(bow));identified={};Identify(identified,reinterpret_cast<uintptr_t>(level+0x13b0));Check(identified.weapon==reinterpret_cast<uintptr_t>(weapon),"right weapon retains priority over offhand");put(fpp,0x888,0);identified={};Identify(identified,reinterpret_cast<uintptr_t>(level+0x13b0));Check(identified.weapon==reinterpret_cast<uintptr_t>(bow)&&Equipped(identified.fpp,identified.weapon),"left slot bow resolves with reciprocal ownership");put(fpp,0x890,0);Check(!Equipped(identified.fpp,identified.weapon),"offhand holster immediately loses ownership");
 put(localPlayer,0x420,0);identified={};Identify(identified,reinterpret_cast<uintptr_t>(level+0x13b0));Check(!identified.player&&!identified.weapon,"broken owner relation rejected");
 deadline=0;auto old=count;Direction(player+0x1b0,out);Check(count==old,"deadline stops capture");armed=false;
 // Wrist fit rotation never rotates weapons; fitted position is their grip anchor.
 put(localPlayer,0x420,reinterpret_cast<uintptr_t>(fpp));put(fpp,0x888,reinterpret_cast<uintptr_t>(weapon));
 ControllerFrame controllers;controllers.focused=true;controllers.sequence=100;TrackingOrigin origin;origin.valid=true;
 for(unsigned h=0;h<2;++h){auto& p=controllers.grip[h];p.active=p.valid=true;p.flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;p.pose.orientation.w=1;p.pose.position={float(h)*.3f,-.2f,-.4f};controllers.aim[h]=p;controllers.aim[h].pose.position.z-=.05f;}
 const auto originalControllers=controllers;ModOptions::Defaults(false);Publish(controllers,origin,matrix,12,true,reinterpret_cast<uintptr_t>(level+0x13b0));const auto unmodified=latest;
 ModOptions::Set(ModOptions::Key::RightX,5);ModOptions::Set(ModOptions::Key::RightYaw,90);Publish(controllers,origin,matrix,12,true,reinterpret_cast<uintptr_t>(level+0x13b0));
 Check(latest.rawGripValid[1]&&latest.gripValid[1]&&latest.handValid[1]&&!memcmp(&latest.controllers,&originalControllers,sizeof(controllers)),"hand publisher never mutates raw XR controller frame");
 for(unsigned h=0;h<2;++h)for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c){Check(latest.world[h][r*4+c]==unmodified.world[h][r*4+c],"weapon aim rotation remains exact under wrist fit");Check(latest.gripWorld[h][r*4+c]==unmodified.gripWorld[h][r*4+c],"physical grip rotation remains exact under wrist fit");}
 Check(!memcmp(latest.rawGripWorld,unmodified.rawGripWorld,sizeof(latest.rawGripWorld)),"raw velocity basis unchanged by fitted position");
 ArmIkMath::M raw,calibrated;memcpy(raw.v,latest.rawGripWorld[1],48);memcpy(calibrated.v,latest.handWorld[1],48);const auto expected=ArmIkMath::Compose(raw,ModCalibration::Pose({5,0,0,0,90,0}));for(unsigned i=0;i<12;++i)Check(fabsf(expected.v[i]-calibrated.v[i])<.0001f,"visible hand follows its independent fitted pose");for(unsigned a=0;a<3;++a){Check(fabsf(latest.world[1][a*4+3]-expected.v[a*4+3])<.0001f,"aim origin uses fitted palm anchor even with distinct XR aim/grip origins");Check(latest.gripWorld[1][a*4+3]==latest.world[1][a*4+3],"weapon, grip and accessory share one fitted position");}
 const auto anchored=latest;ModOptions::Set(ModOptions::Key::RightPitch,-23);ModOptions::Set(ModOptions::Key::RightYaw,-171);ModOptions::Set(ModOptions::Key::RightRoll,90);Publish(controllers,origin,matrix,12,true,reinterpret_cast<uintptr_t>(level+0x13b0));Check(!memcmp(latest.world,anchored.world,sizeof(latest.world))&&!memcmp(latest.gripWorld,anchored.gripWorld,sizeof(latest.gripWorld)),"changing only wrist angles leaves complete physical weapon poses byte-identical");
 // The reported repro starts unarmed. During guided hold/reposition only the
 // virtual hand freezes; physical weapon/aim poses keep following tracking.
 put(fpp,0x888,0);controllers.buttons.hand[1].active=true;nativeAimEnabled=true;ModCalibration::Request(2);
 auto publish=[&](){++controllers.sequence;Publish(controllers,origin,matrix,12,true,reinterpret_cast<uintptr_t>(level+0x13b0));};publish();Check(!latest.weapon&&latest.player,"unarmed hand calibration retains valid local owner");controllers.buttons.hand[1].primary=true;publish();const auto frozen=latest;
 controllers.grip[1].pose.position.x+=.1f;controllers.aim[1].pose.position.x+=.1f;publish();Check(!memcmp(latest.handWorld[1],frozen.handWorld[1],48),"only virtual hand freezes during unarmed guided fit");Check(fabsf(latest.world[1][3]-frozen.world[1][3]-.1f)<.0001f&&fabsf(latest.gripWorld[1][3]-frozen.gripWorld[1][3]-.1f)<.0001f,"tracking and aim remain live while hand is frozen");ModCalibration::Cancel("fixture complete");controllers.buttons.hand[1].primary=false;ModCalibration::ObserveNeutral(controllers.buttons);nativeAimEnabled=false;
 ModOptions::Defaults(false);publish();Check(!memcmp(latest.rawGripWorld,latest.gripWorld,sizeof(latest.gripWorld))&&!memcmp(latest.handWorld,latest.gripWorld,sizeof(latest.handWorld)),"zero hand offsets preserve exact raw pose bytes");
 puts("PASS stage85 actual publisher: one fitted grip position for weapon/accessory and hand, independent exact tracked rotations, raw physics retained, distinct aim/grip origins corrected, live physical anchor during guided hand freeze");
 Invalidate();Check(!latest.valid[0]&&!latest.valid[1],"scene suspension clears world controller pose");
 puts("PASS three actual native signatures and MinHook trampolines; diagnostic forwarding, classification, bounds and invalidation; no aim or weapon mutation");
}
