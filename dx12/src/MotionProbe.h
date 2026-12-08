#pragma once
#include "ControllerAim.h"
#include "WeaponTypes.h"
#include "ModCalibration.h"
#include "WeaponCalibration.h"
#include <mutex>

// Bounded read-only evidence collection. These hooks NEVER replace native aim,
// firing, or weapon matrices. F4 records caller identities to locate the common
// upstream consumer before enabling motion aiming.
namespace MotionProbe {
inline uintptr_t gameModule{};
inline std::atomic<bool> installed{},armed{};
inline std::atomic<ULONGLONG> deadline{};
inline std::mutex mutex;
struct Frame {ControllerFrame controllers;float base[12]{},world[2][12]{};unsigned simulation{};bool valid[2]{};uintptr_t player{},fpp{},weapon{};ULONGLONG tick{};float gripWorld[2][12]{};bool gripValid[2]{};float rawGripWorld[2][12]{};bool rawGripValid[2]{};float handWorld[2][12]{};bool handValid[2]{};};
inline Frame latest;
struct Sample {unsigned kind{},simulation{};uintptr_t object{},caller{};float values[12]{};Frame frame;void* stack[6]{};USHORT depth{};ULONGLONG tick{};};
inline Sample samples[128];inline unsigned count{},kindCounts[4]{};
using VectorFn=void*(*)(void*,void*);using TransformFn=void(*)(void*,const void*);
inline VectorFn directionOriginal,positionOriginal;inline TransformFn transformOriginal;
using TransformAdapter=void(*)(void*,const void*);
using PositionAdapter=bool(*)(uintptr_t,uintptr_t,void*);
inline std::atomic<TransformAdapter> transformAdapter{};
inline std::atomic<PositionAdapter> positionAdapter{};
inline std::atomic<PositionAdapter> directionAdapter{};
inline std::atomic<bool> nativeAimEnabled{};
inline std::atomic<uintptr_t> localWeapon{};
inline void Invalidate(){ModCalibration::Cancel("Calibration cancelled: tracking or gameplay changed.");WeaponCalibration::Cancel("Weapon calibration cancelled: tracking or gameplay changed.");localWeapon=0;std::lock_guard guard(mutex);latest={};}
inline bool LocalPlayer(uintptr_t p){return p&&Read<uintptr_t>(p)==gameModule+0x2479b40;}
inline bool WeaponType(uintptr_t p){return p&&WeaponTypes::Classify(Read<uintptr_t>(p),gameModule)!=WeaponTypes::Kind::None;}
inline uintptr_t SecondaryMelee(uintptr_t fpp){
 const auto main=Read<uintptr_t>(fpp+0x888);
 if(Read<uintptr_t>(main)!=gameModule+0x273b388||Read<uintptr_t>(main+0x128)!=fpp+0x5b8||Read<uintptr_t>(fpp+0x5b8)!=gameModule+0x247c438)return 0;
 const auto child=Read<uintptr_t>(main+0x640);
 return child&&child!=main&&Read<uintptr_t>(child)==gameModule+0x273b388&&Read<uintptr_t>(child+0x128)==fpp+0x5b8&&!Read<uintptr_t>(child+0x640)?child:0;
}
inline bool Equipped(uintptr_t fpp,uintptr_t weapon){return weapon&&WeaponType(weapon)&&(Read<uintptr_t>(fpp+0x888)==weapon||Read<uintptr_t>(fpp+0x890)==weapon||SecondaryMelee(fpp)==weapon);}
inline void Identify(Frame& f,uintptr_t camera){
 if(!camera)return;
 auto native=Read<uintptr_t>(camera-0x13b0+0x1390);
 if(Read<uintptr_t>(native)!=engine+0x1a472b8)return;
 auto wrapper=Read<uintptr_t>(native+0x328);
 if(Read<uintptr_t>(wrapper)!=gameModule+0x28864e0)return;
 auto owner=Read<uintptr_t>(wrapper+0x40);
 if(Read<uintptr_t>(owner)!=gameModule+0x247c3b0)return;
 auto fpp=owner-0x5b0;
 if(Read<uintptr_t>(fpp)!=gameModule+0x247b848)return;
 auto player=Read<uintptr_t>(fpp+0x40);
 if(!LocalPlayer(player)||Read<uintptr_t>(player+0x420)!=fpp)return;
 f.player=player;f.fpp=fpp;
 auto weapon=Read<uintptr_t>(fpp+0x888);if(WeaponType(weapon))f.weapon=weapon;
 else {weapon=Read<uintptr_t>(fpp+0x890);if(Read<uintptr_t>(weapon)==gameModule+0x273c2b8)f.weapon=weapon;}
}
inline void Capture(unsigned,uintptr_t,uintptr_t,const void*,unsigned);
inline void Publish(const ControllerFrame& controllers,const TrackingOrigin& origin,const float* base,unsigned simulation,bool gameplay,uintptr_t camera=0){
 Frame f;f.controllers=controllers;f.simulation=simulation;f.tick=GetTickCount64();memcpy(f.base,base,sizeof(f.base));
 if(gameplay){Identify(f,camera);if(controllers.focused)for(unsigned h=0;h<2;++h){f.valid[h]=ControllerWorldPose(controllers.aim[h],origin,base,f.world[h]);f.gripValid[h]=ControllerWorldPose(controllers.grip[h],origin,base,f.gripWorld[h]);}}
 for(unsigned h=0;h<2;++h){memcpy(f.rawGripWorld[h],f.gripWorld[h],48);f.rawGripValid[h]=f.gripValid[h];}
 WeaponCalibration::Observe(gameplay&&controllers.focused&&nativeAimEnabled,f.player,f.weapon,f.gripValid,controllers.buttons);
 // Fit rotation belongs to anatomical IK; tracked aim still rotates weapons.
 // Position has one common palm/grip anchor, including when XR aim and grip
 // action spaces have distinct origins. Raw poses remain available to physics.
 ArmIkMath::M grips[2],aims[2],liveGrips[2];bool valid[2]{};for(unsigned h=0;h<2;++h){memcpy(grips[h].v,f.gripWorld[h],48);memcpy(aims[h].v,f.valid[h]?f.world[h]:f.gripWorld[h],48);valid[h]=f.gripValid[h];}
 ModCalibration::Frame(gameplay&&controllers.focused&&nativeAimEnabled,f.player,f.weapon,controllers.sequence,controllers.buttons,grips,aims,valid,liveGrips);
 for(unsigned h=0;h<2;++h)if(valid[h]){memcpy(f.handWorld[h],grips[h].v,48);f.handValid[h]=true;
  for(unsigned a=0;a<3;++a){f.gripWorld[h][a*4+3]=liveGrips[h].v[a*4+3];if(f.valid[h])f.world[h][a*4+3]=liveGrips[h].v[a*4+3];}
 }
 {std::lock_guard guard(mutex);latest=f;}localWeapon=f.weapon;
 Capture(3,f.player,0,base,12);
}
inline bool Capturing(){return armed.load(std::memory_order_relaxed)&&GetTickCount64()<deadline.load(std::memory_order_relaxed);}
inline void Capture(unsigned kind,uintptr_t object,uintptr_t caller,const void* values,unsigned n){
 if(!Capturing())return;
 std::lock_guard guard(mutex);if(!armed||kind>=4||count>=128||kindCounts[kind]>=32)return;
 // Retain the last complete frame across simulation updates, with explicit age.
 auto now=GetTickCount64();if(!latest.tick||now-latest.tick>100||!latest.player)return;
 if(kind<2&&object!=latest.player)return;
 if(kind==2&&object!=latest.weapon)return;
 // One sample per caller per 250ms. New callers (e.g. firing) get immediate slots.
 for(unsigned i=count;i>0;--i){const auto& old=samples[i-1];if(old.kind==kind&&old.caller==caller&&old.object==object){if(now-old.tick<250)return;break;}}
 Sample sample;sample.kind=kind;sample.object=object;sample.caller=caller;sample.frame=latest;sample.tick=now;
 auto game=Read<uintptr_t>(engine+0x292d720);sample.simulation=game?Read<unsigned>(game+0x110):0;
 SIZE_T bytes{};if(!ReadProcessMemory(GetCurrentProcess(),values,sample.values,n*sizeof(float),&bytes)||bytes!=n*sizeof(float))return;
 for(unsigned i=0;i<n;++i)if(!std::isfinite(sample.values[i]))return;
 sample.depth=CaptureStackBackTrace(1,6,sample.stack,nullptr);
 samples[count++]=sample;++kindCounts[kind];
}
inline void* Direction(void* actor,void* output){
 auto result=directionOriginal(actor,output);
 if(auto adapter=directionAdapter.load())adapter(reinterpret_cast<uintptr_t>(actor)-0x1b0,reinterpret_cast<uintptr_t>(_ReturnAddress()),output);
 if(Capturing()&&LocalPlayer(reinterpret_cast<uintptr_t>(actor)-0x1b0))
  Capture(0,reinterpret_cast<uintptr_t>(actor)-0x1b0,reinterpret_cast<uintptr_t>(_ReturnAddress()),output,3);
 return result;
}
inline void* Position(void* actor,void* output){
 auto result=positionOriginal(actor,output);
 if(auto adapter=positionAdapter.load())adapter(reinterpret_cast<uintptr_t>(actor)-0x1b0,reinterpret_cast<uintptr_t>(_ReturnAddress()),output);
 if(Capturing()&&LocalPlayer(reinterpret_cast<uintptr_t>(actor)-0x1b0))
  Capture(1,reinterpret_cast<uintptr_t>(actor)-0x1b0,reinterpret_cast<uintptr_t>(_ReturnAddress()),output,3);
 return result;
}
inline void Transform(void* control,const void* matrix){
 if(Capturing()){
  auto object=reinterpret_cast<uintptr_t>(control)-0x10;auto type=Read<uintptr_t>(object);
  if(WeaponType(object))
   Capture(2,object,reinterpret_cast<uintptr_t>(_ReturnAddress()),matrix,12);
 }
 if(auto adapter=transformAdapter.load())adapter(control,matrix);else transformOriginal(control,matrix);
}
inline void Arm(){std::lock_guard guard(mutex);count=0;for(auto& n:kindCounts)n=0;deadline=GetTickCount64()+8000;armed=true;fprintf(logFile,"Motion capture armed for 8 seconds; nativeAimEnabled=%u\n",nativeAimEnabled.load());fflush(logFile);}
inline void Drain(){
 if(!armed||GetTickCount64()<deadline)return;
 std::lock_guard guard(mutex);armed=false;
 fprintf(logFile,"Motion capture count=%u direction=%u position=%u weaponMatrix=%u frames=%u game=%p engine=%p\n",count,kindCounts[0],kindCounts[1],kindCounts[2],kindCounts[3],reinterpret_cast<void*>(gameModule),reinterpret_cast<void*>(engine));
 for(unsigned i=0;i<count;++i){auto& s=samples[i];auto& f=s.frame;
  fprintf(logFile,"Motion sample kind=%u sim=%u frameSim=%u object=%p caller=%p gameRva=%llx xrSequence=%llu xrTime=%lld focus=%u valid=%u/%u ageMs=%llu player=%p weapon=%p native=",s.kind,s.simulation,f.simulation,reinterpret_cast<void*>(s.object),reinterpret_cast<void*>(s.caller),s.caller-gameModule,f.controllers.sequence,f.controllers.time,f.controllers.focused,f.valid[0],f.valid[1],s.tick-f.tick,reinterpret_cast<void*>(f.player),reinterpret_cast<void*>(f.weapon));
  for(unsigned j=0;j<(s.kind>=2?12u:3u);++j)fprintf(logFile," %.6f",s.values[j]);
  fprintf(logFile," base=");for(float v:f.base)fprintf(logFile," %.6f",v);
  for(unsigned h=0;h<2;++h){fprintf(logFile," hand%u=",h);for(float v:f.world[h])fprintf(logFile," %.6f",v);}
  fprintf(logFile," stack=");for(unsigned j=0;j<s.depth;++j)fprintf(logFile," %p",s.stack[j]);fputc('\n',logFile);
 }
 fflush(logFile);
}
inline void Report(){auto s=screen.ControllerStatus();const auto& f=s.frame;
 fprintf(logFile,"Controllers initialized=%u profiles=%u focused=%u aim=%u/%u grip=%u/%u sequence=%llu time=%lld result=%d failures=%llu nativeProbe=%u nativeAim=%u\n",s.initialized,s.profiles,f.focused,f.aim[0].valid,f.aim[1].valid,f.grip[0].valid,f.grip[1].valid,f.sequence,f.time,s.result,s.failures,installed.load(),nativeAimEnabled.load());
}
inline void Install(){
 gameModule=reinterpret_cast<uintptr_t>(GetModuleHandleW(L"gamedll_ph_x64_rwdi.dll"));if(!gameModule)return;
 struct Hook {uintptr_t address;const char* bytes;unsigned size;void* detour;void** original;};
 Hook hooks[]={
  {gameModule+0xf9f9f0,"\x40\x53\x48\x83\xec\x20\x48\x81\xc1\xf0\x09\x00\x00\x48\x8b\xda",16,reinterpret_cast<void*>(&Direction),reinterpret_cast<void**>(&directionOriginal)},
  {gameModule+0xf9fba0,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x30\x48",16,reinterpret_cast<void*>(&Position),reinterpret_cast<void**>(&positionOriginal)},
  {engine+0x6c9840,"\x48\x8b\x49\x08\xe9\x57\xff\xff\xff",9,reinterpret_cast<void*>(&Transform),reinterpret_cast<void**>(&transformOriginal)}};
 for(auto& h:hooks)if(memcmp(reinterpret_cast<const void*>(h.address),h.bytes,h.size)){fprintf(logFile,"Motion probe signature rejected at %p; stereo unaffected\n",reinterpret_cast<void*>(h.address));return;}
 unsigned created=0;
 for(auto& h:hooks){if(MH_CreateHook(reinterpret_cast<void*>(h.address),h.detour,h.original)!=MH_OK){for(unsigned i=0;i<created;++i)MH_RemoveHook(reinterpret_cast<void*>(hooks[i].address));fprintf(logFile,"Motion probe creation rejected; stereo unaffected\n");return;}++created;}
 for(auto& h:hooks)if(MH_EnableHook(reinterpret_cast<void*>(h.address))!=MH_OK){
  for(auto& cleanup:hooks){MH_DisableHook(reinterpret_cast<void*>(cleanup.address));MH_RemoveHook(reinterpret_cast<void*>(cleanup.address));}
  fprintf(logFile,"Motion probe enable rejected; stereo unaffected\n");return;
 }
 installed=true;
}
}
