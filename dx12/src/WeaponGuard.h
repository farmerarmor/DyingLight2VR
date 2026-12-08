#pragma once
#include "ArmIkMath.h"
#include "ModOptions.h"
// A tracked guard posture feeds the game's existing block action. Native
// stamina, directional hit resolution and unblockable attacks remain native.
namespace WeaponGuard {
inline bool NearHead(const ArmIkMath::M& head,ArmIkMath::V hand,bool previous){
 using namespace ArmIkMath;M rigid;if(!Rigid(head,rigid)||!Finite(hand))return false;
 const float limit=ModOptions::Get(previous?ModOptions::Key::BlockExit:ModOptions::Key::BlockEnter)/100.f;return Length(hand-Pos(rigid))<=limit;
}
inline bool Pose(const ArmIkMath::M& head,ArmIkMath::V first,ArmIkMath::V last,bool previous){
 using namespace ArmIkMath;M rigid;if(!Rigid(head,rigid)||!Finite(first)||!Finite(last))return false;
 const M inv=InverseRigid(rigid);M point=Identity();Position(point,first);const V a=Pos(Compose(inv,point));Position(point,last);const V b=Pos(Compose(inv,point)),axis=b-a;
 const float length=Length(axis);if(length<.05f||length>3.f||fabsf(axis.z)/length>(previous?.8f:.65f))return false;
 const V chest{0,-.32f,-.35f};const float t=std::clamp(Dot(chest-a,axis)/Dot(axis,axis),0.f,1.f);const V nearest=a+axis*t;
 return fabsf(nearest.x)<(previous?.85f:.70f)&&nearest.y>(previous?-.90f:-.75f)&&nearest.y<(previous?.35f:.20f)&&nearest.z<-(previous?.03f:.08f)&&nearest.z>-(previous?1.1f:.95f);
}
}
