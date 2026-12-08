#pragma once
// Exact Steam26889205 native ABI guards. No game code executes in checks.
namespace NativeAccessory {
struct Binding {uintptr_t rva;const char* signature;unsigned size;void* replacement;void** original;};
inline Binding bindings[]{
 {0x1e4c0e0,"\x40\x53\x48\x83\xec\x20\x48\x8b\x49\x08\x48\x8b\xda\x48\x81\xc1\xb0\x01\x00\x00\x48\x8b\x01\xff",24,reinterpret_cast<void*>(&Position),reinterpret_cast<void**>(&positionOriginal)},
 {0x1e4c0b0,"\x40\x53\x48\x83\xec\x20\x48\x8b\x49\x08\x48\x8b\xda\x48\x81\xc1\xb0\x01\x00\x00\x48\x8b\x01\xff",24,reinterpret_cast<void*>(&Direction),reinterpret_cast<void**>(&directionOriginal)},
 {0x1e4a7c0,"\x40\x53\x48\x83\xec\x20\x48\x8b\x49\x08\x48\x8b\xda\x48\x8b\x01\xff\x90\x08\x06\x00\x00\x48\x8b",24,reinterpret_cast<void*>(&RopeDirection),reinterpret_cast<void**>(&ropeDirectionOriginal)},
 {0x1520cd0,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x40\x48\x8b\x01\x48\x8b\xf2\x48\x8d\x54",24,reinterpret_cast<void*>(&ThrowOrigin),reinterpret_cast<void**>(&throwOriginOriginal)},
 {0x1523c40,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x70\x48\x8b\x01\x48\x8b\xf2\x0f\x29\x74",24,reinterpret_cast<void*>(&ThrowVelocity),reinterpret_cast<void**>(&throwVelocityOriginal)},
 {0x1e4c030,"\x40\x53\x48\x83\xec\x20\x48\x8b\x01\x8b\xda\xff\x90\x70\x04\x00\x00\x8b\xd3\x48\x8b\x08\x4c\x8b",24,reinterpret_cast<void*>(&InputValue),reinterpret_cast<void**>(&inputOriginal)},
 {0x15a2450,"\x40\x55\x56\x57\x48\x8d\xac\x24\x40\xfe\xff\xff\x48\x81\xec\xc0\x02\x00\x00\x48\x8d\xb1\x60\x01",24,reinterpret_cast<void*>(&Throw),reinterpret_cast<void**>(&throwOriginal)},
 {0x1547ad0,"\x40\x53\x48\x81\xec\x40\x01\x00\x00\x33\xd2\x48\x8b\xd9\xe8\x6d\x67\x06\x00\x84\xc0\x0f\x84\xdb",24,reinterpret_cast<void*>(&FirePress),reinterpret_cast<void**>(&firePressOriginal)},
 {0x15a5760,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x40\x0f\xb6\x81\xf8\x00\x00\x00\x41\x0f",24,reinterpret_cast<void*>(&FireSet),reinterpret_cast<void**>(&fireSetOriginal)},
 {0x15bf1b0,"\x41\x56\x48\x81\xec\x80\x01\x00\x00\x44\x0f\x29\x8c\x24\x30\x01\x00\x00\x4c\x8b\xf1\x44\x0f\x28",24,reinterpret_cast<void*>(&FireUpdate),reinterpret_cast<void**>(&fireUpdateOriginal)},
 {0x1543e00,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xec\x50\x0f\x29\x7c\x24\x30\x41\x0f\xb6\xf1",24,reinterpret_cast<void*>(&RopeAction),reinterpret_cast<void**>(&ropeActionOriginal)},
 {0x151fca0,"\x48\x89\x5c\x24\x10\x48\x89\x6c\x24\x18\x56\x57\x41\x56\x48\x83\xec\x60\x48\x8b\x01\x49\x8b\xe8",24,reinterpret_cast<void*>(&KnifeAimHook),reinterpret_cast<void**>(&knifeAimOriginal)},
 {0x15c0e30,"\x48\x89\x5c\x24\x18\x55\x56\x41\x56\x48\x81\xec\xf0\x00\x00\x00\x0f\x29\xbc\x24\xd0\x00\x00\x00",24,reinterpret_cast<void*>(&ThrowUpdate),reinterpret_cast<void**>(&throwUpdateOriginal)},
 {0x15d50e0,"\x40\x57\x48\x81\xec\xe0\x00\x00\x00\x48\x8b\x01\x48\x8b\xf9\xff\x90\x58\x03\x00\x00\x84\xc0\x0f",24,reinterpret_cast<void*>(&RopeQuery),reinterpret_cast<void**>(&ropeQueryOriginal)},
 {0x15cfd00,"\x40\x55\x41\x56\x48\x8d\xac\x24\x88\xfe\xff\xff\x48\x81\xec\x78\x02\x00\x00\x48\x8b\x01\x4c\x8b",24,reinterpret_cast<void*>(&RopeTarget),reinterpret_cast<void**>(&ropeTargetOriginal)},
 {0xf321a0,"\x48\x89\x5c\x24\x08\x57\x48\x81\xec\x80\x00\x00\x00\x48\x8b\xd9\x0f\x29\x74\x24\x70\x0f\xb6\x8c",24,reinterpret_cast<void*>(&RopeLaunchHook),reinterpret_cast<void**>(&ropeLaunchOriginal)},
 {0xf4e630,"\x48\x8b\xc4\x48\x89\x70\x10\x48\x89\x78\x18\x4c\x89\x70\x20\x55\x48\x8d\x68\xb8\x48\x81\xec\x40",24,reinterpret_cast<void*>(&RopeFlightHook),reinterpret_cast<void**>(&ropeFlightOriginal)},
};
inline constexpr const char* ActionSignature="\x48\x89\x5c\x24\x18\x55\x56\x57\x41\x54\x41\x57\x48\x83\xec\x60\x0f\x29\x74\x24\x50\x33\xff\x8b";
inline constexpr const char* RestoreSignature="\x48\x8b\x01\x8b\x91\x28\x36\x00\x00\x48\xff\xa0\x98\x09\x00\x00";
inline void Install(){
 if(!NativeRifle::installed)return;
 const auto g=MotionProbe::gameModule;
 for(const auto& b:bindings)if(memcmp(reinterpret_cast<void*>(g+b.rva),b.signature,b.size)){fprintf(logFile,"Accessory hook signature rejected at %llx\n",b.rva);return;}
 if(memcmp(reinterpret_cast<void*>(g+0x1546640),ActionSignature,24))return;
 if(memcmp(reinterpret_cast<void*>(g+0xfda610),RestoreSignature,16)||Read<uintptr_t>(g+0x2479b40+0x998)!=g+0xfda300||Read<uintptr_t>(g+ThrowVtable+0x448)!=g+0x15c0e30)return;
 if(memcmp(reinterpret_cast<void*>(g+0x1585730),"\x48\x8b\xc4\x53\x55\x56\x57\x48\x83\xec\x68\xf2\x0f\x10\x02\x48\x8b\xea\x48\x8b\x9c\x24\xb8\x00",24)||memcmp(reinterpret_cast<void*>(g+0xfa37a0),"\x80\xb9\xe8\x38\x00\x00\x00\x48\x8b\x05\x32\xc3\x6d\x02\x75\x07\x48\x8b\x81\xb0\x06\x00\x00\x48",24)||Read<uintptr_t>(g+0x2479b40+0x618)!=g+0xfa37a0)return;
 if(memcmp(reinterpret_cast<void*>(g+0x15cff1c),"\xf3\x0f\x10\x80\x60\x2b\x00\x00",8)||Read<unsigned char>(g+0x153fe0f)!=0xe8||g+0x153fe14+Read<int>(g+0x153fe10)!=g+0xf321a0)return;
 if(Read<unsigned char>(g+0x159c9f8)!=0xe8||g+0x159c9fd+Read<int>(g+0x159c9f9)!=g+0x151fca0)return;
 for(auto table:{FireVtable,ThrowVtable,RopeVtable})if(Read<uintptr_t>(g+table+0x368)!=g+0x1e4c0e0||Read<uintptr_t>(g+table+0x370)!=g+0x1e4c0b0||Read<uintptr_t>(g+table+0x478)!=g+0x221700)return;
 if(Read<uintptr_t>(g+FireVtable+0x448)!=g+0x15bf1b0||Read<uintptr_t>(g+FireVtable+0x460)!=g+0x1546640||Read<uintptr_t>(g+RopeVtable+0x448)!=g+0x15ba9c0||Read<uintptr_t>(g+RopeVtable+0x450)!=g+0x15d50e0||Read<uintptr_t>(g+RopeVtable+0x460)!=g+0x1543e00)return;
 unsigned count=0;bool ok=true;for(const auto& b:bindings){if(MH_CreateHook(reinterpret_cast<void*>(g+b.rva),b.replacement,b.original)!=MH_OK){ok=false;break;}++count;}
 if(ok)for(const auto& b:bindings)if(MH_QueueEnableHook(reinterpret_cast<void*>(g+b.rva))!=MH_OK){ok=false;break;}
 if(ok)ok=MH_ApplyQueued()==MH_OK;
 if(!ok){for(unsigned n=0;n<count;++n){MH_DisableHook(reinterpret_cast<void*>(g+bindings[n].rva));MH_RemoveHook(reinterpret_cast<void*>(g+bindings[n].rva));}return;}
 fireAction=reinterpret_cast<ActionFn>(g+0x1546640);
 restorePrimary=reinterpret_cast<VoidFn>(g+0xfda610);
 ropeSet=reinterpret_cast<RopeSetFn>(g+0x1585730);
 previousPlayerDirection=MotionProbe::directionAdapter.load();previousPlayerPosition=MotionProbe::positionAdapter.load();
 MotionProbe::directionAdapter=&PlayerDirection;MotionProbe::positionAdapter=&PlayerPosition;
 NativeRifle::accessoryAdapter=&Transform;NativeRifle::accessoryCurrent=&Current;NativeRifle::accessoryManaged=&ManagedFire;NativeRifle::accessoryCanFire=&FireAllowed;NativeRifle::accessoryUi=&AimForUi;installed=true;
 NativeRifle::accessoryOwnsLeft=&OwnsLeft;
 fprintf(logFile,"Accessory81 installed: native grapple destination sentinel, real forward emission, moving hand/line endpoint and native reach; preparation/handoffs/IK retained\n");
}
}
