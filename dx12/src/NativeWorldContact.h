#pragma once
// Same segment query and full SCollision/material response used by the native
// melee world-hit path d5c802/d0fb6b. No attack provider or attack initiation.
namespace NativeWorldContact {
struct Collision {float normal[3]{},second[3]{};uintptr_t object{};unsigned index{~0u},reserved{};uint64_t component{},entity{};unsigned short material{},flags{};unsigned padding{};};
static_assert(sizeof(Collision)==0x40&&offsetof(Collision,component)==0x28&&offsetof(Collision,material)==0x38);
using Ray=bool(*)(void*,void*,const float*,float*,Collision*);
using Impact=void(*)(void*,const Collision*,const float*,float,unsigned);
inline Ray ray{};inline Impact impact{};inline bool installed{};
inline bool Owner(const NativeContact::Owner& o,const Collision& c,uintptr_t& entity){
 entity=0;if(!c.component||c.material==10)return false;
 const auto component=NativeContact::Resolve(o.registry,c.component);
 if(!component||Read<uint64_t>(component+8)!=c.component)return false;
 entity=Read<uintptr_t>(component+0x10);
 return entity&&entity!=o.selfEntity&&entity!=o.player&&NativeContact::Resolve(o.registry,Read<uint64_t>(entity+8))==entity;
}
inline bool Query(const NativeContact::Owner& o,const float* start,const float* finish,Collision& c,float* point){
 float length=0;for(unsigned a=0;a<3;++a){if(!std::isfinite(start[a])||!std::isfinite(finish[a]))return false;const float d=finish[a]-start[a];length+=d*d;point[a]=finish[a];}
 if(length<.000001f||length>9.f)return false;
 c={};if(!ray(reinterpret_cast<void*>(o.tools),reinterpret_cast<void*>(o.player),start,point,&c))return false;
 uintptr_t entity;if(!Owner(o,c,entity))return false;
 float traveled=0;for(unsigned a=0;a<3;++a){if(!std::isfinite(point[a])||!std::isfinite(c.normal[a]))return false;const float d=point[a]-start[a];traveled+=d*d;}
 return std::isfinite(traveled)&&traveled<=length+.01f;
}
inline bool Apply(const NativeContact::Owner& o,uintptr_t weapon,const Collision& c,const float* point){
 uintptr_t entity;if(!Owner(o,c,entity)||!MotionProbe::Equipped(o.fpp,weapon)||Read<uintptr_t>(weapon)!=MotionProbe::gameModule+0x273b388||Read<uintptr_t>(weapon+0x128)!=o.fpp+0x5b8)return false;
 impact(reinterpret_cast<void*>(weapon),&c,point,1.f,0);return true;
}
inline bool Guards(uintptr_t g){
 return !memcmp(reinterpret_cast<void*>(g+0xe06e80),"\x4c\x8b\xdc\x49\x89\x5b\x08\x49\x89\x6b\x10\x49\x89\x73\x18\x57",16)&&
 !memcmp(reinterpret_cast<void*>(g+0xa24bc0),"\x40\x55\x53\x41\x54\x41\x55\x48\x8b\xec\x48\x83\xec\x58",14)&&
 Read<uintptr_t>(g+0x273b388+0x4c8)==g+0xa24bc0&&
 !memcmp(reinterpret_cast<void*>(g+0xd617c2),"\xe8\xb9\x56\x0a\x00",5)&&
 !memcmp(reinterpret_cast<void*>(g+0xd189bb),"\xff\x90\xc8\x04\x00\x00",6);
}
inline bool Install(){const auto g=MotionProbe::gameModule;if(!NativeContact::installed||!Guards(g))return false;ray=reinterpret_cast<Ray>(g+0xe06e80);impact=reinterpret_cast<Impact>(g+0xa24bc0);installed=true;return true;}
}
