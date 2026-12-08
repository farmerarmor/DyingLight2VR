#include "HorizonTracking.h"
#include "ControllerAim.h"
#include "CrosshairProjection.h"
#include "MarkerProjection.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
static void Check(bool v,const char* why){if(!v){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Near(float a,float b){if(!std::isfinite(a)||!std::isfinite(b)||std::fabs(a-b)>.00015f){fprintf(stderr,"FAIL actual %.7f expected %.7f\n",a,b);exit(1);}}
static void Same(const float* a,const float* b,unsigned n=12){for(unsigned i=0;i<n;++i)Near(a[i],b[i]);}
// Analytic Y*X*Z matrix, independent of production quaternion conversion.
static void Pose(float yaw,float pitch,float roll,float* m){
 const float cy=cosf(yaw),sy=sinf(yaw),cp=cosf(pitch),sp=sinf(pitch),cr=cosf(roll),sr=sinf(roll);
 const float expected[]{cy*cr+sy*sp*sr,-cy*sr+sy*sp*cr,sy*cp,12,cp*sr,cp*cr,-sp,4,-sy*cr+cy*sp*sr,sy*sr+cy*sp*cr,cy*cp,-7};
 memcpy(m,expected,sizeof(expected));
}
static void Quaternion(float yaw,float pitch,float roll,float* q){
 const float cy=cosf(yaw/2),sy=sinf(yaw/2),cp=cosf(pitch/2),sp=sinf(pitch/2),cr=cosf(roll/2),sr=sinf(roll/2);
 q[0]=cy*sp*cr+sy*cp*sr;q[1]=sy*cp*cr-cy*sp*sr;q[2]=cy*cp*sr-sy*sp*cr;q[3]=cy*cp*cr+sy*sp*sr;
}
int main(){
 const float projection[]{1.1f,0,.1f,0,0,1.8f,-.08f,0,0,0,-1,-.05f,0,0,-1,0};
 TrackingOrigin raw;raw.valid=true;raw.p[0]=.4f;raw.p[1]=1.7f;raw.p[2]=-.2f;
 Quaternion(.6f,.2f,-.3f,raw.q);const auto rawBefore=raw;
 TrackedEye eyes[2]{};for(auto& e:eyes){Quaternion(1.f,.35f,.45f,e.quaternion);e.fov[0]=-.9f;e.fov[1]=.7f;e.fov[2]=.8f;e.fov[3]=-.6f;for(unsigned a=0;a<3;++a)e.position[a]=raw.p[a];}
 float hmd[12];Pose(1.f,.35f,.45f,hmd);
 for(unsigned h=0;h<2;++h)for(unsigned a=0;a<3;++a)eyes[h].position[a]+=(h?.032f:-.032f)*hmd[a*4];
 for(float yaw:{-3.f,-1.f,0.f,.8f,3.1f})for(float pitch:{-1.4f,0.f,1.4f})for(float roll:{-2.f,0.f,2.f}){
  float native[12],expectedBase[12];Pose(yaw,pitch,roll,native);Pose(yaw,0,0,expectedBase);float nativeBefore[12];memcpy(nativeBefore,native,48);
  TrackingBasis basis;Check(MakeTrackingBasis(native,raw,true,basis),"F3 basis accepted");Same(basis.inverse,expectedBase);
  Near(basis.origin.q[0],0);Near(basis.origin.q[2],0);Near(basis.origin.q[1],sinf(.3f));Near(basis.origin.q[3],cosf(.3f));Same(basis.origin.p,raw.p,3);
  float left[12],right[12],p[16],expectedHead[12];Pose(yaw+.4f,.35f,.45f,expectedHead);
  Check(MakeTrackedCamera(basis.inverse,projection,eyes[0],basis.origin,left,p)&&MakeTrackedCamera(basis.inverse,projection,eyes[1],basis.origin,right,p),"paired native eye composition");
  for(unsigned a=0;a<3;++a){
   for(unsigned b=0;b<3;++b)Near(left[a*4+b],expectedHead[a*4+b]);
   Near(right[a*4+3]-left[a*4+3],.064f*expectedHead[a*4]);
   Near((left[a*4+3]+right[a*4+3])*.5f,native[a*4+3]);
  }
  for(unsigned i=0;i<16;++i)if(i!=0&&i!=2&&i!=5&&i!=6)Near(p[i],projection[i]);
  for(unsigned h=0;h<2;++h){
   ControllerPose hand;hand.active=hand.valid=true;hand.flags=XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
   hand.pose.orientation={eyes[h].quaternion[0],eyes[h].quaternion[1],eyes[h].quaternion[2],eyes[h].quaternion[3]};hand.pose.position={eyes[h].position[0],eyes[h].position[1],eyes[h].position[2]};
   float world[12];Check(ControllerWorldPose(hand,basis.origin,basis.inverse,world),"shared hand basis");Same(world,h?right:left);
  }
  // Off-mode is the existing88 camera/controller path, including full recenter.
  TrackingBasis off;Check(MakeTrackingBasis(native,raw,false,off),"F3 off bypass");Check(memcmp(off.inverse,native,48)==0&&memcmp(&off.origin,&raw,sizeof(raw))==0,"byte-exact off reference");
  float old[12],offEye[12],unused[16];Check(MakeTrackedCamera(native,projection,eyes[0],raw,old,unused)&&MakeTrackedCamera(off.inverse,projection,eyes[0],off.origin,offEye,p),"old/new off camera");Same(old,offEye);
  Check(memcmp(nativeBefore,native,48)==0&&memcmp(&rawBefore,&raw,sizeof(raw))==0,"native restoration snapshot and saved origin unchanged");
 }
 // Recenter while tilted retains actual HMD pitch/roll; no permanent world bank.
 float native[12],expected[12],out[12],p[16];Pose(.8f,-.7f,.5f,native);TrackingBasis basis;Check(MakeTrackingBasis(native,raw,true,basis),"tilted recenter basis");
 TrackedEye center=eyes[0];memcpy(center.quaternion,raw.q,16);memcpy(center.position,raw.p,12);
 Check(MakeTrackedCamera(basis.inverse,projection,center,basis.origin,out,p),"recentered view");Pose(.8f,.2f,-.3f,expected);Same(out,expected);
 center.quaternion[0]=center.quaternion[1]=center.quaternion[2]=0;center.quaternion[3]=1;
 center.position[0]=raw.p[0]+.2f;center.position[1]=raw.p[1]+.3f;center.position[2]=raw.p[2]-.4f;
 Check(MakeTrackedCamera(basis.inverse,projection,center,basis.origin,out,p),"world-up head translation");Near(out[7],4.3f);Near(out[3],12+cosf(.2f)*.2f+sinf(.2f)*-.4f);Near(out[11],-7-sinf(.2f)*.2f+cosf(.2f)*-.4f);
 // Reticle direction and marker transform use the same level game basis.
 float ui[16],clip[16],local[3]{.2f,.15f,-1},length=sqrtf(1+.2f*.2f+.15f*.15f);for(auto& v:local)v/=length;
 Check(MakeUiClipTransform(eyes,0,ui)&&MakeAimUiClip(eyes,0,basis.origin,ui,clip,local),"reticle accepts latched yaw reference");
 float eye[12],unused[16],direction[3]{},inEye[3]{};Check(MakeTrackedCamera(basis.inverse,projection,eyes[0],basis.origin,eye,unused),"reticle camera");
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)direction[a]+=basis.inverse[a*4+b]*local[b];
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)inEye[a]+=eye[b*4+a]*direction[b];
 Near(clip[3]/clip[15],(p[0]*inEye[0]+p[2]*inEye[2])/-inEye[2]);
 Near(clip[7]/clip[15],(p[5]*inEye[1]+p[6]*inEye[2])/-inEye[2]);
 float marker[3]{13,4,-16},point[3];Check(MarkerProjection::Point(marker,eye,native,projection,16.f/9.f,point),"marker conversion retains tilted native projection");
 for(float pitch:{-1.570796327f,1.570796327f}){Pose(.7f,pitch,0,native);float level[12];Check(LevelTrackingCamera(native,level),"vertical fallback finite");Pose(.7f,0,0,expected);Same(level,expected);}
 // Failed computation must not publish half of a new basis.
 TrackingBasis sentinel=basis;auto fail=[&](const float* n,const TrackingOrigin& o){Check(!MakeTrackingBasis(n,o,true,basis),"invalid basis rejected");Check(memcmp(&basis,&sentinel,sizeof(basis))==0,"failure leaves output unchanged");};
 Pose(0,0,0,native);native[0]=2;fail(native,raw);Pose(0,0,0,native);native[3]=std::numeric_limits<float>::quiet_NaN();fail(native,raw);Pose(0,0,0,native);
 auto invalid=raw;invalid.valid=false;fail(native,invalid);invalid=raw;invalid.q[3]=5;fail(native,invalid);invalid=raw;invalid.p[1]=std::numeric_limits<float>::infinity();fail(native,invalid);
 puts("PASS Stage89 F3 horizon: native yaw/position retained across pitch/roll; full HMD tilt and tilted recenter; shared stereo IPD/controller/reticle/marker basis; F3-off byte bypass; vertical fallback and invalid-input isolation");
}
