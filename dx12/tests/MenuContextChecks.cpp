#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <mutex>
#include <iterator>
#include "MinHook.h"
static FILE* logFile=stdout;
#include "MapPanel.h"
#include "MenuContexts.h"
static void Check(bool v,const char* why){if(!v){fprintf(stderr,"FAIL: %s\n",why);exit(1);}}
static void Ptr(unsigned char* p,uintptr_t v){memcpy(p,&v,8);}
int main(){
 using namespace MenuContexts;enabled=true;module=0;
 for(size_t i=1;i<std::size(menuVtables);++i)Check(menuVtables[i-1]<menuVtables[i],"sorted unique native catalog");
 Check(Classify(0x29ac108)==2&&Classify(0x29ad268)==2,"both native trade controllers covered");
 Check(Classify(0x2983a80)==2&&Classify(0x299da58)==2,"player tabs and pause covered");
 Check(Classify(0x25f8c20)==4,"full-screen tutorial page");
 for(auto vt:{0x2989ff8,0x2950300,0x25e6c58,0x25e70a0,0x29abcc0,0x25f11b8})Check(Classify(vt)==0,"passive HUD/background excluded");
 alignas(16) unsigned char menu[0xa0]{},dialog[0xa0]{},tutorial[0x180]{};
 Ptr(menu,0x29ac108);Ptr(dialog,0x2b39e68);menu[0x98]=dialog[0x98]=1;
 auto a=reinterpret_cast<void*>(1),b=reinterpret_cast<void*>(2),c=reinterpret_cast<void*>(3);
 Observe(a,0,reinterpret_cast<uintptr_t>(menu),2);Observe(b,0,reinterpret_cast<uintptr_t>(menu),2);Refresh();
 Check(activeMenus==1&&(MapPanel::visible&64),"duplicate renderers count one native menu");
 Observe(a,0,0,0);Refresh();Check(activeMenus==1,"destroying one renderer preserves another owner");
 Observe(c,0,reinterpret_cast<uintptr_t>(dialog),2);menu[0x98]=0;Refresh();Check(activeMenus==1&&(MapPanel::visible&64),"child dialog keeps panel through parent hide");
 MapPanel::visible.fetch_or(4);dialog[0x98]=0;Refresh();Check(MapPanel::visible==4,"native hide clears global panel and preserves named panel");
 menu[0x98]=1;Ptr(menu,0x1234);Refresh();Check(activeMenus==0,"changed/dead native identity rejected");
 Observe(b,reinterpret_cast<uintptr_t>(tutorial),0x1234,4);float opacity=1;memcpy(tutorial+0x14c,&opacity,4);tutorial[0x16b]=4;Refresh();
 Check(activeTutorials==1&&(MapPanel::visible&128),"visible tutorial uses separate panel state");
 opacity=0;memcpy(tutorial+0x14c,&opacity,4);Refresh();Check(activeTutorials==0&&MapPanel::visible==4,"faded tutorial releases panel");
 opacity=1;memcpy(tutorial+0x14c,&opacity,4);tutorial[0x16b]=0;Refresh();Check(activeTutorials==0,"inherited hidden tutorial rejected");
 Observe(b,0,0,0);Observe(c,0,0,0);MapPanel::visible=0;Refresh();Check(observations==0&&MapPanel::visible==0,"destruction/rebinding returns to gameplay");
 Check(!MenuShown(1)&&!TutorialShown(1),"released/invalid weak pointers safely rejected");
 puts("PASS native menu/dialog identity and lifetime, overlaps, passive HUD exclusion, tutorial visibility/opacity, owner teardown and gameplay return");
}
