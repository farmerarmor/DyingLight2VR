#pragma once

// Observation of native attack lifecycle and source pose consumers. The shared
// position detour also dispatches the separately approved melee-pilot adapter;
// the recorder itself never modifies poses or damage.
namespace MeleeProbe {
inline bool installed{};
inline std::atomic<bool> armed{};
inline std::atomic<ULONGLONG> deadline{};
inline std::atomic<uintptr_t> player{},weapon{},left{},fppModel{},skeleton{},controller{};
inline std::mutex mutex;
using UpdateFn=void(*)(void*,float);inline UpdateFn updateOriginal{};
using UpdateObserver=void(*)(uintptr_t,float);inline std::atomic<UpdateObserver> updateObserver{};
using StartFn=void(*)(void*,int);inline StartFn startOriginal{};
using WorldPosFn=void*(*)(void*,void*,int);inline WorldPosFn worldPosOriginal{},worldSkeletonOriginal{};
using ModelFn=const float*(*)(void*,int);inline ModelFn modelOriginal{};
using PositionAdapter=bool(*)(uintptr_t,uintptr_t,int,void*);inline std::atomic<PositionAdapter> positionAdapter{};
struct Sample {ULONGLONG tick{};unsigned kind{};int index{},attack{},queued{};uintptr_t object{},caller{};float values[12]{},grips[2][12]{};void* stack[6]{};USHORT depth{};};
inline Sample samples[192];inline unsigned count{},counts[4]{};
inline bool Active(){return armed.load(std::memory_order_relaxed)&&GetTickCount64()<deadline.load(std::memory_order_relaxed);}
inline bool Owner(uintptr_t controller){return Read<uintptr_t>(controller)==MotionProbe::gameModule+0x2932978&&Read<uintptr_t>(controller+8)==player.load(std::memory_order_relaxed);}
inline void Capture(unsigned kind,uintptr_t object,uintptr_t caller,int index,const void* data,unsigned floats,int attack=-1,int queued=-1){
 if(!Active())return;
 if(kind&&Read<int>(controller.load()+0x140)==-1&&Read<int>(controller.load()+0x150)==-1)return;
 if(kind>=2&&index!=0&&index!=16&&index!=36&&index!=52&&index!=72)return;
 MotionProbe::Frame f;{std::lock_guard guard(MotionProbe::mutex);f=MotionProbe::latest;}
 if(!f.tick||GetTickCount64()-f.tick>100||!f.controllers.focused||!NativeRifle::Owner(f)||WeaponTypes::Classify(Read<uintptr_t>(f.weapon),MotionProbe::gameModule)!=WeaponTypes::Kind::Melee||f.player!=player.load()||f.weapon!=weapon.load())return;
 std::lock_guard guard(mutex);const auto now=GetTickCount64();if(!Active()||count>=192||kind>=4||counts[kind]>=48)return;
 unsigned matches=0;for(unsigned i=count;i>0;--i){const auto& old=samples[i-1];if(old.kind==kind&&old.caller==caller&&old.index==index&&old.object==object){if(now-old.tick<200)return;++matches;}}
 if(matches>=4)return;
 Sample s;s.tick=now;s.kind=kind;s.object=object;s.caller=caller;s.index=index;s.attack=attack;s.queued=queued;
 if(data&&!NativeRifle::Copy(data,s.values,floats*sizeof(float)))return;
 memcpy(s.grips,f.gripWorld,sizeof(s.grips));s.depth=CaptureStackBackTrace(1,6,s.stack,nullptr);samples[count++]=s;++counts[kind];
}
inline void Update(void* controller,float dt){
 const auto c=reinterpret_cast<uintptr_t>(controller);const bool record=Active()&&Owner(c);
 if(record)Capture(0,c,reinterpret_cast<uintptr_t>(_ReturnAddress()),0,&dt,1,Read<int>(c+0x140),Read<int>(c+0x150));
 updateOriginal(controller,dt);
 if(auto observer=updateObserver.load(std::memory_order_relaxed))observer(c,dt);
}
inline void Start(void* controller,int index){
 const auto c=reinterpret_cast<uintptr_t>(controller);
 if(Active()&&Owner(c))Capture(0,c,reinterpret_cast<uintptr_t>(_ReturnAddress()),index+100,nullptr,0,Read<int>(c+0x140),Read<int>(c+0x150));
 startOriginal(controller,index);
}
inline void* WorldPos(void* object,void* output,int index){
 const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=worldPosOriginal(object,output,index);
 if(Active()){
  const auto p=reinterpret_cast<uintptr_t>(object);const auto model=Read<uintptr_t>(p+8);
  if(p==weapon.load()||p==left.load()||model&&model==fppModel.load())Capture(1,p,caller,index,output,3);
 }
 if(auto adapter=positionAdapter.load(std::memory_order_relaxed))adapter(reinterpret_cast<uintptr_t>(object),caller,index,output);
 return result;
}
inline void* SkeletonWorld(void* object,void* output,int index){
 const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=worldSkeletonOriginal(object,output,index);
 if(Active()&&reinterpret_cast<uintptr_t>(object)==skeleton.load())Capture(2,reinterpret_cast<uintptr_t>(object),caller,index,output,12);
 return result;
}
inline const float* SkeletonModel(void* object,int index){
 const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=modelOriginal(object,index);
 if(Active()&&reinterpret_cast<uintptr_t>(object)==skeleton.load())Capture(3,reinterpret_cast<uintptr_t>(object),caller,index,result,12);
 return result;
}
inline void Arm(){
 if(!installed)return;NativeRifle::State s;if(!NativeRifle::Current(s)||s.kind!=WeaponTypes::Kind::Melee)return;
 std::lock_guard guard(mutex);armed=false;count=0;memset(counts,0,sizeof(counts));player=s.player;weapon=s.weapon;left=MotionProbe::SecondaryMelee(s.fpp);fppModel=Read<uintptr_t>(Read<uintptr_t>(s.fpp+0x20)+0x28);skeleton=0;controller=0;
 const auto modules=Read<uintptr_t>(s.player+0x1c8)&0xffffffffffffull;const auto n=Read<unsigned>(MotionProbe::gameModule+0x37a8160);
 if(n&&n<=256)for(unsigned i=0;i<n;++i){const auto c=Read<uintptr_t>(modules+i*8);if(Read<uintptr_t>(c)==MotionProbe::gameModule+0x2932978&&Read<uintptr_t>(c+8)==s.player){controller=c;break;}}
 const auto property=Read<uintptr_t>(s.player+0x1ff8);uintptr_t handle=Read<uintptr_t>(s.player+0x1ff0);
 if(property&&Read<uintptr_t>(Read<uintptr_t>(property)+0x58)==engine+0x155ad0)handle=Read<uintptr_t>(property+8);
 const auto pool=Read<uintptr_t>(Read<uintptr_t>(MotionProbe::gameModule+0x34b9360));
 const auto animation=handle?pool+unsigned(handle<<4):0;
 if(Read<uintptr_t>(animation)==engine+0x1a4c400){const auto h=Read<uintptr_t>(animation+0x88);const auto sk=pool+unsigned(h<<4);if(h&&Read<uintptr_t>(sk)==engine+0x1a71710&&Read<uintptr_t>(sk+0x10)==Read<uintptr_t>(animation+0x10))skeleton=sk;}
 deadline=GetTickCount64()+8000;armed=true;fprintf(logFile,"Melee source probe armed: 8 seconds, observation only player=%p weapon=%p left=%p fppModel=%p skeleton=%p\n",reinterpret_cast<void*>(s.player),reinterpret_cast<void*>(s.weapon),reinterpret_cast<void*>(left.load()),reinterpret_cast<void*>(fppModel.load()),reinterpret_cast<void*>(skeleton.load()));fflush(logFile);
}
inline void Drain(){
 if(!armed||GetTickCount64()<deadline)return;std::lock_guard guard(mutex);armed=false;
 fprintf(logFile,"Melee source samples=%u lifecycle=%u weaponPositions=%u bodyWorld=%u bodyModel=%u\n",count,counts[0],counts[1],counts[2],counts[3]);
 for(unsigned i=0;i<count;++i){auto& s=samples[i];fprintf(logFile,"Melee source kind=%u index=%d attack=%d queued=%d object=%p caller=%p values=",s.kind,s.index,s.attack,s.queued,reinterpret_cast<void*>(s.object),reinterpret_cast<void*>(s.caller));for(float v:s.values)fprintf(logFile," %.6f",v);fprintf(logFile," grips=");for(auto& h:s.grips)for(float v:h)fprintf(logFile," %.6f",v);fprintf(logFile," stack=");for(unsigned j=0;j<s.depth;++j)fprintf(logFile," %p",s.stack[j]);fputc('\n',logFile);}fflush(logFile);
}
inline void Install(){
 if(!NativeRifle::installed)return;
 struct Hook{uintptr_t address;const char* bytes;unsigned size;void* detour;void** original;};
 Hook hooks[]={
 {MotionProbe::gameModule+0x15c0770,"\x40\x53\x41\x57\x48\x83\xec\x58\x0f\x29\x74\x24\x40",13,reinterpret_cast<void*>(&Update),reinterpret_cast<void**>(&updateOriginal)},
 {MotionProbe::gameModule+0x159e770,"\x48\x8b\xc4\x55\x53\x57\x48\x8d\x68\xa1\x48\x81\xec\xd0\x00\x00\x00",17,reinterpret_cast<void*>(&Start),reinterpret_cast<void**>(&startOriginal)},
 {engine+0x6a8a30,"\x48\x89\x5c\x24\x08\x48\x89\x6c\x24\x10\x48\x89\x74\x24\x18",15,reinterpret_cast<void*>(&WorldPos),reinterpret_cast<void**>(&worldPosOriginal)},
 {engine+0x4ef8b0,"\x48\x89\x5c\x24\x08\x48\x89\x6c\x24\x10\x48\x89\x74\x24\x18\x48\x89\x7c\x24\x20",20,reinterpret_cast<void*>(&SkeletonWorld),reinterpret_cast<void**>(&worldSkeletonOriginal)},
 {engine+0x4e9340,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x20",15,reinterpret_cast<void*>(&SkeletonModel),reinterpret_cast<void**>(&modelOriginal)}};
 // The final getter is checked against its exact export and prologue below.
 auto module=GetModuleHandleW(L"engine_x64_rwdi.dll");
 if(reinterpret_cast<uintptr_t>(GetProcAddress(module,"?GetModelXformElement@CoSkeleton@@UEBAAEBVmtx34@@H@Z"))!=engine+0x4e9340)return;
 for(auto& h:hooks)if(h.size&&memcmp(reinterpret_cast<void*>(h.address),h.bytes,h.size)){fprintf(logFile,"Melee probe guard rejected at %p\n",reinterpret_cast<void*>(h.address));return;}
 unsigned created=0;bool ok=true;for(auto& h:hooks){if(MH_CreateHook(reinterpret_cast<void*>(h.address),h.detour,h.original)!=MH_OK){ok=false;break;}++created;}
 if(ok)for(auto& h:hooks)if(MH_QueueEnableHook(reinterpret_cast<void*>(h.address))!=MH_OK){ok=false;break;}
 if(ok)ok=MH_ApplyQueued()==MH_OK;
 if(!ok){for(unsigned i=0;i<created;++i){MH_DisableHook(reinterpret_cast<void*>(hooks[i].address));MH_RemoveHook(reinterpret_cast<void*>(hooks[i].address));}return;}
 installed=true;fprintf(logFile,"Melee source probe installed; dormant until F4, no damage or attack changes\n");
}
}
