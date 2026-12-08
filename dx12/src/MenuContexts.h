#pragma once
#include "MenuContextTypes.h"
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <cmath>
namespace MenuContexts {
inline uintptr_t module{};
inline std::atomic<bool> enabled{};
inline std::mutex mutex;
struct Owner {uintptr_t element{},context{};unsigned kind{};};
inline std::unordered_map<void*,Owner> owners;
inline std::unordered_map<uintptr_t,unsigned> menus,tutorialElements;
inline std::atomic<unsigned> observations{},activeMenus{},activeTutorials{};
inline std::atomic<uintptr_t> firstActive{};
// Flags 2/4 are separate from CrosshairUi's existing reticle flag 1.
inline unsigned Classify(uintptr_t vt){
 if(!enabled||vt<module)return 0;auto rva=vt-module;
 if(rva==tutorialPageVtable)return 4;
 size_t first=0,last=std::size(menuVtables);
 while(first<last){auto mid=(first+last)/2;if(menuVtables[mid]<rva)first=mid+1;else last=mid;}
 return first<std::size(menuVtables)&&menuVtables[first]==rva?2:0;
}
inline void DropRef(std::unordered_map<uintptr_t,unsigned>& refs,uintptr_t p){auto it=refs.find(p);if(it!=refs.end()&&!--it->second)refs.erase(it);}
inline void Remove(const Owner& o){if(o.kind==2)DropRef(menus,o.context);if(o.kind==4)DropRef(tutorialElements,o.element);}
inline void Observe(void* renderer,uintptr_t element,uintptr_t context,unsigned kind){
 if(kind!=2&&kind!=4){if(!observations.load(std::memory_order_relaxed))return;kind=0;}
 if((kind==2&&!context)||(kind==4&&!element))kind=0;
 std::lock_guard guard(mutex);auto it=owners.find(renderer);
 if(it!=owners.end()){
  if(it->second.element==element&&it->second.context==context&&it->second.kind==kind)return;
  Remove(it->second);owners.erase(it);
 }
 if(kind){owners.emplace(renderer,Owner{element,context,kind});if(kind==2)++menus[context];else ++tutorialElements[element];}
 observations.store(unsigned(owners.size()),std::memory_order_release);
}
inline bool MenuShown(uintptr_t p,uintptr_t* identity=nullptr){
 // CScreenController native Show/Hide owns bit0 at +98. Check identity too,
 // so stale contexts cannot keep a panel active after native object teardown.
 __try{auto vt=*reinterpret_cast<const uintptr_t*>(p);if(identity)*identity=vt;return Classify(vt)==2&&(*reinterpret_cast<const unsigned char*>(p+0x98)&1)!=0;}
 __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool TutorialShown(uintptr_t p){
 // IElement::IsActuallyVisible checks inherited visibility and actual opacity.
 // Native renderer destruction/rebinding removes these weak element records.
 __try{auto opacity=*reinterpret_cast<const float*>(p+0x14c);return (*reinterpret_cast<const unsigned char*>(p+0x16b)&4)&&std::isfinite(opacity)&&opacity>0.0001f;}
 __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline void Publish(unsigned menuCount,unsigned tutorialCount,uintptr_t first){
 activeMenus=menuCount;activeTutorials=tutorialCount;firstActive=first;
 auto mask=(menuCount?64u:0u)|(tutorialCount?128u:0u);auto current=MapPanel::visible.load();
 while(!MapPanel::visible.compare_exchange_weak(current,(current&~192u)|mask)){}
}
inline void Refresh(){
 if(!observations.load(std::memory_order_acquire)){Publish(0,0,0);return;}
 unsigned count=0,tutorial=0;uintptr_t first=0;
 {std::lock_guard guard(mutex);
  for(const auto& [p,refs]:menus){uintptr_t vt{};if(MenuShown(p,&vt)){++count;if(!first)first=vt-module;}}
  for(const auto& [p,refs]:tutorialElements)if(TutorialShown(p))++tutorial;
 }
 Publish(count,tutorial,first);
}
inline void Report(){fprintf(logFile,"Global menu contexts owners=%u menus=%u tutorialElements=%u firstVtable=%llx\n",observations.load(),activeMenus.load(),activeTutorials.load(),firstActive.load());}
inline void Install(uintptr_t engineBase){
 module=reinterpret_cast<uintptr_t>(GetModuleHandleW(L"gamedll_ph_x64_rwdi.dll"));
 if(!module||memcmp(reinterpret_cast<void*>(module+0x1f2a890),"\x80\xa1\x98\x00\x00\x00\xfe\xc3",8)||
    memcmp(reinterpret_cast<void*>(engineBase+0xa6c420),"\x48\x8b\x41\x40\x0f\xb6\x80\x6b\x01\x00\x00\xc0\xe8\x02\x24\x01",16)){
  fprintf(logFile,"Global menu visibility layout mismatch; named panels retained\n");return;
 }
 enabled=true;fprintf(logFile,"Global menu contexts enabled: %zu screen types plus full-screen tutorial pages\n",std::size(menuVtables));
}
}
