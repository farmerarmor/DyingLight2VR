#pragma once
#include <cmath>
#include <cstring>
#include <algorithm>

// Pure rigid-pose / analytic clavicle-and-two-bone math. No native state.
namespace ArmIkMath {
struct V {float x{},y{},z{};V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}V operator*(float s)const{return {x*s,y*s,z*s};}};
inline float Dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V Cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float Length(V a){return sqrtf(Dot(a,a));}
inline bool Finite(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline V Unit(V v,V fallback={1,0,0}){const float n=Length(v);return std::isfinite(n)&&n>.00001f?v*(1/n):fallback;}
struct alignas(16) M {float v[12]{};};static_assert(sizeof(M)==48&&alignof(M)==16);
inline V Pos(const M& m){return {m.v[3],m.v[7],m.v[11]};}
inline void Position(M& m,V p){m.v[3]=p.x;m.v[7]=p.y;m.v[11]=p.z;}
inline V Column(const M& m,unsigned c){return {m.v[c],m.v[4+c],m.v[8+c]};}
inline void SetColumn(M& m,unsigned c,V p){m.v[c]=p.x;m.v[4+c]=p.y;m.v[8+c]=p.z;}
inline M Identity(){M m;m.v[0]=m.v[5]=m.v[10]=1;return m;}
inline M Compose(const M& a,const M& b){M m;for(unsigned r=0;r<3;++r){for(unsigned c=0;c<3;++c)for(unsigned k=0;k<3;++k)m.v[r*4+c]+=a.v[r*4+k]*b.v[k*4+c];m.v[r*4+3]=a.v[r*4+3];for(unsigned k=0;k<3;++k)m.v[r*4+3]+=a.v[r*4+k]*b.v[k*4+3];}return m;}
inline bool Rigid(const M& input,M& output,float scale=1){
 if(!Finite(Pos(input))||!std::isfinite(scale)||scale<.5f||scale>1.5f)return false;output=input;
 V cols[3];for(unsigned c=0;c<3;++c){cols[c]=Column(input,c);const float n=Length(cols[c]);if(!std::isfinite(n)||n<.5f||n>1.5f)return false;cols[c]=cols[c]*(1/n);}
 if(fabsf(Dot(cols[0],cols[1]))>.02f||fabsf(Dot(cols[0],cols[2]))>.02f||fabsf(Dot(cols[1],cols[2]))>.02f||Dot(Cross(cols[0],cols[1]),cols[2])<.98f)return false;
 for(unsigned c=0;c<3;++c)SetColumn(output,c,cols[c]*scale);return true;
}
inline bool Normalize(const M& m,M& out){M unit=m;for(unsigned c=0;c<3;++c){const V v=Column(m,c);const float n=Length(v);if(!std::isfinite(n)||n<.00001f||n>100)return false;SetColumn(unit,c,v*(1/n));}return Rigid(unit,out);}
inline M InverseRigid(const M& m){M out;for(unsigned r=0;r<3;++r){for(unsigned c=0;c<3;++c)out.v[r*4+c]=m.v[c*4+r];for(unsigned c=0;c<3;++c)out.v[r*4+3]-=out.v[r*4+c]*m.v[c*4+3];}return out;}
inline bool Inverse(const M& m,M& out){M check;if(!Normalize(m,check))return false;out={};for(unsigned r=0;r<3;++r){const auto col=Column(m,r);const float squared=Dot(col,col);for(unsigned c=0;c<3;++c)out.v[r*4+c]=m.v[c*4+r]/squared;for(unsigned c=0;c<3;++c)out.v[r*4+3]-=out.v[r*4+c]*m.v[c*4+3];}return true;}
inline V Rotate(V p,V from,V to){
 from=Unit(from);to=Unit(to);const float d=std::clamp(Dot(from,to),-1.f,1.f);V cross=Cross(from,to);
 if(d<-.9999f){const V axis=Unit(Cross(from,fabsf(from.y)<.8f?V{0,1,0}:V{1,0,0}));return axis*(2*Dot(axis,p))-p;}
 return p+Cross(cross,p)+Cross(cross,Cross(cross,p))*(1/(1+d));
}
inline M Swing(const M& m,V from,V to,V position){M out=m;for(unsigned c=0;c<3;++c)SetColumn(out,c,Rotate(Column(m,c),from,to));Position(out,position);return out;}
inline M FrameSwing(const M& m,V from,V to,V fromNormal,V toNormal,V position){
 from=Unit(from);to=Unit(to);fromNormal=Unit(fromNormal-from*Dot(fromNormal,from),Unit(Cross(from,Column(m,1))));toNormal=Unit(toNormal-to*Dot(toNormal,to),Unit(Cross(to,Column(m,1))));
 const V crossFrom=Cross(from,fromNormal),crossTo=Cross(to,toNormal);M out=m;
 for(unsigned c=0;c<3;++c){const V p=Column(m,c);SetColumn(out,c,to*Dot(p,from)+toNormal*Dot(p,fromNormal)+crossTo*Dot(p,crossFrom));}Position(out,position);return out;
}
inline float AxialTwist(const M& neutral,const M& desired,V axis){
 M a,b;if(!Normalize(neutral,a)||!Normalize(desired,b))return 0;Position(a,{});Position(b,{});const auto d=Compose(b,InverseRigid(a));float x,y,z,w;const float trace=d.v[0]+d.v[5]+d.v[10];
 if(trace>0){const float s=2*sqrtf(trace+1);w=.25f*s;x=(d.v[9]-d.v[6])/s;y=(d.v[2]-d.v[8])/s;z=(d.v[4]-d.v[1])/s;}
 else if(d.v[0]>d.v[5]&&d.v[0]>d.v[10]){const float s=2*sqrtf(fmaxf(.000001f,1+d.v[0]-d.v[5]-d.v[10]));w=(d.v[9]-d.v[6])/s;x=.25f*s;y=(d.v[1]+d.v[4])/s;z=(d.v[2]+d.v[8])/s;}
 else if(d.v[5]>d.v[10]){const float s=2*sqrtf(fmaxf(.000001f,1+d.v[5]-d.v[0]-d.v[10]));w=(d.v[2]-d.v[8])/s;x=(d.v[1]+d.v[4])/s;y=.25f*s;z=(d.v[6]+d.v[9])/s;}
 else{const float s=2*sqrtf(fmaxf(.000001f,1+d.v[10]-d.v[0]-d.v[5]));w=(d.v[4]-d.v[1])/s;x=(d.v[2]+d.v[8])/s;y=(d.v[6]+d.v[9])/s;z=.25f*s;}
 const float projected=Dot({x,y,z},Unit(axis));return w*w+projected*projected>.000001f?2*atan2f(projected,w):0;
}
inline M Twist(const M& m,V axis,float angle){axis=Unit(axis);M out=m;const float c=cosf(angle),s=sinf(angle);for(unsigned i=0;i<3;++i){const V p=Column(m,i);SetColumn(out,i,p*c+Cross(axis,p)*s+axis*(Dot(axis,p)*(1-c)));}return out;}
inline float ContinuousTwist(float principal,float previous,bool valid){
 if(!std::isfinite(principal))return valid&&std::isfinite(previous)?previous:0;
 if(!valid||!std::isfinite(previous))return std::remainder(principal,6.28318530718f);
 return previous+std::remainder(principal-previous,6.28318530718f);
}
struct Result {M clavicle,upper,forearm,wrist;V bend{};float error{};bool clamped{},valid{};};
inline bool Solve(const M* chain,const M& target,V pole,Result& out,const V* previousBend=nullptr){
 out={};for(unsigned i=0;i<4;++i){M check;if(!Rigid(chain[i],check))return false;}M wanted;if(!Rigid(target,wanted,Length(Column(chain[3],0))))return false;
 const V c=Pos(chain[0]),s=Pos(chain[1]),e=Pos(chain[2]),w=Pos(chain[3]),t=Pos(wanted);
 const float clav=Length(s-c),upper=Length(e-s),fore=Length(w-e);
 if(clav<.03f||clav>.4f||upper<.12f||upper>.65f||fore<.12f||fore>.65f||!Finite(pole)||Length(t-c)>3)return false;
 V shoulder=s;const float maximum=upper+fore-.004f;const V aim=Unit(t-c);
 if(Length(t-s)>maximum&&Length(t-c)>.00001f){
  const float d=Length(t-c),required=std::clamp((d*d+clav*clav-maximum*maximum)/(2*d*clav),-1.f,1.f);
  const V native=Unit(s-c),plane=Unit(native-aim*Dot(native,aim),Unit(Cross(aim,{0,1,0})));
  V direction=aim*required+plane*sqrtf(fmaxf(0,1-required*required));
  // Bound clavicle roll relative to the native shoulder rather than dragging
  // the torso toward a controller behind the body.
  const float angle=acosf(std::clamp(Dot(native,direction),-1.f,1.f));
  if(angle>1.04719755f){V tangent=Unit(direction-native*Dot(native,direction),plane);direction=native*.5f+tangent*.8660254f;}
  shoulder=c+Unit(direction)*clav;
 }
 const V direction=Unit(t-shoulder,Unit(w-s));const float distance=Length(t-shoulder),minimum=fabsf(upper-fore)+.004f;
 const float reach=std::clamp(distance,minimum,maximum);const V wrist=shoulder+direction*reach;
 V bend=pole-shoulder;bend=bend-direction*Dot(bend,direction);
 if(Length(bend)<.0001f){bend=e-s;bend=bend-direction*Dot(bend,direction);}
 bend=Unit(bend,Unit(Cross(direction,fabsf(direction.y)<.8f?V{0,1,0}:V{1,0,0})));
 // Keep the elbow plane continuous when the hand passes through the pole.
 // Only the elbow hint is limited; the tracked wrist position stays current.
 if(previousBend&&Finite(*previousBend)){
  V previous=*previousBend-direction*Dot(*previousBend,direction);
  if(Length(previous)>.0001f){previous=Unit(previous);const float angle=atan2f(Dot(direction,Cross(previous,bend)),std::clamp(Dot(previous,bend),-1.f,1.f));const float step=std::clamp(angle,-.25f,.25f);bend=Unit(previous*cosf(step)+Cross(direction,previous)*sinf(step));}
 }
 const float along=(upper*upper-fore*fore+reach*reach)/(2*reach),height=sqrtf(fmaxf(0,upper*upper-along*along));
 const V elbow=shoulder+direction*along+bend*height;
 V referenceNormal=Cross(e-s,w-e);if(Length(referenceNormal)<.00001f)referenceNormal=Column(chain[1],2);const V solvedNormal=Cross(elbow-shoulder,wrist-elbow);
 out.clavicle=Swing(chain[0],s-c,shoulder-c,c);out.upper=FrameSwing(chain[1],e-s,elbow-shoulder,referenceNormal,solvedNormal,shoulder);out.forearm=FrameSwing(chain[2],w-e,wrist-elbow,referenceNormal,solvedNormal,elbow);out.wrist=wanted;Position(out.wrist,wrist);
 out.bend=bend;out.error=Length(wrist-t);out.clamped=out.error>.005f;out.valid=Finite(wrist)&&std::isfinite(out.error);return out.valid;
}
inline bool SolveTracked(const M* chain,const M& target,V pole,Result& out,const V* previousBend=nullptr,V* adjustment=nullptr){
 if(adjustment)*adjustment={};if(!Solve(chain,target,pole,out,previousBend))return false;
 // Controllers define visible hand contact. A shorter reference avatar or
 // an animated torso must not pull the palm off the held weapon. Shift the
 // complete PRIVATE arm, retaining every segment length and bone scale.
 // Bound this shoulder accommodation; extreme targets retain a residual.
 V shift=Pos(target)-Pos(out.wrist);const float distance=Length(shift);
 if(!Finite(shift)||!std::isfinite(distance))return false;
 if(distance>.35f)shift=shift*(.35f/distance);
 for(M* pose:{&out.clavicle,&out.upper,&out.forearm,&out.wrist})Position(*pose,Pos(*pose)+shift);
 if(adjustment)*adjustment=shift;out.error=Length(Pos(out.wrist)-Pos(target));out.clamped=out.error>.005f;
 return out.valid=Finite(Pos(out.wrist))&&std::isfinite(out.error);
}
}
