#pragma once
namespace MapPanel {
inline std::atomic<unsigned> visible{};
using Fn=uintptr_t(*)(void*,void*);
inline Fn realShow3d,realHide3d,realShow2d,realHide2d,realShowTabs,realHideTabs;
inline Fn realShowMain,realHideMain,realShowMainGame,realHideMainGame,realShowPause,realHidePause,realShowStash,realHideStash;
inline uintptr_t Show3d(void* a,void* b){visible.fetch_or(1);return realShow3d(a,b);}
inline uintptr_t Hide3d(void* a,void* b){auto r=realHide3d(a,b);visible.fetch_and(~1u);return r;}
inline uintptr_t Show2d(void* a,void* b){visible.fetch_or(2);return realShow2d(a,b);}
inline uintptr_t Hide2d(void* a,void* b){auto r=realHide2d(a,b);visible.fetch_and(~2u);return r;}
// Parent tab container stays open while its individual pages are replaced.
inline uintptr_t ShowTabs(void* a,void* b){visible.fetch_or(4);return realShowTabs(a,b);}
inline uintptr_t HideTabs(void* a,void* b){auto r=realHideTabs(a,b);visible.fetch_and(~4u);return r;}
// MainMenuControllerGame calls the base MainMenuController show directly.
// Both methods use the same bit, so nested base calls cannot leave it latched.
inline uintptr_t ShowMain(void* a,void* b){visible.fetch_or(8);return realShowMain(a,b);}
inline uintptr_t HideMain(void* a,void* b){auto r=realHideMain(a,b);visible.fetch_and(~8u);return r;}
inline uintptr_t ShowMainGame(void* a,void* b){visible.fetch_or(8);return realShowMainGame(a,b);}
inline uintptr_t HideMainGame(void* a,void* b){auto r=realHideMainGame(a,b);visible.fetch_and(~8u);return r;}
inline uintptr_t ShowPause(void* a,void* b){visible.fetch_or(16);return realShowPause(a,b);}
inline uintptr_t HidePause(void* a,void* b){auto r=realHidePause(a,b);visible.fetch_and(~16u);return r;}
inline uintptr_t ShowStash(void* a,void* b){visible.fetch_or(32);return realShowStash(a,b);}
inline uintptr_t HideStash(void* a,void* b){auto r=realHideStash(a,b);visible.fetch_and(~32u);return r;}
inline void Report(){auto mask=visible.load();fprintf(logFile,"Fixed menu panels mask=%u main=%u pause=%u stash=%u\n",mask,(mask&8)!=0,(mask&16)!=0,(mask&32)!=0);}
inline void Install(){
 auto m=reinterpret_cast<uintptr_t>(GetModuleHandleW(L"gamedll_ph_x64_rwdi.dll"));if(!m)return;
 struct Hook{uintptr_t rva;const char* bytes;Fn fn;void** original;};
 Hook hooks[]={
 {0x1828d70,"\x48\x89\x5c\x24\x10\x48\x89\x74\x24\x18\x48\x89\x7c\x24\x20\x55",&ShowMain,reinterpret_cast<void**>(&realShowMain)},
 {0x180f2f0,"\x40\x53\x48\x83\xec\x20\x48\x8b\xd9\xe8\x42\x39\x00\x00\x48\x8b",&HideMain,reinterpret_cast<void**>(&realHideMain)},
 {0x1828f40,"\x40\x55\x53\x56\x57\x41\x54\x41\x55\x48\x8d\xac\x24\x78\xfe\xff",&ShowMainGame,reinterpret_cast<void**>(&realShowMainGame)},
 {0x180f310,"\x48\x89\x5c\x24\x20\x55\x48\x8b\xec\x48\x81\xec\x80\x00\x00\x00",&HideMainGame,reinterpret_cast<void**>(&realHideMainGame)},
 {0x18315a0,"\x48\x89\x5c\x24\x10\x48\x89\x74\x24\x20\x55\x57\x41\x54\x41\x56",&ShowPause,reinterpret_cast<void**>(&realShowPause)},
 {0x1812710,"\x40\x53\x48\x83\xec\x20\x33\xd2\x48\x8b\xd9\xe8\x20\xdc\x03\x00",&HidePause,reinterpret_cast<void**>(&realHidePause)},
 {0x19ab960,"\x48\x89\x5c\x24\x10\x48\x89\x6c\x24\x18\x56\x57\x41\x56\x48\x83",&ShowStash,reinterpret_cast<void**>(&realShowStash)},
 {0x1997b10,"\x48\x83\xec\x28\x48\x89\x74\x24\x40\x48\x8b\xf1\xe8\x6f\x2d\x59",&HideStash,reinterpret_cast<void**>(&realHideStash)},
 {0x1832240,"\x48\x89\x54\x24\x10\x48\x89\x4c\x24\x08\x55\x53\x56\x57\x41\x54",&ShowTabs,reinterpret_cast<void**>(&realShowTabs)},
 {0x1812b80,"\x40\x53\x48\x83\xec\x20\x48\x8b\xd9\xe8\x02\x7d\x71\x00\x80\x3d",&HideTabs,reinterpret_cast<void**>(&realHideTabs)},
 {0x1829840,"\x48\x8b\xc4\x48\x89\x58\x10\x55\x56\x57\x41\x54\x41\x55\x41\x56",&Show3d,reinterpret_cast<void**>(&realShow3d)},
 {0x180f5f0,"\x48\x89\x5c\x24\x10\x57\x48\x83\xec\x20\x48\x8b\xf9\xe8\x8e\xaa",&Hide3d,reinterpret_cast<void**>(&realHide3d)},
 {0x182ee80,"\x48\x8b\xc4\x48\x89\x58\x18\x48\x89\x70\x20\x55\x57\x41\x56\x48",&Show2d,reinterpret_cast<void**>(&realShow2d)},
 {0x1810df0,"\x48\x89\x5c\x24\x10\x48\x89\x74\x24\x18\x57\x48\x83\xec\x20\x48",&Hide2d,reinterpret_cast<void**>(&realHide2d)},
 };
 for(auto& h:hooks)if(memcmp(reinterpret_cast<void*>(m+h.rva),h.bytes,16)){fprintf(logFile,"Menu/map panel lifecycle signature mismatch\n");return;}
 unsigned made=0;
 for(auto& h:hooks){if(MH_CreateHook(reinterpret_cast<void*>(m+h.rva),reinterpret_cast<void*>(h.fn),h.original)!=MH_OK){for(unsigned i=0;i<made;++i)MH_RemoveHook(reinterpret_cast<void*>(m+hooks[i].rva));fprintf(logFile,"Menu/map panel lifecycle hook failed\n");return;}++made;}
 fprintf(logFile,"Menu panel lifecycle hooks installed; fixed player tabs, map, main menu, pause and stash\n");
}
}
