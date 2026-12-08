#pragma once
namespace WeaponTypes {
enum class Kind:unsigned {None,Melee,Firearm,Bow,Utility};
struct Type {uintptr_t vtable;Kind kind;};
// Current-build RTTI: every entry has WeaponVis at offset 0 and IControlObject
// at +0x10. The local equipped slot and reciprocal player/FPP guard are required.
inline constexpr Type types[]={{0x273b388,Kind::Melee},{0x273c2b8,Kind::Bow},{0x273d340,Kind::Bow},{0x273e378,Kind::Utility},{0x273f3a0,Kind::Firearm},{0x27402d8,Kind::Firearm},{0x27414d0,Kind::Utility},{0x27434d0,Kind::Utility},{0x2744508,Kind::Utility},{0x2745548,Kind::Melee},{0x27465d0,Kind::Utility}};
inline Kind Classify(uintptr_t vtable,uintptr_t game){for(auto t:types)if(vtable==game+t.vtable)return t.kind;return Kind::None;}
inline bool Ranged(Kind kind){return kind==Kind::Firearm||kind==Kind::Bow;}
}
