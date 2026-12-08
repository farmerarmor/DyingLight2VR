#pragma once

// The native AntiFovScale property reaches both current/previous first-person
// material constants. Scaling eye-space x/y there deforms a stationary tracked
// object as the eye moves. Use the normal eye projection for the local FPP view.
namespace FirstPersonProjection {
inline std::atomic<bool> enabled{true},installed{};
inline std::atomic<unsigned long long> corrected{};
using PropertyFn=bool(*)(void*,unsigned,void*);
inline PropertyFn original{};
inline constexpr uintptr_t functionRva=0xd53360,tableRva=0xd53dec,branchRva=0xd53d1c;
inline constexpr unsigned antiFovProperty=0x37;
inline constexpr unsigned char signature[]{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18};
inline constexpr unsigned char branchSignature[]{0x80,0x3d,0x43,0xbe,0x92,0x02,0x00,0x0f,0x85,0xb6,0xf7,0xff,0xff,0xf3,0x0f,0x10,0x87,0xb8,0x11,0x00,0x00,0xb0,0x01,0xc7,0x03,0x01,0x00,0x00,0x00,0xf3,0x0f,0x11,0x43,0x04};
inline bool LocalView(uintptr_t view){
 const auto game=MotionProbe::gameModule;
 if(!view||!game||Read<uintptr_t>(view)!=game+0x247c3b0)return false;
 const auto fpp=view-0x5b0;
 if(Read<uintptr_t>(fpp)!=game+0x247b848)return false;
 const auto player=Read<uintptr_t>(fpp+0x40);
 return MotionProbe::LocalPlayer(player)&&Read<uintptr_t>(player+0x420)==fpp;
}
inline bool Property(void* view,unsigned property,void* output){
 const bool result=original(view,property,output);
 if(!result||property!=antiFovProperty||!output||!enabled.load(std::memory_order_relaxed)||!stereoEnabled.load()||!vrRequested.load()||MapPanel::visible.load()||!LocalView(reinterpret_cast<uintptr_t>(view)))return result;
 const auto value=reinterpret_cast<uintptr_t>(output);
 const auto scale=Read<float>(value+4);
 if(Read<unsigned>(value)!=1||!std::isfinite(scale)||scale<=0)return result;
 const float normal=1;memcpy(static_cast<char*>(output)+4,&normal,sizeof(normal));++corrected;
 return result;
}
inline void Install(){
 const auto game=MotionProbe::gameModule;if(!game)return;
 if(Read<uintptr_t>(game+0x247c3b0+0x70)!=game+functionRva||Read<unsigned>(game+tableRva+antiFovProperty*4)!=branchRva||memcmp(reinterpret_cast<void*>(game+functionRva),signature,sizeof(signature))||memcmp(reinterpret_cast<void*>(game+branchRva),branchSignature,sizeof(branchSignature))){fprintf(logFile,"First-person projection guard rejected; native value retained\n");return;}
 auto address=reinterpret_cast<void*>(game+functionRva);
 if(MH_CreateHook(address,reinterpret_cast<void*>(&Property),reinterpret_cast<void**>(&original))!=MH_OK)return;
 if(MH_EnableHook(address)!=MH_OK){MH_RemoveHook(address);return;}
 installed=true;fprintf(logFile,"First-person projection installed: local AntiFovScale=1 in VR; F11 comparison toggle\n");
}
inline void Toggle(){enabled=!enabled.load();fprintf(logFile,"F11 first-person projection correction=%u (native property refresh)\n",enabled.load());fflush(logFile);}
inline void Report(){fprintf(logFile,"First-person projection installed=%u enabled=%u corrected=%llu\n",installed.load(),enabled.load(),corrected.load());}
}
