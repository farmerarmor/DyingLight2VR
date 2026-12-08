#pragma once
#include <cmath>
#include <cstring>

// Golden Military Rifle: holder is the model root; barrel points along model
// +Z (barrel node -X). Preserve the game's uniform model scale.
inline bool MakeRiflePose(const float* hand,const float* native,float* out){
 float scale=0;
 for(unsigned a=0;a<3;++a){
  float n=0,h=0;for(unsigned b=0;b<3;++b){float v=native[b*4+a],w=hand[b*4+a];if(!std::isfinite(v)||!std::isfinite(w))return false;n+=v*v;h+=w*w;}
  if(n<.25f||n>2.25f||fabsf(h-1)>.01f)return false;
  if(a&&fabsf(sqrtf(n)-scale)>.01f)return false;scale=sqrtf(n);
 }
 for(unsigned a=0;a<3;++a){
  if(!std::isfinite(hand[a*4+3])||!std::isfinite(native[a*4+3])||fabsf(hand[a*4+3]-native[a*4+3])>3)return false;
  for(unsigned b=a+1;b<3;++b){float d=0;for(unsigned c=0;c<3;++c)d+=hand[c*4+a]*hand[c*4+b];if(fabsf(d)>.01f)return false;}
 }
 for(unsigned a=0;a<3;++a){for(unsigned b=0;b<3;++b)out[a*4+b]=hand[a*4+b]*scale*(b==1?1.f:-1.f);out[a*4+3]=hand[a*4+3];}
 return true;
}
inline bool RifleMuzzle(const float* world,const float* hand,float* position,float* direction){
 float length=0;for(unsigned a=0;a<3;++a){float v=world[a*4];if(!std::isfinite(v)||!std::isfinite(world[a*4+3]))return false;length+=v*v;}
 if(length<.25f||length>2.25f)return false;length=sqrtf(length);float dot=0;
 for(unsigned a=0;a<3;++a){position[a]=world[a*4+3];direction[a]=-world[a*4]/length;dot+=direction[a]*-hand[a*4+2];if(fabsf(position[a]-hand[a*4+3])>1.5f)return false;}
 return dot>.999f;
}

