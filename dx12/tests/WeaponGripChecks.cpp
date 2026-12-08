#include <cstdio>
#include <cstdlib>
#include "WeaponGrip.h"
#include "WeaponGuard.h"
using namespace ArmIkMath;
static void Check(bool b,const char* why){if(!b){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Near(float a,float b){Check(std::isfinite(a)&&fabsf(a-b)<.0002f,"independent numeric reference");}
static M At(float x,float y,float z){M m=Identity();Position(m,{x,y,z});return m;}
static void HandleLines(){
 // Recorded Verbum: wide hammer head box, original grip0, support-.4m.
 M left=At(0,-.4f,0);auto l=WeaponGrip::Markers(true,&left,nullptr);Check(WeaponGrip::AddBox(l,Identity(),{0,-.153515264f,0},{.045482486f,.484409869f,.102734439f}),"recorded Verbum visible box");WeaponGrip::LimitHandle(l,.185437620f);Near(l.handleMin,-.61292513f);Near(l.handleMax,0);
 for(float y:{-.6f,-.5f,-.3f,-.1f,0.f})Near(WeaponGrip::Distance(l,Identity(),{0,y,0}),0);
 Check(WeaponGrip::Distance(l,Identity(),{-.10116577f,-.37936401f,.10296631f})>.14f,"recorded sideways14cm Verbum air grip rejected");
 Check(WeaponGrip::Distance(l,Identity(),{0,-.3f,.08f})>WeaponGrip::Radius(),"empty space INSIDE broad head bounds is not handle");
 Check(!std::isfinite(WeaponGrip::Distance(l,Identity(),{0,.001f,0}))&&!std::isfinite(WeaponGrip::Distance(l,Identity(),{0,-.615f,0})),"flat handle caps reject beyond mesh/pommel and original point");
 Check(!std::isfinite(WeaponGrip::Distance(l,Identity(),{0,.23f,0})),"hammer head cannot be gripped");
 auto rotated=Twist(Identity(),{0,0,1},.7f);Position(rotated,{10,3,-8});auto p=Compose(rotated,At(.02f,-.3f,.01f));Near(WeaponGrip::Distance(l,rotated,Pos(p)),sqrtf(.0005f));
 ModOptions::Set(ModOptions::Key::FreeRadius,30);Near(WeaponGrip::Radius(),.03f);ModOptions::Set(ModOptions::Key::FreeRadius,3);
 WeaponGrip::Hold hold;M hands[]{At(.02f,-.2f,.01f),At(0,-.4f,0)};bool tracked[]{true,true};float squeeze[]{0,1};Check(hold.Update(1,1,l,Identity(),hands,tracked,squeeze),"default lower hold starts");squeeze[0]=1;Check(hold.Update(2,1,l,Identity(),hands,tracked,squeeze)&&hold.held[0],"nearby handle grip accepted");
 for(unsigned i=0;i<12;++i)Near(hold.pose.v[i],Identity().v[i]);Near(Pos(hold.local[0]).x,.02f);Near(Pos(hold.Point(0)).x,0);Near(Pos(hold.Point(0)).z,0);Near(Pos(hold.Point(0)).y,-.2f);
 const M before=hold.pose;squeeze[1]=0;Check(hold.Update(3,1,l,Identity(),hands,tracked,squeeze)&&hold.owner==0,"handle handoff");for(unsigned i=0;i<12;++i)Near(hold.pose.v[i],before.v[i]);Near(Pos(hold.Point(0)).x,0);
 M rear=At(0,-.793380797f,0),support=At(0,-.429601967f,0);auto scorpio=WeaponGrip::Markers(true,&support,&rear);WeaponGrip::AddBox(scorpio,Identity(),{.002933f,-.176908478f,.012967f},{.049480f,.652160466f,.085041f});WeaponGrip::LimitHandle(scorpio,-.305773437f);Near(scorpio.handleMax,-.335773437f);Near(WeaponGrip::Distance(scorpio,Identity(),{0,-.5f,0}),0);Check(!std::isfinite(WeaponGrip::Distance(scorpio,Identity(),{0,-.1f,0})),"Scorpio striking head below holder excluded");
 puts("PASS stage87 recorded Verbum/Scorpio downward handle lines: continuous shaft, blade/head/14cm air/broad-box/flat-cap rejection, rotated world,3cm hard cap; projected visible contact with unchanged physical anchor and no-snap handoff");
}
static void FreeGrips(){
 M leftMarker=At(0,-.4f,0),rearMarker=At(0,-.9f,0);auto layout=WeaponGrip::Markers(true,&leftMarker,&rearMarker);Check(WeaponGrip::AddBox(layout,Identity(),{0,.25f,0},{.05f,1,.05f}),"native reference box accepted");
 Near(WeaponGrip::Distance(layout,Identity(),{0,-.8f,0}),0);Check(WeaponGrip::Distance(layout,Identity(),{.3f,-.8f,0})>.2f,"outside weapon box is not grabbable");
 Check(!WeaponGrip::AddBox(layout,Identity(),{NAN,0,0},{1,1,1}),"nonfinite box rejected");
 WeaponGrip::Hold hold;M hands[]{At(0,-.8f,0),Identity()};bool tracked[]{true,true};float squeeze[]{0,1};
 Check(hold.Update(1,1,layout,Identity(),hands,tracked,squeeze)&&hold.owner==1&&hold.held[1]&&!hold.held[0],"initial right attachment retained");squeeze[0]=1;
 Check(hold.Update(2,1,layout,Identity(),hands,tracked,squeeze)&&hold.held[0]&&hold.held[1],"left grips handle at arbitrary non-marker point");for(unsigned i=0;i<12;++i)Near(hold.pose.v[i],Identity().v[i]);
 hands[0]=At(.8f,0,0);Check(hold.Update(3,1,layout,Identity(),hands,tracked,squeeze),"free two-hand steering");auto target=Compose(hold.pose,hold.local[0]);Near(Pos(target).x,.8f);Near(Pos(target).y,0);for(unsigned c=0;c<3;++c)Near(Length(Column(hold.pose,c)),1);
 const M before=hold.pose;squeeze[1]=0;Check(hold.Update(4,1,layout,Identity(),hands,tracked,squeeze)&&hold.owner==0&&!hold.held[1],"right release transfers ownership left");for(unsigned i=0;i<12;++i)Near(hold.pose.v[i],before.v[i]);
 squeeze[0]=0;hands[1]=At(4,4,4);Check(hold.Update(5,1,layout,Identity(),hands,tracked,squeeze)&&hold.owner==0&&hold.held[0],"both released stays in last left hand");hands[0].v[3]+=.1f;Check(hold.Update(6,1,layout,Identity(),hands,tracked,squeeze),"left-only motion");Near(Pos(hold.pose).x,Pos(before).x+.1f);
 const auto regrip=Compose(hold.pose,At(0,-.3f,0));hands[1]=regrip;squeeze[0]=1;squeeze[1]=1;const M heldLeft=hold.pose;
 Check(hold.Update(7,1,layout,Identity(),hands,tracked,squeeze)&&hold.owner==1&&hold.held[0]&&hold.held[1],"right recaptures another point");for(unsigned i=0;i<12;++i)Near(hold.pose.v[i],heldLeft.v[i]);Near(Pos(hold.local[1]).y,-.3f);
 squeeze[0]=0;Check(hold.Update(8,1,layout,Identity(),hands,tracked,squeeze)&&hold.owner==1&&!hold.held[0],"release left keeps new right grip");squeeze[1]=0;hands[1].v[7]+=.2f;Check(hold.Update(9,1,layout,Identity(),hands,tracked,squeeze),"right last-hand latch");Near(Pos(hold.pose).y,Pos(heldLeft).y+.2f);
 auto revision=hold.revision;squeeze[0]=1;hands[0]=At(5,5,5);Check(hold.Update(10,1,layout,Identity(),hands,tracked,squeeze)&&!hold.held[0]&&hold.revision==revision,"distant press does not grab");hands[0]=Compose(hold.pose,At(0,-.6f,0));Check(hold.Update(11,1,layout,Identity(),hands,tracked,squeeze)&&!hold.held[0],"held distant squeeze requires release before grabbing");
 squeeze[0]=0;hold.Update(12,1,layout,Identity(),hands,tracked,squeeze);squeeze[0]=1;squeeze[1]=1;Check(hold.Update(13,1,layout,Identity(),hands,tracked,squeeze)&&hold.held[0],"released close press rearms");tracked[0]=false;Check(hold.Update(13,1,layout,Identity(),hands,tracked,squeeze)&&!hold.held[0],"same-sample tracking loss releases support immediately");tracked[0]=true;Check(hold.Update(14,2,layout,Identity(),hands,tracked,squeeze)&&!hold.held[0],"recenter held squeeze cannot regrab");tracked[1]=false;Check(!hold.Update(15,2,layout,Identity(),hands,tracked,squeeze),"lost only holding hand fails without borrowing other controller");
 // Bow starts in its left hand; the same no-snap capture supports a handoff.
 hold={};tracked[0]=tracked[1]=true;hands[0]=Identity();hands[1]=At(0,-.4f,0);squeeze[0]=1;squeeze[1]=0;Check(hold.Update(1,1,layout,Identity(),hands,tracked,squeeze,0)&&hold.owner==0,"bow retains initial left ownership");squeeze[1]=1;Check(hold.Update(2,1,layout,Identity(),hands,tracked,squeeze,0)&&hold.held[1],"bow right support can use arbitrary point");
 M head=Identity();Check(WeaponGuard::NearHead(head,{.149f,0,0},false)&&!WeaponGuard::NearHead(head,{.151f,0,0},false),"guard starts only within15cm of the headset");Check(WeaponGuard::NearHead(head,{.169f,0,0},true)&&!WeaponGuard::NearHead(head,{.171f,0,0},true),"guard17cm release hysteresis");Check(!WeaponGuard::NearHead(head,{NAN,0,0},false),"guard rejects nonfinite hand");Check(WeaponGuard::Pose(head,{-.4f,-.3f,-.35f},{.4f,-.3f,-.35f},false),"cross-body guard activates native block");Check(WeaponGuard::Pose(head,{0,-.6f,-.35f},{0,.1f,-.35f},false),"raised vertical blade is a guard");Check(!WeaponGuard::Pose(head,{0,-.3f,-.2f},{0,-.3f,-1},false),"pointing blade forward is not automatic block");Check(!WeaponGuard::Pose(head,{-.4f,-1.1f,-.3f},{.4f,-1.1f,-.3f},false),"lowered weapon releases block");Check(!WeaponGuard::Pose(head,{-.4f,-.3f,.2f},{.4f,-.3f,.2f},false),"weapon behind head cannot block");
 Check(WeaponGuard::Pose(head,{-.4f,-.3f,-.05f},{.4f,-.3f,-.05f},true)&&!WeaponGuard::Pose(head,{-.4f,-.3f,-.05f},{.4f,-.3f,-.05f},false),"guard hysteresis avoids threshold chatter");
 puts("PASS continuous handle-line grips, no-snap two-hand steering/handoffs/regrips, last-hand latch, bow ownership, stale/epoch/invalid/distant-release guards; cross-body/vertical native block posture with hysteresis and lowered/behind/forward rejection");
}
int main(){
 HandleLines();
 FreeGrips();
 // Recorded Scorpio holderl/holder3, direct children of holder, in asset metres.
 M left=At(0,-.4296f,0),rear=At(0,-.7934f,0);auto layout=WeaponGrip::Markers(true,&left,&rear);
 Check(layout.valid&&layout.lowered&&layout.hasSupport&&layout.twoHandedMelee,"Scorpio authored rear and support grips with two-handed classification");Near(Pos(layout.primary).y,-.7934f);Near(Pos(layout.support).y,-.4296f);
 M hand=At(10,20,30),native=hand;float posed[12],baseline[12];
 for(float scale:{.7377f,.8824f,1.f,1.2f}){
  native=hand;for(unsigned c=0;c<3;++c)SetColumn(native,c,Column(native,c)*scale);
  Check(WeaponGrip::Pose(hand.v,native.v,nullptr,WeaponAxes::BladePlusY,layout,posed),"native action scale accepted");M p;memcpy(p.v,posed,48);
  for(unsigned c=0;c<3;++c)Near(Length(Column(p,c)),1);const M primary=Compose(p,layout.primary);Near(Pos(primary).x,10);Near(Pos(primary).y,20);Near(Pos(primary).z,30);
  // Lower grip adds exactly 79.34 cm of blade reach; it never rescales the mesh.
  Near(Pos(p).z,30-.7934f);M support;Check(WeaponGrip::SupportPose(posed,layout,support),"support follows final holder");Near(Pos(support).z,30-.3638f);
  if(scale==.7377f)memcpy(baseline,posed,48);else for(unsigned i=0;i<12;++i)Near(posed[i],baseline[i]);
 }
 M enso=At(0,-.14f,0);auto katana=WeaponGrip::Markers(true,&enso,nullptr);Check(katana.lowered&&katana.hasSupport,"one-and-half-hand katana uses lower authored grip");Near(Pos(katana.primary).y,-.14f);Near(Pos(katana.support).y,0);
 auto gun=WeaponGrip::Markers(false,&enso,&rear);Check(!gun.lowered&&gun.hasSupport&&!gun.twoHandedMelee,"non-two-handed weapon retains authored support without free handoffs");Near(Length(Pos(gun.primary)),0);Check(WeaponGrip::Markers(true,nullptr,nullptr).twoHandedMelee&&!WeaponGrip::Markers(false,nullptr,nullptr).twoHandedMelee,"free-grip family identity does not depend on support-marker availability");
 M same=Identity();Check(!WeaponGrip::Markers(false,&same,nullptr).hasSupport,"zero or absent support marker cannot grab");same.v[7]=10;Check(!WeaponGrip::Markers(true,&same,nullptr).hasSupport,"corrupt remote marker rejected");
 native=hand;M desiredLeft=At(10+.3638f,20,30),effective=hand;
 Check(WeaponGrip::Pose(hand.v,native.v,nullptr,WeaponAxes::BladePlusY,layout,posed)&&WeaponGrip::Steer(effective.v,posed,layout,desiredLeft.v),"support hand steers from forward to right");
 Check(WeaponGrip::Pose(effective.v,native.v,nullptr,WeaponAxes::BladePlusY,layout,posed),"same calibrated pose after steering");M support;Check(WeaponGrip::SupportPose(posed,layout,support),"steered support target");Near(Pos(support).x,Pos(desiredLeft).x);Near(Pos(support).y,20);Near(Pos(support).z,30);Near(effective.v[2],-1);
 M primary;memcpy(primary.v,posed,48);primary=Compose(primary,layout.primary);Near(Pos(primary).x,10);Near(Pos(primary).y,20);Near(Pos(primary).z,30);
 auto invalid=desiredLeft;invalid.v[0]=NAN;Check(!WeaponGrip::Steer(effective.v,posed,layout,invalid.v),"invalid support tracking rejected");invalid=hand;Check(!WeaponGrip::Steer(effective.v,posed,layout,invalid.v),"coincident hands cannot invent an axis");
 WeaponGrip::Grab grab;Check(!grab.Update(1,1,true,1,.01f,.36f),"held squeeze at equip requires release");Check(!grab.Update(2,1,true,0,.01f,.36f),"release arms grab");Check(!grab.Update(3,1,true,1,.2f,.36f),"distant grip preserves normal input");Check(grab.Update(4,1,true,1,.13f,.36f),"within 14cm grabs");Check(grab.Update(4,1,true,0,.01f,.36f),"same controller sample frozen for both eyes");Check(grab.Update(5,1,true,.5f,.6f,.36f),"grip hysteresis holds while steering");Check(!grab.Update(5,1,false,1,.01f,.36f),"tracking loss cancels even in same sequence");Check(!grab.Update(6,1,true,1,.01f,.36f),"tracking regain requires release");grab.Update(7,1,true,0,.01f,.36f);Check(grab.Update(8,1,true,1,.01f,.36f),"fresh release and grab");Check(!grab.Update(9,2,true,1,.01f,.36f),"recenter epoch requires release");
 puts("PASS reference-size invariance, recorded Scorpio/Enso lower grips, gun primary preservation, support steering/shared targets, grip proximity/hysteresis, frozen sample and lifecycle release");
}
