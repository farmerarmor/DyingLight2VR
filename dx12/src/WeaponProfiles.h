#pragma once
#include "ArmIkMath.h"
#include <array>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <cstring>

namespace WeaponProfiles {
using ArmIkMath::M;
struct Slot {M pose=ArmIkMath::Identity();bool valid{};};
struct Entry {uint64_t asset{};Slot slots[4];};
inline constexpr unsigned Capacity=128;
inline std::mutex mutex;inline std::array<Entry,Capacity> entries;inline unsigned count{};inline std::atomic<uint64_t> revision{1};
inline unsigned Index(unsigned hand,bool support){return (support?2u:0u)+(hand&1u);}
inline bool Valid(const M& pose){M unit;if(!ArmIkMath::Rigid(pose,unit)||ArmIkMath::Length(ArmIkMath::Pos(pose))>2)return false;for(unsigned c=0;c<3;++c)if(fabsf(ArmIkMath::Length(ArmIkMath::Column(pose,c))-1)>.005f)return false;return true;}
inline Entry Get(uint64_t asset){std::lock_guard lock(mutex);for(unsigned i=0;i<count;++i)if(entries[i].asset==asset)return entries[i];return {};}
inline bool CanStore(uint64_t asset){if(!asset)return false;std::lock_guard lock(mutex);for(unsigned i=0;i<count;++i)if(entries[i].asset==asset)return true;return count<Capacity;}
inline bool Put(uint64_t asset,unsigned slot,const M& pose){M unit;if(!asset||slot>=4||!Valid(pose)||!ArmIkMath::Rigid(pose,unit))return false;std::lock_guard lock(mutex);unsigned i=0;while(i<count&&entries[i].asset!=asset)++i;if(i==count){if(count>=Capacity)return false;entries[count++]={};entries[i].asset=asset;}entries[i].slots[slot]={unit,true};++revision;return true;}
inline void Remove(uint64_t asset){std::lock_guard lock(mutex);for(unsigned i=0;i<count;++i)if(entries[i].asset==asset){entries[i]=entries[--count];entries[count]={};++revision;break;}}
inline void Clear(){std::lock_guard lock(mutex);entries={};count=0;++revision;}
// Stable reference-data fingerprint. No instance pointer, native address,
// world transform or animation participates in the persistent key.
struct Fingerprint {
 uint64_t hash{14695981039346656037ull};bool known{},valid{true};
 void Byte(unsigned char b){hash=(hash^b)*1099511628211ull;}
 void Word(uint32_t n){for(unsigned i=0;i<4;++i)Byte(static_cast<unsigned char>(n>>(i*8)));}
 void Bone(const char* name,int parent,const M& local){
  if(!name)return;for(const char* p=name;*p;++p)Byte(static_cast<unsigned char>(*p));Byte(0);Word(uint32_t(parent));
  known=known||(!strncmp(name,"wpn_",4)&&!strstr(name,"physics"));
  for(float f:local.v){if(!std::isfinite(f)||fabsf(f)>10000){valid=false;return;}Word(uint32_t(int32_t(std::round(double(f)*10000.0))));}
 }
 uint64_t Key()const{return known&&valid&&hash?hash:0;}
};
}
