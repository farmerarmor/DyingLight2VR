#pragma once
#include "ContactSweep.h"
#include <cstddef>

// Approved stage62 pilot. Exact Steam26128670 contracts, independently audited
// from native constructors/callers (work/audit-contact62.py). Only call these
// adapters on the local native simulation thread. No animation/attack calls.
namespace NativeContact {
constexpr uint64_t pointerMask=0xffffffffffffull;
struct Vector {uint64_t tagged{0x69ull<<48};unsigned size{},capacity{};};
struct SweepSet {unsigned char inlineRecords[0x688]{};uintptr_t actor{},provider{};float direction[3]{},origin[3]{};Vector* ignore{};};
// Legacy field "shape" is the NATIVE BODY REGION, not a primitive enum.
// Native body table includes L/R_THIGH18/19, CALF20/21 and FOOT22/23.
struct Hit {uint64_t component{};int part{},shape{};float point[3]{},direction[3]{},normal[3]{},score{};unsigned region{},extra{};};
struct Input {
 uintptr_t player{};uint64_t entity{};int part{},shape{};float point[3]{},direction[3]{},normal[3]{};unsigned reserved{};
 uintptr_t item{},overrideItem{};unsigned flags{1};float amount{-1};unsigned char modifier[0xac0]{},options[8]{};
};
struct Result {unsigned char bytes[0x58]{};};
static_assert(sizeof(Vector)==16&&sizeof(SweepSet)==0x6b8&&sizeof(Hit)==64&&sizeof(Input)==0xb20);
static_assert(offsetof(SweepSet,actor)==0x688&&offsetof(SweepSet,ignore)==0x6b0);
static_assert(offsetof(Input,part)==0x10&&offsetof(Input,point)==0x18&&offsetof(Input,item)==0x40&&offsetof(Input,modifier)==0x58&&offsetof(Input,options)==0xb18);
using Construct=void*(*)(void*);using Destroy=void(*)(void*);
using Append=ContactSweep::Quad*(*)(void*);
using Collect=unsigned(*)(void*,void*,void*);
using Damage=uintptr_t(*)(void*,void*,void*);
inline Construct constructSweep{},constructModifier{};inline Destroy destroyVector{},destroyHits{};
inline Append append{};inline Collect collect{};inline Damage damage{};
using Amount=float(*)(void*);inline Amount nativeAmount{};
inline bool installed{};
struct Owner {uintptr_t player{},fpp{},weapon{},tools{},item{},registry{},selfEntity{};};
struct Target {uintptr_t component{},entity{};uint64_t handle{};};
inline uintptr_t Resolve(uintptr_t registry,uint64_t handle){return registry&&handle&&MeleeSource::resolve?reinterpret_cast<uintptr_t>(MeleeSource::resolve(reinterpret_cast<void*>(registry),handle)):0;}
inline bool OwnerContext(uintptr_t player,uintptr_t fpp,uintptr_t weapon,Owner& out){
 out={};const auto game=MotionProbe::gameModule;
 MotionProbe::Frame f;f.player=player;f.fpp=fpp;f.weapon=weapon;
 if(!NativeRifle::Owner(f)||Read<uintptr_t>(fpp+0x40)!=player||Read<uintptr_t>(fpp+0x888)!=weapon||WeaponTypes::Classify(Read<uintptr_t>(weapon),game)!=WeaponTypes::Kind::Melee||Read<uintptr_t>(weapon+0x128)!=fpp+0x5b8||Read<uintptr_t>(fpp+0x5b8)!=game+0x247c438)return false;
 const auto tools=Read<uintptr_t>(player+0x38c8),item=Read<uintptr_t>(player+0x2880),registry=Read<uintptr_t>(game+0x34b9360);
 if(Read<uintptr_t>(tools)!=game+0x2834290||!Read<uintptr_t>(player+0x2878)||Read<uintptr_t>(item)!=game+0x29a1eb0||Read<uintptr_t>(item+0x40)!=game+0x27041d8||Read<uintptr_t>(player+0x100)!=game+0x247aed8)return false;
 const auto skeleton=Resolve(registry,Read<uint64_t>(fpp+0x90));
 if(Read<uintptr_t>(skeleton)!=engine+0x1a71710)return false;
 const auto self=Read<uintptr_t>(skeleton+0x10),handle=Read<uint64_t>(self+8);
 if(!self||!handle||Resolve(registry,handle)!=self)return false;
 out={player,fpp,weapon,tools,item+0x40,registry,self};return true;
}
inline bool TargetContext(const Owner& o,const Hit& hit,Target& out){
 out={};if(!hit.component)return false;
 float distance=0;for(unsigned a=0;a<3;++a){if(!std::isfinite(hit.point[a])||!std::isfinite(hit.direction[a])||!std::isfinite(hit.normal[a]))return false;distance+=hit.normal[a]*hit.normal[a];}
 if(!std::isfinite(distance)||distance>1.e6f)return false;
 const auto component=Resolve(o.registry,hit.component),game=MotionProbe::gameModule;
 const auto type=Read<uintptr_t>(component);
 if(type==game+0x2b945b8){if(hit.part<0||hit.part>1023||hit.shape<0||hit.shape>25)return false;}
 else if(type==game+0x2b9c9c8){if(hit.part!=-1||hit.shape!=-1)return false;}
 else return false;
 const auto entity=Read<uintptr_t>(component+0x10),handle=Read<uint64_t>(entity+8);
 if(!entity||entity==o.selfEntity||entity==o.player||!handle||Resolve(o.registry,handle)!=entity)return false;
 out={component,entity,handle};return true;
}
inline uintptr_t ThreadContext(){
 const auto global=Read<uintptr_t>(engine+0x19b09c8),manager=Read<uintptr_t>(global);
 if(!manager)return UINTPTR_MAX;const auto value=TlsGetValue(Read<DWORD>(manager+8));return GetLastError()==ERROR_SUCCESS?reinterpret_cast<uintptr_t>(value):UINTPTR_MAX;
}
// Native gameplay jobs use context1. Context0 is the hierarchy worker used by
// PrepareNative; context2 reads the render cache. Do not equate worker0 with
// the melee controller's own simulation Update.
inline bool SimulationThread(){return ThreadContext()==1;}
inline std::atomic<unsigned> lastQueryReturned{},lastQueryCount{},lastQueryFailure{};
// Bounds are independent of native candidate count. Overflow discards the
// entire query, rather than arbitrarily applying a partial set of contacts.
inline bool Query(const Owner& o,const ContactSweep::Quad* quads,const ContactSweep::Edge& edge,Hit* hits,unsigned& count){
 count=0;lastQueryFailure=0;alignas(16) SweepSet set;Vector ignored,nativeHits;
 constructSweep(&set);set.actor=o.player+0x100;set.provider=0;set.ignore=&ignored;
 memcpy(set.direction,edge.forward,12);memcpy(set.origin,edge.grip,12);
 bool ok=true;for(unsigned i=0;i<3;++i){auto dst=append(&set);if(reinterpret_cast<unsigned char*>(dst)!=reinterpret_cast<unsigned char*>(&set)+8+i*sizeof(*dst)){lastQueryFailure=1;ok=false;break;}memcpy(dst,&quads[i],sizeof(*dst));}
 if(ok){const auto returned=collect(reinterpret_cast<void*>(o.tools),&set,&nativeHits);const unsigned tag=unsigned(nativeHits.tagged>>56),n=tag?tag-1:nativeHits.size;
  lastQueryReturned=returned;lastQueryCount=n;ok=returned==n&&n<=128;
  if(!ok)lastQueryFailure=2;else if(n&&!NativeRifle::Copy(reinterpret_cast<void*>(nativeHits.tagged&pointerMask),hits,n*sizeof(Hit))){lastQueryFailure=3;ok=false;}if(ok)count=n;
 }
 destroyHits(&nativeHits);destroyVector(&set);return ok;
}
inline bool Apply(const Owner& o,const Hit& hit,Result& result,float fraction=1){
 Target t;if(!TargetContext(o,hit,t))return false;
 if(!std::isfinite(fraction)||fraction<.1f||fraction>1)return false;
 float amount=-1;if(fraction<.9999f){if(!nativeAmount)return false;const float base=nativeAmount(reinterpret_cast<void*>(o.item));if(!std::isfinite(base)||base<0||base>1.e8f)return false;amount=base*fraction;}
 alignas(16) Input input;constructModifier(input.modifier);
 input.player=o.player;input.entity=t.handle;input.part=hit.part;input.shape=hit.shape;input.item=o.item;
 input.amount=amount;
 memcpy(input.point,hit.point,12);memcpy(input.direction,hit.direction,12);memcpy(input.normal,hit.normal,12);
 damage(reinterpret_cast<void*>(o.tools),&result,&input);
 // Match the original modifier destructor, including its base vtable reset.
 *reinterpret_cast<uintptr_t*>(reinterpret_cast<unsigned char*>(&input)+0x400)=MotionProbe::gameModule+0x2704150;
 destroyVector(reinterpret_cast<unsigned char*>(&input)+0x398);destroyVector(reinterpret_cast<unsigned char*>(&input)+0x60);return true;
}
inline bool Guards(uintptr_t game){
 struct Guard{uintptr_t rva;const char* bytes;unsigned size;};
 const Guard guards[]={
 {0xd59510,"\x48\x89\x4c\x24\x08\x55\x41\x55\x41\x57\x48\x8d\xac\x24\x20\xff\xff\xff",18},
 {0xd779c0,"\x4c\x89\x44\x24\x18\x48\x89\x54\x24\x10\x48\x89\x4c\x24\x08",15},
 {0xcb91c0,"\x48\x8b\xd1\x66\xc7\x44\x24\x08\x69\x01\x4c\x8d\x41\x08\x45\x33\xd2",17},
 {0xe67ca0,"\x48\x89\x5c\x24\x18\x48\x89\x74\x24\x20\x57\x48\x83\xec\x20",15},
 {0xa84af0,"\x40\x53\x48\x83\xec\x20\x48\x8d\x41\x10\x66\xc7\x44\x24\x30\x50\x01",17},
 {0x216490,"\x48\x89\x5c\x24\x10\x48\x89\x74\x24\x18\x57\x48\x83\xec\x20",15},
 {0x216540,"\x48\x89\x5c\x24\x10\x57\x48\x83\xec\x20\x0f\xb7\x41\x06",14},
 {0x233a30,"\x48\x8d\x41\x30\xc3",5},
 {0xd5a04c,"\xe8\xbf\xf4\xff\xff",5},{0xd79f3b,"\xe8\xb0\xab\xd0\xff",5},{0xd7a10e,"\xe8\xad\xd8\xff\xff",5}};
 for(auto& g:guards)if(memcmp(reinterpret_cast<void*>(game+g.rva),g.bytes,g.size))return false;
 return MeleeSource::QueryGuards(game)&&Read<uintptr_t>(game+0x2b945b8+0x3f8)==game+0x21b28e0&&Read<uintptr_t>(game+0x2b9c9c8+0x3f8)==game+0x21b26b0&&Read<uintptr_t>(game+0x27041d8+0xe00)==game+0x9e9220&&Read<uintptr_t>(game+0x2479b40+0x868)==game+0x218910&&
 !memcmp(reinterpret_cast<void*>(game+0x9e9220),"\x48\x8b\x49\x08\x48\x8b\x01\x48\xff\xa0\x00\x0e\x00\x00",14);
}
inline bool Install(){
 if(!MeleeSource::installed||!Guards(MotionProbe::gameModule))return false;const auto g=MotionProbe::gameModule;
 constructSweep=reinterpret_cast<Construct>(g+0xcb91c0);constructModifier=reinterpret_cast<Construct>(g+0xa84af0);append=reinterpret_cast<Append>(g+0xe67ca0);
 destroyVector=reinterpret_cast<Destroy>(g+0x216490);destroyHits=reinterpret_cast<Destroy>(g+0x216540);collect=reinterpret_cast<Collect>(g+0xd59510);damage=reinterpret_cast<Damage>(g+0xd779c0);nativeAmount=reinterpret_cast<Amount>(g+0x9e9220);installed=true;return true;
}
}
