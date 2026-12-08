#pragma once
#include "ControllerGamepad.h"
#include "MinHook.h"
#include <mutex>
#include <cwchar>

// Detour only the engine's three XINPUT1_3 import thunks. The trampoline reads
// the current IAT entry on every call, retaining late overlay replacements.
// Other modules' XInput calls are untouched. Real gamepad state is merged.
namespace XInputBridge {
using StateFn=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);inline StateFn stateOriginal{};
using CapsFn=DWORD(WINAPI*)(DWORD,DWORD,XINPUT_CAPABILITIES*);inline CapsFn capsOriginal{};
using SetFn=DWORD(WINAPI*)(DWORD,XINPUT_VIBRATION*);inline SetFn setOriginal{};
using InputProvider=void(*)(ControllerButtons&,bool&,bool&);inline InputProvider provider{};using Suppressor=bool(*)();inline Suppressor suppress{};
inline std::mutex mutex;inline ControllerGamepad mapper;
inline XINPUT_GAMEPAD previous{};inline DWORD packet=1;
inline std::atomic<bool> installed{};inline std::atomic<unsigned long long> polls{},inputs{};
inline DWORD WINAPI State(DWORD index,XINPUT_STATE* output){
 const auto result=stateOriginal(index,output);
 if(index||!output||(result!=ERROR_SUCCESS&&result!=ERROR_DEVICE_NOT_CONNECTED))return result;
 ControllerButtons buttons;bool focused=false,vr=false;if(provider)provider(buttons,focused,vr);
 std::lock_guard guard(mutex);++polls;
 const bool blocked=suppress&&suppress();if(blocked)mapper.Reset();
 const auto virtualPad=blocked?XINPUT_GAMEPAD{}:mapper.Update(buttons,focused,vr,ControllerMilliseconds());
 const XINPUT_GAMEPAD neutral{};if(memcmp(&virtualPad,&neutral,sizeof(virtualPad)))++inputs;
 auto gamepad=!blocked&&result==ERROR_SUCCESS?output->Gamepad:XINPUT_GAMEPAD{};ControllerGamepad::Merge(gamepad,virtualPad);
 if(memcmp(&gamepad,&previous,sizeof(gamepad))){previous=gamepad;++packet;}
 output->Gamepad=gamepad;output->dwPacketNumber=packet;return ERROR_SUCCESS;
}
inline DWORD WINAPI Caps(DWORD index,DWORD flags,XINPUT_CAPABILITIES* output){
 const auto result=capsOriginal(index,flags,output);
 if(index||!output||result!=ERROR_DEVICE_NOT_CONNECTED)return result;
 *output={};output->Type=XINPUT_DEVTYPE_GAMEPAD;output->SubType=XINPUT_DEVSUBTYPE_GAMEPAD;
 output->Gamepad.wButtons=0xf3ff;output->Gamepad.bLeftTrigger=output->Gamepad.bRightTrigger=255;
 output->Gamepad.sThumbLX=output->Gamepad.sThumbLY=output->Gamepad.sThumbRX=output->Gamepad.sThumbRY=32767;return ERROR_SUCCESS;
}
inline DWORD WINAPI Set(DWORD index,XINPUT_VIBRATION* vibration){
 const auto result=setOriginal(index,vibration);return !index&&vibration&&result==ERROR_DEVICE_NOT_CONNECTED?ERROR_SUCCESS:result;
}
inline bool ExistingWrapper(void* address,void* native){
 if(address==native)return true;
 HMODULE owner{};if(!address||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(address),&owner))return false;
 wchar_t path[MAX_PATH]{};auto length=GetModuleFileNameW(owner,path,MAX_PATH);if(!length||length>=MAX_PATH)return false;auto name=wcsrchr(path,L'\\');name=name?name+1:path;
 if(_wcsicmp(name,L"EOSOVH-Win64-Shipping.dll")&&_wcsicmp(name,L"gameoverlayrenderer64.dll"))return false;
 MEMORY_BASIC_INFORMATION page{};if(!VirtualQuery(address,&page,sizeof(page))||page.Type!=MEM_IMAGE)return false;
 return (page.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))!=0;
}
inline void Install(){
 if(installed.load())return;
 auto module=GetModuleHandleW(L"XINPUT1_3.dll");if(!module)return;
 struct Entry {uintptr_t thunk,slot;const char* signature;void* native;void* replacement;void* original{};};
 Entry entries[]={
  {0x1941fc1,0x19b0048,"\xff\x25\x81\xe0\x06\x00",reinterpret_cast<void*>(GetProcAddress(module,"XInputGetState")),reinterpret_cast<void*>(&State)},
  {0x1941fcd,0x19b0040,"\xff\x25\x6d\xe0\x06\x00",reinterpret_cast<void*>(GetProcAddress(module,"XInputGetCapabilities")),reinterpret_cast<void*>(&Caps)},
  {0x1941fc7,0x19b0038,"\xff\x25\x6b\xe0\x06\x00",reinterpret_cast<void*>(GetProcAddress(module,"XInputSetState")),reinterpret_cast<void*>(&Set)}};
 // Validate the entire group before creating hooks. Never take ownership of
 // the IAT: EOS/Steam may change those pointers after this installation.
 for(const auto& e:entries){
  unsigned char code[6]{};SIZE_T n{};
  if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(engine+e.thunk),code,sizeof(code),&n)||n!=sizeof(code)||memcmp(code,e.signature,sizeof(code))||engine+e.thunk+6+Read<int32_t>(engine+e.thunk+2)!=engine+e.slot||!e.native||!ExistingWrapper(Read<void*>(engine+e.slot),e.native)){
   fprintf(logFile,"XInput engine thunk/import guard rejected at %llx\n",e.thunk);return;
  }
 }
 unsigned created=0;MH_STATUS status=MH_OK;
 for(auto& e:entries){status=MH_CreateHook(reinterpret_cast<void*>(engine+e.thunk),e.replacement,&e.original);if(status!=MH_OK)break;++created;}
 if(created==std::size(entries)){
  stateOriginal=reinterpret_cast<StateFn>(entries[0].original);capsOriginal=reinterpret_cast<CapsFn>(entries[1].original);setOriginal=reinterpret_cast<SetFn>(entries[2].original);
  for(const auto& e:entries){status=MH_QueueEnableHook(reinterpret_cast<void*>(engine+e.thunk));if(status!=MH_OK)break;}
  if(status==MH_OK)status=MH_ApplyQueued();
 }
 if(created!=std::size(entries)||status!=MH_OK){
  for(unsigned i=0;i<created;++i)MH_RemoveHook(reinterpret_cast<void*>(engine+entries[i].thunk));
  stateOriginal=nullptr;capsOriginal=nullptr;setOriginal=nullptr;
  fprintf(logFile,"XInput engine thunk hooks failed status=%d; controller buttons unavailable\n",status);return;
 }
 installed=true;fprintf(logFile,"VR Xbox controls installed through engine thunks (dynamic overlay forwarding): ABXY, sticks/clicks, triggers, grips=LB/RB; B+leftstick=Dpad; leftmenu tap=View hold1s=Start\n");
}
inline void Report(){fprintf(logFile,"VR gamepad installed=%u polls=%llu activePolls=%llu\n",installed.load(),polls.load(),inputs.load());}
}
