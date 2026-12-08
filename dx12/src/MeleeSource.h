#pragma once

// User-approved stage60 extension: OFF at launch, native melee trail geometry.
// Replace query OUTPUTS inside the local native damage transaction, never the
// skeleton/actor or damage values. Grip targets remain reusable by future IK.
namespace MeleeSource {
inline std::atomic<bool> installed{},enabled{};
using DamageFn=uintptr_t(*)(void*,void*,void*,unsigned);inline DamageFn damageOriginal{};
using DamageGate=bool(*)(uintptr_t,uintptr_t,uintptr_t,uintptr_t);inline std::atomic<DamageGate> damageGate{};
using BoneFn=void*(*)(void*,void*,int);inline BoneFn positionOriginal{},matrixOriginal{};
using ResetFn=void(*)(void*);inline ResetFn reset{};
using ResolveFn=void*(*)(void*,uint64_t);inline ResolveFn resolve{};
inline MotionProbe::PositionAdapter previousDirection{};
inline std::atomic<unsigned long long> transactions{},positionCount{},matrixCount{},endCount{},directionCount{},resetCount{},rejected{};
struct Pose {bool valid{};uintptr_t weapon{};float matrix[12]{},center[3]{},tip[3]{},direction[3]{};};
struct Scope {bool owned{},selected{},used{},paired{};uintptr_t player{},fpp{},controller{},hitState{},primary{};int hand{-1},boneHand{-1},bones[4]{-1,-1,-1,-1};Pose poses[2];};
inline thread_local Scope scope;
struct History {uintptr_t player{},controller{},state{},weapon{};int hand{-1};bool used{};float center[3]{};};inline thread_local History history;
struct BoneCache {uintptr_t fpp{},skeleton{};uint64_t handle{};int indices[4]{-1,-1,-1,-1};bool valid{};};inline thread_local BoneCache boneCache;
inline bool ContactPose(const float* holder,const float* grip,const float* first,const float* last,Pose& out){
 out.valid=false;
 float length=0;for(unsigned a=0;a<3;++a){const float d=first[a]-last[a];if(!std::isfinite(d))return false;length+=d*d;}
 if(length<.000001f||length>9.f)return false;
 // These are geometry bounds, not an invented attack reach. A long blade's
 // measured markers replace the claw-only 30cm span; corrupt pivots still fail.
 for(const auto point:{first,last}){float radius=0;for(unsigned a=0;a<3;++a){const float d=point[a]-holder[a*4+3];if(!std::isfinite(d))return false;radius+=d*d;}if(radius>9.f)return false;}
 memcpy(out.matrix,holder,sizeof(out.matrix));float directionLength=0;
 for(unsigned a=0;a<3;++a){out.center[a]=(first[a]+last[a])*.5f;out.direction[a]=-grip[a*4+2];directionLength+=out.direction[a]*out.direction[a];out.matrix[a*4+3]=out.center[a];for(unsigned b=0;b<4;++b)if(!std::isfinite(out.matrix[a*4+b]))return false;}
 if(!std::isfinite(directionLength)||fabsf(directionLength-1)>.01f)return false;
 float firstProjection=0,lastProjection=0;for(unsigned a=0;a<3;++a){firstProjection+=(first[a]-out.center[a])*out.direction[a];lastProjection+=(last[a]-out.center[a])*out.direction[a];}
 for(unsigned a=0;a<3;++a)out.tip[a]=firstProjection>lastProjection?first[a]:last[a];
 out.valid=true;return true;
}
inline bool WeaponPose(const NativeRifle::State& s,Pose& p){
 p={};
 if(!s.valid||!s.holderApplied||s.kind!=WeaponTypes::Kind::Melee||!NativeRifle::ModelIdentity(s)||GetTickCount64()-s.tick>100)return false;
 const auto object=reinterpret_cast<void*>(s.weapon);
 const int first=NativeRifle::elementId(object,"dtrailstart1"),last=NativeRifle::elementId(object,"dtrailend1");
 if(first<0||first>1023||last<0||last>1023||first==last)return false;
 alignas(16) float actual[12],placed[12],a[12],b[12],localA[12],localB[12],worldA[12],worldB[12];
 if(!NativeRifle::Copy(NativeRifle::worldMatrix(object,s.holderIndex),actual,sizeof(actual))||!NativeRifle::Copy(NativeRifle::worldMatrix(object,first),a,sizeof(a))||!NativeRifle::Copy(NativeRifle::worldMatrix(object,last),b,sizeof(b))||!RelativeWeaponMatrix(actual,a,localA)||!RelativeWeaponMatrix(actual,b,localB)||!NativeRifle::PlacedPose(s,placed))return false;
 ComposeWeaponMatrix(placed,localA,worldA);ComposeWeaponMatrix(placed,localB,worldB);float begin[3],finish[3];for(unsigned i=0;i<3;++i){begin[i]=worldA[i*4+3];finish[i]=worldB[i*4+3];}
 p.weapon=s.weapon;return ContactPose(placed,s.hand,begin,finish,p);
}
inline bool BoneIds(uintptr_t fpp,int* indices){
 const auto handle=Read<uint64_t>(fpp+0x90),registry=Read<uintptr_t>(MotionProbe::gameModule+0x34b9360);
 const auto sk=handle&&registry&&resolve?reinterpret_cast<uintptr_t>(resolve(reinterpret_cast<void*>(registry),handle)):0;
 if(Read<uintptr_t>(sk)!=engine+0x1a71710){boneCache={};return false;}
 if(boneCache.valid&&boneCache.fpp==fpp&&boneCache.skeleton==sk&&boneCache.handle==handle){memcpy(indices,boneCache.indices,sizeof(boneCache.indices));return true;}
 boneCache={};const auto count=Read<unsigned>(sk+0x2a8);const auto mesh=Read<uintptr_t>(sk+0x2b0);
 if(!count||count>256||Read<uintptr_t>(mesh)!=engine+0x1bdb3f0)return false;
 const auto entries=Read<uintptr_t>(Read<uintptr_t>(mesh+0x78)+8);if(!entries)return false;
 for(unsigned i=0;i<4;++i)indices[i]=-1;
 for(unsigned i=0;i<count;++i){char name[32]{};if(!NativeRifle::Copy(reinterpret_cast<void*>(Read<uintptr_t>(entries+i*0xd0+0x78)),name,sizeof(name)-1))continue;
  if(!strcmp(name,"r_hand"))indices[0]=i;else if(!strcmp(name,"r_handholder"))indices[1]=i;else if(!strcmp(name,"l_hand"))indices[2]=i;else if(!strcmp(name,"l_handholder"))indices[3]=i;
 }
 if(indices[0]<0||indices[1]<0||indices[2]<0||indices[3]<0)return false;
 boneCache.fpp=fpp;boneCache.skeleton=sk;boneCache.handle=handle;boneCache.valid=true;memcpy(boneCache.indices,indices,sizeof(boneCache.indices));return true;
}
inline bool ResetSweep(uintptr_t hitState){
 // Native reset clears both spatial history and these three scalar times.
 // Keep the exact current progress/window bits, verified at d0d123/d0d147/
 // d0dad2 and 1575560..157556e, so switching poses cannot restart an attack.
 unsigned timing[3];if(!reset||!NativeRifle::Copy(reinterpret_cast<void*>(hitState+0x40),timing,sizeof(timing)))return false;
 reset(reinterpret_cast<void*>(hitState));memcpy(reinterpret_cast<void*>(hitState+0x40),timing,sizeof(timing));++resetCount;return true;
}
inline void ClearHistory(uintptr_t player,uintptr_t controller,uintptr_t hitState){
 if(history.used&&history.player==player&&history.controller==controller&&history.state==hitState)ResetSweep(hitState);
 history={};
}
inline Scope Begin(uintptr_t player,uintptr_t provider,uintptr_t hitState,uintptr_t caller){
 Scope s;const auto game=MotionProbe::gameModule;const auto c=provider>=0x40?provider-0x40:0;
 if((caller!=game+0x15e3098&&caller!=game+0x15e3228)||!MotionProbe::LocalPlayer(player)||Read<uintptr_t>(c)!=game+0x2932978||Read<uintptr_t>(c+8)!=player||hitState!=c+0x41c)return s;
 s.player=player;s.controller=c;s.hitState=hitState;s.fpp=Read<uintptr_t>(player+0x420);s.primary=Read<uintptr_t>(s.fpp+0x888);
 MotionProbe::Frame f;f.player=player;f.fpp=s.fpp;f.weapon=s.primary;
 if(!NativeRifle::Owner(f)||Read<uintptr_t>(s.fpp+0x40)!=player||WeaponTypes::Classify(Read<uintptr_t>(s.primary),game)!=WeaponTypes::Kind::Melee||Read<uintptr_t>(s.primary+0x128)!=s.fpp+0x5b8||Read<uintptr_t>(s.fpp+0x5b8)!=game+0x247c438){ClearHistory(player,c,hitState);return {};}
 const auto secondary=MotionProbe::SecondaryMelee(s.fpp);
 // A malformed paired owner must not silently become a single right weapon.
 if(Read<uintptr_t>(s.primary)==game+0x273b388&&Read<uintptr_t>(s.primary+0x640)&&!secondary){ClearHistory(player,c,hitState);return {};}
 s.owned=true;s.paired=secondary!=0;
 if(!enabled.load()||!MotionProbe::nativeAimEnabled.load()){ClearHistory(player,c,hitState);return s;}
 if(!BoneIds(s.fpp,s.bones)){ClearHistory(player,c,hitState);++rejected;return s;}
 MotionProbe::Frame sampled;{std::lock_guard guard(MotionProbe::mutex);sampled=MotionProbe::latest;}
 NativeRifle::State right;if(NativeRifle::Current(right)&&sampled.gripValid[right.handIndex]&&right.player==player&&right.fpp==s.fpp&&right.weapon==s.primary)WeaponPose(right,s.poses[1]);
 MotionProbe::Frame leftFrame;if(s.paired&&NativeClaw::Frame(leftFrame)){NativeRifle::State left;{std::lock_guard guard(NativeClaw::mutex);left=NativeClaw::state;}if(left.player==player&&left.fpp==s.fpp&&left.weapon==leftFrame.weapon&&left.weapon==secondary)WeaponPose(left,s.poses[0]);}
 return s;
}
inline int Hand(int bone){if(bone<0)return -1;if(bone==scope.bones[0]||bone==scope.bones[1])return 1;if(bone==scope.bones[2]||bone==scope.bones[3])return 0;return -1;}
inline void Select(int bone){
 if(!scope.owned||scope.selected)return;scope.selected=true;scope.boneHand=Hand(bone);
 // Native two-handed sword attacks may query either animated holder. Both
 // refer to the one equipped weapon on the right controller. A real paired
 // weapon keeps independent left/right contact poses, including tracking loss.
 scope.hand=scope.boneHand<0?-1:scope.paired?scope.boneHand:1;scope.used=scope.hand>=0&&scope.poses[scope.hand].valid;
 const auto weapon=scope.used?scope.poses[scope.hand].weapon:0;float jump=0;if(scope.used)for(unsigned a=0;a<3;++a){const auto d=scope.poses[scope.hand].center[a]-history.center[a];jump+=d*d;}
 const bool same=history.player==scope.player&&history.controller==scope.controller&&history.state==scope.hitState;
 // The first tracked query can arrive in the middle of an existing attack.
 // Reset that native history too, so it cannot sweep from the animated arm.
 if((!same&&scope.used)||(same&&(history.used!=scope.used||scope.used&&(history.weapon!=weapon||history.hand!=scope.hand||jump>.5625f))))if(!ResetSweep(scope.hitState)){scope.used=false;++rejected;}
 history={scope.player,scope.controller,scope.hitState,weapon,scope.hand,scope.used};if(scope.used)memcpy(history.center,scope.poses[scope.hand].center,12);else if(enabled.load())++rejected;
}
inline bool Position(uintptr_t object,uintptr_t caller,int bone,void* output){
 if(!output||!scope.owned||object!=scope.fpp+0x50||caller!=MotionProbe::gameModule+0xd15cf9)return false;
 Select(bone);if(!scope.used)return false;memcpy(output,scope.poses[scope.hand].center,12);++positionCount;return true;
}
inline bool Matrix(uintptr_t object,uintptr_t caller,int bone,void* output){
 if(!output||!scope.used||object!=scope.fpp||Hand(bone)!=scope.boneHand||(caller!=MotionProbe::gameModule+0xd15e29&&caller!=MotionProbe::gameModule+0xd15ff9&&caller!=MotionProbe::gameModule+0xd16026))return false;
 memcpy(output,scope.poses[scope.hand].matrix,48);++matrixCount;return true;
}
inline bool End(uintptr_t object,uintptr_t caller,int,void* output){
 if(!output||!scope.used||object!=scope.primary||caller!=MotionProbe::gameModule+0xd15d8e)return false;
 memcpy(output,scope.poses[scope.hand].tip,12);++endCount;return true;
}
inline bool Direction(uintptr_t player,uintptr_t caller,void* output){
 if(previousDirection&&previousDirection(player,caller,output))return true;
 if(!output||!scope.used||player!=scope.player||caller!=MotionProbe::gameModule+0xd15d52)return false;
 memcpy(output,scope.poses[scope.hand].direction,12);++directionCount;return true;
}
inline uintptr_t InvokeDamage(void* player,void* provider,void* state,unsigned flags,uintptr_t caller){
 if(auto gate=damageGate.load(std::memory_order_relaxed))if(gate(reinterpret_cast<uintptr_t>(player),reinterpret_cast<uintptr_t>(provider),reinterpret_cast<uintptr_t>(state),caller))return 0;
 if(!enabled.load(std::memory_order_relaxed)&&!history.used&&!scope.owned)return damageOriginal(player,provider,state,flags);
 const auto previous=scope;scope=Begin(reinterpret_cast<uintptr_t>(player),reinterpret_cast<uintptr_t>(provider),reinterpret_cast<uintptr_t>(state),caller);if(scope.owned)++transactions;
 const auto result=damageOriginal(player,provider,state,flags);scope=previous;return result;
}
inline uintptr_t Damage(void* player,void* provider,void* state,unsigned flags){return InvokeDamage(player,provider,state,flags,reinterpret_cast<uintptr_t>(_ReturnAddress()));}
inline void* FppPosition(void* object,void* output,int bone){const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=positionOriginal(object,output,bone);Position(reinterpret_cast<uintptr_t>(object),caller,bone,output);return result;}
inline void* FppMatrix(void* object,void* output,int bone){const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());auto result=matrixOriginal(object,output,bone);Matrix(reinterpret_cast<uintptr_t>(object),caller,bone,output);return result;}
inline void Toggle(){if(!installed){fprintf(logFile,"Melee damage pilot unavailable; native guards not installed\n");return;}enabled=!enabled.load();fprintf(logFile,"Ctrl+F3 melee damage pilot=%u (F3 attachment required; native trigger attacks; physical swing initiation not implemented)\n",enabled.load());fflush(logFile);}
inline void Report(){fprintf(logFile,"Melee damage pilot installed=%u enabled=%u transactions=%llu positions=%llu matrices=%llu ends=%llu directions=%llu resets=%llu rejected=%llu\n",installed.load(),enabled.load(),transactions.load(),positionCount.load(),matrixCount.load(),endCount.load(),directionCount.load(),resetCount.load(),rejected.load());}
inline bool QueryGuards(uintptr_t game){
 struct Guard{uintptr_t rva;const char* bytes;unsigned size;};
 const Guard guards[]={
 {0x157fca0,"\x40\x53\x48\x83\xec\x20\xf2\x0f\x10\x05\xa2\x0d\x50\x01",14},
 {0x157fd10,"\xc7\x43\x44\x00\x00\x80\xbf\xc7\x43\x48\x00\x00\x80\xbf\xc7\x43\x40\x00\x00\x80\xbf",21},
 {0xd15f73,"\xf3\x44\x0f\x59\x6f\x48",6},{0xd15f97,"\xf3\x0f\x59\x4f\x44",5},{0xd16922,"\x0f\x2f\x77\x40",4},
 {0x1047fef,"\x48\x8b\x51\x40",4},{0x1047f4f,"\x48\x8b\x91\x90\x00\x00\x00",7},
 {0x15e3093,"\xe8\x08\x6b\x79\xff",5},{0x15e3223,"\xe8\x78\x69\x79\xff",5},
 {0xd79cbe,"\xe8\x8d\xbe\xf9\xff",5},{0xd7a10e,"\xe8\xad\xd8\xff\xff",5},
 {0xd15cf5,"\x41\xff\x51\x78",4},{0xd15d4f,"\xff\x50\x50",3},{0xd15d8b,"\xff\x50\x78",3},
 {0xd15e24,"\xe8\x17\x21\x33\x00",5},{0xd15ff4,"\xe8\x47\x1f\x33\x00",5},{0xd16021,"\xe8\x1a\x1f\x33\x00",5}};
 for(auto& g:guards)if(memcmp(reinterpret_cast<void*>(game+g.rva),g.bytes,g.size))return false;
 return true;
}
inline void Install(){
 if(!NativeRifle::installed||!NativeClaw::installed||!MeleeProbe::installed||MeleeProbe::positionAdapter.load())return;
 struct Hook{uintptr_t rva;const char* bytes;unsigned size;void* detour;void** original;};
 Hook hooks[]={
 {0xd79ba0,"\x40\x55\x53\x56\x41\x56\x41\x57\x48\x8d\xac\x24\xa0\xed\xff\xff",16,reinterpret_cast<void*>(&Damage),reinterpret_cast<void**>(&damageOriginal)},
 {0x1047fe0,"\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x50\x48\x8b\xda\x33\xc0",15,reinterpret_cast<void*>(&FppPosition),reinterpret_cast<void**>(&positionOriginal)},
 {0x1047f40,"\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x20\x48\x8b\xda\x33\xc0",15,reinterpret_cast<void*>(&FppMatrix),reinterpret_cast<void**>(&matrixOriginal)}};
 const auto game=MotionProbe::gameModule;
 for(auto& h:hooks)if(memcmp(reinterpret_cast<void*>(game+h.rva),h.bytes,h.size)){fprintf(logFile,"Melee damage pilot signature rejected at %llx\n",h.rva);return;}
 if(!QueryGuards(game)){fprintf(logFile,"Melee damage pilot native query/reset/caller guards rejected\n");return;}
 auto module=GetModuleHandleW(L"engine_x64_rwdi.dll");resolve=reinterpret_cast<ResolveFn>(GetProcAddress(module,"?GetComponentImpl@ComponentsPool@cbs@@QEAAPEAVCBaseObject@2@W4Handle@detail@2@@Z"));
 if(reinterpret_cast<uintptr_t>(resolve)!=engine+0x48cff0||Read<uintptr_t>(engine+0x1bdb3f0+0xa8)!=engine+0x1138200)return;
 reset=reinterpret_cast<ResetFn>(game+0x157fca0);
 previousDirection=MotionProbe::directionAdapter.load();if(previousDirection!=&NativeRifle::BowDirection)return;
 unsigned created=0;bool ok=true;for(auto& h:hooks){if(MH_CreateHook(reinterpret_cast<void*>(game+h.rva),h.detour,h.original)!=MH_OK){ok=false;break;}++created;}
 if(ok)for(auto& h:hooks)if(MH_QueueEnableHook(reinterpret_cast<void*>(game+h.rva))!=MH_OK){ok=false;break;}if(ok)ok=MH_ApplyQueued()==MH_OK;
 if(!ok){for(unsigned i=0;i<created;++i){MH_DisableHook(reinterpret_cast<void*>(game+hooks[i].rva));MH_RemoveHook(reinterpret_cast<void*>(game+hooks[i].rva));}return;}
 MeleeProbe::positionAdapter=&End;MotionProbe::directionAdapter=&Direction;installed=true;fprintf(logFile,"Melee damage pilot installed OFF; Ctrl+F3 comparison toggle; exact local native hit-query sources, native trail markers for single and paired melee weapons\n");
}
}
