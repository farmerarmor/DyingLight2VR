#pragma once
#include "TrackedCamera.h"

// Level the GAME basis, before either eye or a controller is composed into it.
// Physical headset pitch/roll remain in the XR pose. The native camera snapshot
// is kept separately for exact restoration after the existing stereo pair.
struct TrackingBasis {float inverse[12]{};TrackingOrigin origin{};};
inline bool LevelTrackingCamera(const float* native,float* out){
 float level[12];if(!OffsetCameraRight(native,0,level))return false;
 float x=native[2],z=native[10],length=std::sqrt(x*x+z*z);
 // Looking exactly up/down has no forward azimuth. Camera right still defines
 // a finite heading; do not normalize an almost-zero forward projection.
 if(length<.001f){x=-native[8];z=native[0];length=std::sqrt(x*x+z*z);}
 if(!std::isfinite(length)||length<.001f)return false;
 x/=length;z/=length;
 level[0]=z;level[1]=0;level[2]=x;
 level[4]=0;level[5]=1;level[6]=0;
 level[8]=-x;level[9]=0;level[10]=z;
 memcpy(out,level,sizeof(level));return true;
}
inline bool MakeTrackingBasis(const float* native,const TrackingOrigin& rawOrigin,bool horizon,TrackingBasis& out){
 TrackingBasis next;next.origin=rawOrigin;
 if(!horizon){memcpy(next.inverse,native,sizeof(next.inverse));out=next;return true;}
 if(!rawOrigin.valid)return false;
 float norm=0;for(float v:rawOrigin.q){if(!std::isfinite(v))return false;norm+=v*v;}
 if(std::fabs(norm-1)>.01f)return false;
 for(float v:rawOrigin.p)if(!std::isfinite(v))return false;
 if(!LevelTrackingCamera(native,next.inverse))return false;
 float rotation[9],reference[12]{},level[12];QMatrix(rawOrigin.q,rotation);
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)reference[a*4+b]=rotation[a*3+b];
 if(!LevelTrackingCamera(reference,level))return false;
 const float halfYaw=.5f*std::atan2(level[2],level[10]);
 next.origin.q[0]=next.origin.q[2]=0;
 next.origin.q[1]=std::sin(halfYaw);next.origin.q[3]=std::cos(halfYaw);
 out=next;return true;
}
