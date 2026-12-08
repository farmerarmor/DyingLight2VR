#pragma once
#include <vector>
// Read-only stage47 evidence. No game matrices or GPU resources are modified.
namespace RifleRenderProbe {
inline std::mutex mutex;
inline std::atomic<bool> armed{};
inline std::atomic<ULONGLONG> deadline{};
inline std::atomic<uintptr_t> mesh{};
inline bool installed{};
inline unsigned generation{};
struct Scope {uintptr_t mesh{},context{},skin{};unsigned generation{};};
inline thread_local Scope scope;
using SetupFn=int(*)(void*,void*);inline SetupFn setupOriginal{};
using SkinFn=void(*)(void*);inline SkinFn skinOriginal{};
using FlushFn=void(*)(void*,void*);inline FlushFn flushOriginal{};
struct DrawSample {
 ULONGLONG tick{};unsigned eye{},simulation{};uintptr_t mesh{},context{},state{};
 uint64_t shader{},gpu[7]{},bound[16]{};bool valid[7]{};
 float constants[7][192]{},object[12]{},previous[12]{};
 SceneState scene;NativeRifle::State rifle;
};
struct SkinSample {ULONGLONG tick{};unsigned simulation{},count{};uintptr_t mesh{};unsigned short indices[32]{};float palette[32][24]{};NativeRifle::State rifle;};
inline std::vector<DrawSample> draws;
inline std::vector<SkinSample> skins;
inline ULONGLONG drawTick[3]{},skinTick{};
inline thread_local uint64_t vertexHash{};
inline bool Active(){return armed.load(std::memory_order_relaxed)&&GetTickCount64()<deadline.load(std::memory_order_relaxed);}
inline bool Copy(uintptr_t address,void* out,size_t bytes){SIZE_T got{};return address&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),out,bytes,&got)&&got==bytes;}
inline bool Match(uintptr_t candidate){return candidate&&candidate==mesh.load(std::memory_order_relaxed);}
inline int Setup(void* context,void* item){
 if(!Active())return setupOriginal(context,item);
 auto candidate=Read<uintptr_t>(reinterpret_cast<uintptr_t>(item)+0x10);candidate=candidate>=0x30?candidate-0x30:0;
 if(!Match(candidate))return setupOriginal(context,item);
 NativeRifle::State s;if(!NativeRifle::Current(s)||Read<uintptr_t>(s.model+0x428)!=candidate)return setupOriginal(context,item);
 auto old=scope;auto oldHash=vertexHash;
 {std::lock_guard guard(mutex);scope={candidate,reinterpret_cast<uintptr_t>(context),0,generation};}
 vertexHash=0;auto result=setupOriginal(context,item);scope=old;vertexHash=oldHash;return result;
}
inline void Skin(void* data){
 if(!Active()||!Match(Read<uintptr_t>(reinterpret_cast<uintptr_t>(data)))){skinOriginal(data);return;}
 auto old=scope;{std::lock_guard guard(mutex);scope={mesh.load(),0,reinterpret_cast<uintptr_t>(data),generation};}
 skinOriginal(data);scope=old;
}
inline void Flush(void* renderer,void* packet){
 if(scope.skin&&Active()){
  std::lock_guard guard(mutex);auto now=GetTickCount64();
  if(armed&&scope.generation==generation&&skins.size()<24&&now-skinTick>=250){
   SkinSample s;s.tick=now;s.mesh=scope.mesh;s.count=Read<unsigned>(scope.skin+0x18);
   if(s.count&&s.count<=32&&NativeRifle::Current(s.rifle)&&Read<uintptr_t>(s.rifle.model+0x428)==s.mesh&&Copy(Read<uintptr_t>(scope.skin+0x10),s.indices,s.count*2)&&Copy(Read<uintptr_t>(reinterpret_cast<uintptr_t>(packet)+0x10),s.palette,s.count*96)){
    s.simulation=s.rifle.simulation;skins.push_back(s);skinTick=now;
   }
  }
 }
 flushOriginal(renderer,packet);
}
inline void Material(void*,unsigned stage,void* descriptor,void* packet,const void*){
 if(!scope.mesh||!scope.context||stage!=1||!Active())return;
 auto eye=TemporalPort::renderEye.load();if(eye<1||eye>2)return;
 {std::lock_guard guard(mutex);if(draws.size()>=48||GetTickCount64()-drawTick[eye]<250)return;}
 auto material=Read<uintptr_t>(reinterpret_cast<uintptr_t>(packet));auto owner=Read<uintptr_t>(material+0x30);
 auto table=Read<uintptr_t>(owner+0x168)&0xffffffffffffull;auto index=Read<unsigned short>(reinterpret_cast<uintptr_t>(descriptor)+2);
 auto shader=Read<uintptr_t>(table+index*8);auto bytes=Read<size_t>(shader+8);auto code=Read<uintptr_t>(shader);
 vertexHash=0;if(bytes>=32&&bytes<=1024*1024){std::vector<unsigned char> copy(bytes);if(Copy(code,copy.data(),bytes))vertexHash=ShaderHash(copy.data(),unsigned(bytes));}
}
inline void Draw(uintptr_t state){
 if(!scope.context||!scope.mesh||!Active())return;
 const auto eye=TemporalPort::renderEye.load();if(eye<1||eye>2)return;
 std::lock_guard guard(mutex);auto now=GetTickCount64();
 if(!armed||scope.generation!=generation||draws.size()>=48||now-drawTick[eye]<250)return;
 DrawSample s;s.tick=now;s.eye=eye;s.mesh=scope.mesh;s.context=scope.context;s.state=state;s.shader=vertexHash;
 if(!NativeRifle::Current(s.rifle)||Read<uintptr_t>(s.rifle.model+0x428)!=s.mesh)return;
 s.simulation=s.rifle.simulation;
 Copy(scope.context+0x2070,s.object,sizeof(s.object));Copy(scope.context+0x2170,s.previous,sizeof(s.previous));
 AcquireSRWLockShared(&stateLock);s.scene=last;ReleaseSRWLockShared(&stateLock);
 for(unsigned i=0;i<7;++i){s.gpu[i]=Read<uint64_t>(state+0x3508+i*8);s.valid[i]=ShadowPort::Constants(s.gpu[i],sizeof(s.constants[i]),s.constants[i]);}
 for(unsigned i=0;i<16;++i)s.bound[i]=Read<uint64_t>(state+0x3548+i*8);
 draws.push_back(s);drawTick[eye]=now;
}
inline void Arm(){
 if(!installed)return;NativeRifle::State s;if(!NativeRifle::Current(s)){fprintf(logFile,"Rifle render capture needs active F3 rifle\n");return;}
 std::lock_guard guard(mutex);armed=false;++generation;draws.clear();skins.clear();draws.reserve(48);skins.reserve(24);memset(drawTick,0,sizeof(drawTick));skinTick=0;
 mesh=Read<uintptr_t>(s.model+0x428);deadline=GetTickCount64()+8000;armed=true;
 UiPort::materialObserver=&Material;WaterDrawPort::drawObserver=&Draw;
 fprintf(logFile,"Rifle render capture armed: 8 seconds, upload palettes and final draw constants, read-only\n");fflush(logFile);
}
inline void Drain(){
 if(!armed||GetTickCount64()<deadline)return;
 std::lock_guard guard(mutex);armed=false;UiPort::materialObserver=nullptr;WaterDrawPort::drawObserver=nullptr;
 auto folder=L"DL2VR-rifle-render";CreateDirectoryW(folder,nullptr);auto stamp=GetTickCount64();
 for(unsigned i=0;i<draws.size();++i){wchar_t path[160];swprintf_s(path,L"%s\\draw-%llu-%02u.bin",folder,stamp,i);FILE* f{};if(!_wfopen_s(&f,path,L"wb")){fwrite(&draws[i],sizeof(DrawSample),1,f);fclose(f);}}
 for(unsigned i=0;i<skins.size();++i){wchar_t path[160];swprintf_s(path,L"%s\\skin-%llu-%02u.bin",folder,stamp,i);FILE* f{};if(!_wfopen_s(&f,path,L"wb")){fwrite(&skins[i],sizeof(SkinSample),1,f);fclose(f);}}
 fprintf(logFile,"Rifle render capture complete draws=%zu skins=%zu stamp=%llu drawBytes=%zu skinBytes=%zu\n",draws.size(),skins.size(),stamp,sizeof(DrawSample),sizeof(SkinSample));fflush(logFile);
}
inline void Install(){
 struct Hook{uintptr_t rva;const char* bytes;unsigned size;void* detour;void** original;};
 Hook hooks[]={
 {0x735370,"\x48\x8b\xc4\x53\x48\x81\xec\xc0\x00\x00\x00",11,reinterpret_cast<void*>(&Setup),reinterpret_cast<void**>(&setupOriginal)},
 {0x725ca0,"\x41\x55\x48\x83\xec\x70",6,reinterpret_cast<void*>(&Skin),reinterpret_cast<void**>(&skinOriginal)},
 {0x10e6330,"\x40\x53\x48\x83\xec\x40\x48\x8b\xda",9,reinterpret_cast<void*>(&Flush),reinterpret_cast<void**>(&flushOriginal)}};
 for(auto& h:hooks)if(memcmp(reinterpret_cast<void*>(engine+h.rva),h.bytes,h.size)){fprintf(logFile,"Rifle render signature rejected rva=%llx\n",h.rva);return;}
 unsigned created=0;bool ok=true;
 for(auto& h:hooks){if(MH_CreateHook(reinterpret_cast<void*>(engine+h.rva),h.detour,h.original)!=MH_OK){ok=false;break;}++created;}
 if(ok)for(auto& h:hooks)if(MH_QueueEnableHook(reinterpret_cast<void*>(engine+h.rva))!=MH_OK){ok=false;break;}
 if(ok)ok=MH_ApplyQueued()==MH_OK;
 if(!ok){for(unsigned i=0;i<created;++i){MH_DisableHook(reinterpret_cast<void*>(engine+hooks[i].rva));MH_RemoveHook(reinterpret_cast<void*>(engine+hooks[i].rva));}return;}
 installed=true;fprintf(logFile,"Rifle render probe installed; dormant until F4\n");
}
}