inline bool RelativeWeaponMatrix(const float* holder,const float* node,float* out){
 float scale2=0;for(unsigned a=0;a<3;++a){float n=0;for(unsigned b=0;b<3;++b){if(!std::isfinite(holder[b*4+a]))return false;n+=holder[b*4+a]*holder[b*4+a];}if(n<.0001f||n>10000||a&&fabsf(n-scale2)>.01f)return false;scale2=n;}
 for(unsigned a=0;a<3;++a){for(unsigned b=0;b<3;++b){out[a*4+b]=0;for(unsigned c=0;c<3;++c)out[a*4+b]+=holder[c*4+a]*node[c*4+b]/scale2;}out[a*4+3]=0;for(unsigned c=0;c<3;++c)out[a*4+3]+=holder[c*4+a]*(node[c*4+3]-holder[c*4+3])/scale2;}
 for(unsigned i=0;i<12;++i)if(!std::isfinite(out[i]))return false;return true;
}
inline void ComposeWeaponMatrix(const float* a,const float* b,float* out){for(unsigned r=0;r<3;++r){for(unsigned c=0;c<3;++c){out[r*4+c]=0;for(unsigned k=0;k<3;++k)out[r*4+c]+=a[r*4+k]*b[k*4+c];}out[r*4+3]=a[r*4+3];for(unsigned k=0;k<3;++k)out[r*4+3]+=a[r*4+k]*b[k*4+3];}}
enum class WeaponAxes {BarrelMinusX,CrossbowPlusY,BladePlusY,ArrowPlusZ};
inline bool WeaponRigidScale(const float* hand,const float* native,float& scale){
 float lengths[3];
 for(unsigned a=0;a<3;++a){
  float n=0,h=0;for(unsigned b=0;b<3;++b){float v=native[b*4+a],w=hand[b*4+a];if(!std::isfinite(v)||!std::isfinite(w))return false;n+=v*v;h+=w*w;}
  if(n<.25f||n>2.25f||fabsf(h-1)>.01f)return false;lengths[a]=sqrtf(n);
  if(!std::isfinite(hand[a*4+3])||!std::isfinite(native[a*4+3])||fabsf(hand[a*4+3]-native[a*4+3])>3)return false;
  for(unsigned b=a+1;b<3;++b){float d=0;for(unsigned c=0;c<3;++c)d+=hand[c*4+a]*hand[c*4+b];if(fabsf(d)>.01f)return false;}
 }
 // Native melee idle animation stretches one axis. Keep the middle axis scale
 // (the other two agree in the observed knife), without copying that stretch
 // into the rigid controller pose or dropping the attachment while idle.
 scale=lengths[0]+lengths[1]+lengths[2]-fminf(lengths[0],fminf(lengths[1],lengths[2]))-fmaxf(lengths[0],fmaxf(lengths[1],lengths[2]));
 return true;
}
inline bool MakeWeaponPose(const float* hand,const float* native,const float* barrel,float* out,WeaponAxes axes=WeaponAxes::BarrelMinusX){
 float scale;if(!WeaponRigidScale(hand,native,scale))return false;
 for(unsigned a=0;a<3;++a){out[a*4+3]=hand[a*4+3];for(unsigned b=0;b<3;++b)out[a*4+b]=scale*hand[a*4+b]*(b==1?1.f:-1.f);}
 if(!barrel){
  // Native blade/trail length runs along holder +Y. Rotate that blade forward
  // by 90 degrees from the old rifle basis, retaining the grip's pivot/roll.
  if(axes==WeaponAxes::BladePlusY)for(unsigned a=0;a<3;++a){out[a*4]=-scale*hand[a*4];out[a*4+1]=-scale*hand[a*4+2];out[a*4+2]=-scale*hand[a*4+1];}
  return true;
 }
 float forward[3],up[3],right[3],length=0;
 for(unsigned a=0;a<3;++a){forward[a]=axes==WeaponAxes::CrossbowPlusY?barrel[a*4+1]:axes==WeaponAxes::ArrowPlusZ?barrel[a*4+2]:-barrel[a*4];up[a]=axes==WeaponAxes::CrossbowPlusY?-barrel[a*4+2]:barrel[a*4+1];length+=forward[a]*forward[a];if(!std::isfinite(barrel[a*4+3])||fabsf(barrel[a*4+3])>5)return false;}
 if(!std::isfinite(length)||length<.0001f||length>10000)return false;length=sqrtf(length);for(auto& v:forward)v/=length;
 float dot=0;for(unsigned a=0;a<3;++a)dot+=up[a]*forward[a];length=0;for(unsigned a=0;a<3;++a){up[a]-=dot*forward[a];length+=up[a]*up[a];}
 if(!std::isfinite(length)||length<.0001f||length>10000)return false;length=sqrtf(length);for(auto& v:up)v/=length;
 right[0]=forward[1]*up[2]-forward[2]*up[1];right[1]=forward[2]*up[0]-forward[0]*up[2];right[2]=forward[0]*up[1]-forward[1]*up[0];
 for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)out[a*4+b]=scale*(hand[a*4]*right[b]+hand[a*4+1]*up[b]-hand[a*4+2]*forward[b]);
 return true;
}
inline bool WeaponMuzzle(const float* world,const float* hand,float* position,float* direction,WeaponAxes axes=WeaponAxes::BarrelMinusX){
 const unsigned column=axes==WeaponAxes::CrossbowPlusY?1:axes==WeaponAxes::ArrowPlusZ?2:0;const float sign=axes==WeaponAxes::CrossbowPlusY||axes==WeaponAxes::ArrowPlusZ?1.f:-1.f;
 float length=0;for(unsigned a=0;a<3;++a){if(!std::isfinite(world[a*4+column])||!std::isfinite(world[a*4+3]))return false;length+=world[a*4+column]*world[a*4+column];}
 if(length<.0001f||length>10000)return false;length=sqrtf(length);float dot=0;
 for(unsigned a=0;a<3;++a){position[a]=world[a*4+3];direction[a]=sign*world[a*4+column]/length;dot+=direction[a]*-hand[a*4+2];if(fabsf(position[a]-hand[a*4+3])>5)return false;}
 return dot>.999f;
}
