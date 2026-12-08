#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <string>
#include "ControllerAim.h"
static void Check(bool value,const char* why){if(!value){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Near(float a,float b){Check(fabsf(a-b)<.0001f,"pose transform");}
namespace Mock {
inline uintptr_t handle=10;inline std::map<std::string,XrPath> paths;
inline unsigned sets{},spaces{},syncs{},locates{},attached{},suggests{},destroySpaces{},destroySets{};
inline int failCreateSpace=-1,failLocate=-1;inline bool active=true,tracked=true,invalidQ=false,rejectProfiles=false,failAttach=false;
inline XrResult syncResult=XR_SUCCESS;inline XrTime expectedTime{};inline XrSpace expectedLocal{};
inline std::map<XrAction,std::string> actions;inline bool inputFailure=false,failInputCreation=false,rejectButtonBindings=false;
template<class T>T Handle(){return reinterpret_cast<T>(++handle);}
XrResult XRAPI_CALL Path(XrInstance,const char* name,XrPath* path){auto [it,inserted]=paths.emplace(name,paths.size()+1);*path=it->second;return XR_SUCCESS;}
XrResult XRAPI_CALL CreateSet(XrInstance,const XrActionSetCreateInfo* info,XrActionSet* out){Check(info->type==XR_TYPE_ACTION_SET_CREATE_INFO,"set type");++sets;*out=Handle<XrActionSet>();return XR_SUCCESS;}
XrResult XRAPI_CALL CreateAction(XrActionSet,const XrActionCreateInfo* info,XrAction* out){Check(info->countSubactionPaths==2,"actions with two hands");if(failInputCreation&&info->actionType!=XR_ACTION_TYPE_POSE_INPUT)return XR_ERROR_RUNTIME_FAILURE;*out=Handle<XrAction>();actions[*out]=info->actionName;return XR_SUCCESS;}
XrResult XRAPI_CALL Suggest(XrInstance,const XrInteractionProfileSuggestedBinding* info){
 ++suggests;Check(info->countSuggestedBindings>=4&&info->countSuggestedBindings<=20,"pose plus bounded button bindings");
 for(unsigned i=0;i<info->countSuggestedBindings;++i)for(auto& [name,path]:paths)if(path==info->suggestedBindings[i].binding){
  Check(name!="/user/hand/right/input/menu/click"&&name.find("system/click")==std::string::npos,"runtime system buttons unbound");
  auto action=actions[info->suggestedBindings[i].action];
  if(name=="/user/hand/left/input/x/click"||name=="/user/hand/right/input/a/click")Check(action=="primary_button","Touch X/A identity");
  if(name=="/user/hand/left/input/y/click"||name=="/user/hand/right/input/b/click")Check(action=="secondary_button","Touch Y/B identity");
  if(name=="/user/hand/left/input/menu/click")Check(action=="menu_button","left menu identity");
 }
 return rejectProfiles||rejectButtonBindings&&info->countSuggestedBindings>4?XR_ERROR_PATH_UNSUPPORTED:XR_SUCCESS;
}
XrResult XRAPI_CALL Attach(XrSession,const XrSessionActionSetsAttachInfo* info){++attached;Check(info->countActionSets==1,"one action set");return failAttach?XR_ERROR_RUNTIME_FAILURE:XR_SUCCESS;}
XrResult XRAPI_CALL Space(XrSession,const XrActionSpaceCreateInfo* info,XrSpace* out){if(int(spaces)==failCreateSpace)return XR_ERROR_RUNTIME_FAILURE;++spaces;Check(info->poseInActionSpace.orientation.w==1,"identity action-space offset");*out=Handle<XrSpace>();return XR_SUCCESS;}
XrResult XRAPI_CALL Sync(XrSession,const XrActionsSyncInfo* info){++syncs;Check(info->countActiveActionSets==1,"one sync per frame");return syncResult;}
XrResult XRAPI_CALL State(XrSession,const XrActionStateGetInfo*,XrActionStatePose* out){out->isActive=active;return XR_SUCCESS;}
XrResult XRAPI_CALL Boolean(XrSession,const XrActionStateGetInfo* info,XrActionStateBoolean* out){if(inputFailure)return XR_ERROR_RUNTIME_FAILURE;out->isActive=active;out->currentState=actions[info->action]=="primary_button";return XR_SUCCESS;}
XrResult XRAPI_CALL Float(XrSession,const XrActionStateGetInfo*,XrActionStateFloat* out){if(inputFailure)return XR_ERROR_RUNTIME_FAILURE;out->isActive=active;out->currentState=.75f;return XR_SUCCESS;}
XrResult XRAPI_CALL Vector(XrSession,const XrActionStateGetInfo*,XrActionStateVector2f* out){if(inputFailure)return XR_ERROR_RUNTIME_FAILURE;out->isActive=active;out->currentState={.2f,-.3f};return XR_SUCCESS;}
XrResult XRAPI_CALL Locate(XrSpace,XrSpace local,XrTime time,XrSpaceLocation* out){
 Check(local==expectedLocal&&time==expectedTime,"same LOCAL space and display time as eyes");
 if(int(locates++)==failLocate)return XR_ERROR_RUNTIME_FAILURE;
 out->locationFlags=XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_VALID_BIT;
 if(tracked)out->locationFlags|=XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
 out->pose.orientation={0,0,0,invalidQ?0.f:1.f};out->pose.position={.2f,-.4f,-.5f};return XR_SUCCESS;
}
XrResult XRAPI_CALL DestroySpace(XrSpace){++destroySpaces;return XR_SUCCESS;}
XrResult XRAPI_CALL DestroySet(XrActionSet){++destroySets;return XR_SUCCESS;}
void Configure(XrControllers& c){c.api={Path,CreateSet,CreateAction,Suggest,Attach,Space,Sync,State,Locate,DestroySpace,DestroySet,Boolean,Float,Vector};}
void Sample(XrControllers& c,bool focused=true){expectedTime+=100;expectedLocal=reinterpret_cast<XrSpace>(9);c.Sample(expectedLocal,expectedTime,focused);}
}
int main(){
 XrControllers c;Mock::Configure(c);
 auto instance=reinterpret_cast<XrInstance>(1);auto session=reinterpret_cast<XrSession>(2);
 Check(c.Init(instance,session),"initialization");Check(Mock::attached==1&&Mock::spaces==4&&Mock::suggests==5,"bindings and spaces attached once");
 Mock::Sample(c);auto s=c.GetStatus();Check(s.frame.aim[0].valid&&s.frame.aim[1].valid&&s.frame.grip[0].valid&&s.frame.grip[1].valid,"both hand poses");
 Check(s.frame.buttons.sampledMs&&s.frame.buttons.hand[0].active&&s.frame.buttons.hand[1].primary,"input action activity and boolean sampling");Near(s.frame.buttons.hand[0].trigger,.75f);Near(s.frame.buttons.hand[1].squeeze,.75f);Near(s.frame.buttons.hand[0].x,.2f);Near(s.frame.buttons.hand[1].y,-.3f);
 Check(Mock::syncs==1&&Mock::locates==4,"single sync four locates");auto serial=s.frame.sequence;
 Mock::Sample(c,false);s=c.GetStatus();Check(!s.frame.focused&&!s.frame.aim[1].valid&&Mock::syncs==1,"focus loss neutralizes without XR calls");
 Mock::Sample(c);Check(c.GetStatus().frame.sequence>serial&&c.GetStatus().frame.aim[1].valid,"refocus reacquires");
 Mock::inputFailure=true;Mock::Sample(c);Check(c.GetStatus().frame.aim[1].valid&&!c.GetStatus().frame.buttons.sampledMs,"button sampling failure neutralizes inputs while preserving poses");Mock::inputFailure=false;
 Mock::active=false;Mock::Sample(c);Check(!c.GetStatus().frame.aim[1].valid,"inactive hand discards previous pose");Mock::active=true;
 Mock::tracked=false;Mock::Sample(c);Check(!c.GetStatus().frame.aim[0].valid,"inferred last-known pose rejected");Mock::tracked=true;
 Mock::invalidQ=true;Mock::Sample(c);Check(!c.GetStatus().frame.grip[0].valid,"malformed quaternion rejected");Mock::invalidQ=false;
 Mock::syncResult=XR_SESSION_NOT_FOCUSED;Mock::Sample(c);Check(!c.GetStatus().frame.focused&&!c.GetStatus().frame.aim[0].valid,"positive not-focused result is neutral");
 Mock::syncResult=XR_ERROR_RUNTIME_FAILURE;Mock::Sample(c);Check(!c.GetStatus().frame.aim[1].valid&&c.GetStatus().failures==1,"failed sync clears all poses");Mock::syncResult=XR_SUCCESS;
 Mock::failLocate=Mock::locates+1;Mock::Sample(c);Check(!c.GetStatus().frame.aim[0].valid&&!c.GetStatus().frame.aim[1].valid,"partial location failure publishes no mixed frame");Mock::failLocate=-1;
 Mock::Sample(c);auto hand=c.GetStatus().frame.aim[1];c.Invalidate();Check(!c.GetStatus().frame.aim[1].valid,"canceled frame clears poses");
 c.Destroy();Check(Mock::destroySpaces==4&&Mock::destroySets==1&&!c.GetStatus().initialized,"session teardown owns all resources");
 Check(c.Init(instance,session),"restart recreates action resources");Mock::Sample(c);Check(c.GetStatus().frame.aim[1].valid,"restart locates fresh pose");c.Destroy();
 Mock::failCreateSpace=Mock::spaces+2;unsigned before=Mock::destroySpaces;Check(!c.Init(instance,session),"partial init fails safely");Check(Mock::destroySpaces==before+2&&!c.GetStatus().initialized,"partial resources cleaned");Mock::failCreateSpace=-1;
 Mock::failAttach=true;before=Mock::destroySpaces;Check(!c.Init(instance,session)&&Mock::destroySpaces==before+4,"attach failure cleans four spaces");Mock::failAttach=false;
 Mock::rejectProfiles=true;Check(!c.Init(instance,session),"unsupported bindings disable only controllers");Mock::rejectProfiles=false;
 Mock::rejectButtonBindings=true;Check(c.Init(instance,session),"unsupported buttons fall back to existing pose bindings");c.Destroy();Mock::rejectButtonBindings=false;
 Mock::failInputCreation=true;Check(c.Init(instance,session),"input action creation failure preserves pose support");Mock::Sample(c);Check(c.GetStatus().frame.aim[1].valid&&!c.GetStatus().frame.buttons.hand[0].active,"pose-only fallback remains usable");c.Destroy();Mock::failInputCreation=false;
 // Independent geometric expectations, including game heading and recenter.
 TrackingOrigin origin;origin.valid=true;float base[12]{1,0,0,10,0,1,0,20,0,0,1,30},out[12];
 Check(ControllerWorldPose(hand,origin,base,out),"identity controller mapping");Near(out[3],10.2f);Near(out[7],19.6f);Near(out[11],29.5f);
 float yaw[12]{0,0,1,10,0,1,0,20,-1,0,0,30};Check(ControllerWorldPose(hand,origin,yaw,out),"game quarter turn");Near(out[3],9.5f);Near(out[7],19.6f);Near(out[11],29.8f);Near(-out[2],-1);Near(-out[10],0);
 origin.q[1]=sqrtf(.5f);origin.q[3]=sqrtf(.5f);origin.p[0]=1;origin.p[1]=2;origin.p[2]=3;
 hand.pose.orientation={0,sqrtf(.5f),0,sqrtf(.5f)};hand.pose.position={.5f,1.6f,2.8f};
 Check(ControllerWorldPose(hand,origin,base,out),"recenter cancels equal rotation");Near(out[0],1);Near(out[5],1);Near(out[10],1);Near(out[3],10.2f);Near(out[7],19.6f);Near(out[11],29.5f);
 hand.pose.position.x=std::numeric_limits<float>::quiet_NaN();Check(!ControllerWorldPose(hand,origin,base,out),"NaN rejection");hand.pose.position.x=100;Check(!ControllerWorldPose(hand,origin,base,out),"implausible local position rejection");hand.pose.position.x=.5f;
 origin.valid=false;Check(!ControllerWorldPose(hand,origin,base,out),"uninitialized origin rejection");origin.valid=true;base[0]=2;Check(!ControllerWorldPose(hand,origin,base,out),"nonrigid game basis rejection");
 puts("PASS controller lifecycle, focus/tracking loss, bindings, failures, cleanup, one XR sample per frame, game-space and recenter math");
}
