#pragma once
#include "TrackedCamera.h"
#include "XrControllers.h"

// Shared controller-to-game basis for the future native weapon attachment and
// firing adapter. Never apply this to a weapon mesh alone.
inline bool ControllerWorldPose(const ControllerPose& hand,const TrackingOrigin& origin,const float* base,float* world){
 if(!hand.active||!hand.valid||!origin.valid)return false;
 XrSpaceLocation check{XR_TYPE_SPACE_LOCATION};check.pose=hand.pose;check.locationFlags=hand.flags;
 if(!XrControllers::Usable(check))return false;
 float rigid[12];if(!OffsetCameraRight(base,0,rigid))return false;
 float norm=0;for(float v:origin.q){if(!std::isfinite(v))return false;norm+=v*v;}
 if(fabsf(norm-1)>.01f)return false;
 float inverseQ[4]{-origin.q[0],-origin.q[1],-origin.q[2],origin.q[3]};
 const auto& q=hand.pose.orientation;float handQ[4]{q.x,q.y,q.z,q.w},relative[4],rotation[9],reference[9];
 MultiplyQ(inverseQ,handQ,relative);QMatrix(relative,rotation);QMatrix(inverseQ,reference);
 const auto& p=hand.pose.position;float position[3]{p.x,p.y,p.z},local[3]{};
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)local[a]+=reference[a*3+b]*(position[b]-origin.p[b]);
 for(float v:local)if(!std::isfinite(v)||fabsf(v)>5)return false;
 float out[12]{};
 for(unsigned a=0;a<3;++a){
  for(unsigned b=0;b<3;++b)for(unsigned c=0;c<3;++c)out[a*4+b]+=base[a*4+c]*rotation[c*3+b];
  out[a*4+3]=base[a*4+3];for(unsigned c=0;c<3;++c)out[a*4+3]+=base[a*4+c]*local[c];
 }
 memcpy(world,out,sizeof(out));return true;
}
