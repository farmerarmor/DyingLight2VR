#pragma once
#include <openxr/openxr.h>
#include <array>
#include <cmath>
#include <cstring>
#include <mutex>
#include "ControllerButtons.h"

struct ControllerPose {
 XrPosef pose{{0,0,0,1},{0,0,0}};
 XrSpaceLocationFlags flags{};
 bool active{},valid{};
};
struct ControllerFrame {
 ControllerPose aim[2],grip[2];
 XrTime time{};
 uint64_t sequence{};
 bool focused{};
 ControllerButtons buttons;
};

// Independent of the renderer: an unsupported controller profile or failed action
// call must never prevent the existing headset/stereo session from running.
class XrControllers {
public:
 struct Api {
  PFN_xrStringToPath path=xrStringToPath;
  PFN_xrCreateActionSet createSet=xrCreateActionSet;
  PFN_xrCreateAction createAction=xrCreateAction;
  PFN_xrSuggestInteractionProfileBindings suggest=xrSuggestInteractionProfileBindings;
  PFN_xrAttachSessionActionSets attach=xrAttachSessionActionSets;
  PFN_xrCreateActionSpace createSpace=xrCreateActionSpace;
  PFN_xrSyncActions sync=xrSyncActions;
  PFN_xrGetActionStatePose state=xrGetActionStatePose;
  PFN_xrLocateSpace locate=xrLocateSpace;
  PFN_xrDestroySpace destroySpace=xrDestroySpace;
  PFN_xrDestroyActionSet destroySet=xrDestroyActionSet;
  PFN_xrGetActionStateBoolean booleanState=xrGetActionStateBoolean;
  PFN_xrGetActionStateFloat floatState=xrGetActionStateFloat;
  PFN_xrGetActionStateVector2f vectorState=xrGetActionStateVector2f;
 } api;
 struct Status {ControllerFrame frame;XrResult result{XR_SUCCESS};uint64_t samples{},failures{};bool initialized{};unsigned profiles{};};
private:
 XrActionSet set{};XrAction actions[2]{};XrSpace spaces[2][2]{};XrPath hands[2]{};
 enum Input {Primary,Secondary,StickClick,Menu,Trigger,Squeeze,Stick,InputCount};
 XrAction inputs[InputCount]{};bool inputReady{};
 XrSession session{};uint64_t sequence{};
 mutable std::mutex mutex;Status status;
 void Publish(const ControllerFrame& frame,XrResult result){
  std::lock_guard guard(mutex);status.frame=frame;status.result=result;
  ++status.samples;if(XR_FAILED(result))++status.failures;
 }
 bool Check(XrResult result){if(XR_SUCCEEDED(result))return true;std::lock_guard guard(mutex);status.result=result;++status.failures;return false;}
 void CreateInputs(){
  inputReady=true;
  const char* names[]{"primary_button","secondary_button","stick_click","menu_button","trigger_value","squeeze_value","stick_axis"};
  const char* labels[]{"A or X","B or Y","Stick click","Left menu","Trigger","Shoulder grip","Stick"};
  for(unsigned i=0;i<InputCount;++i){
   XrActionCreateInfo ac{XR_TYPE_ACTION_CREATE_INFO};ac.actionType=i<Trigger?XR_ACTION_TYPE_BOOLEAN_INPUT:i<Stick?XR_ACTION_TYPE_FLOAT_INPUT:XR_ACTION_TYPE_VECTOR2F_INPUT;
   strcpy_s(ac.actionName,names[i]);strcpy_s(ac.localizedActionName,labels[i]);ac.countSubactionPaths=2;ac.subactionPaths=hands;
   if(XR_FAILED(api.createAction(set,&ac,&inputs[i]))){inputReady=false;break;}
  }
 }
 void SampleInputs(ControllerFrame& frame){
  frame.buttons.sampledMs=ControllerMilliseconds();if(!inputReady)return;
  for(unsigned h=0;h<2;++h){auto& out=frame.buttons.hand[h];
   for(unsigned i=0;i<InputCount;++i){
    XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};info.action=inputs[i];info.subactionPath=hands[h];
    if(i<Trigger){XrActionStateBoolean v{XR_TYPE_ACTION_STATE_BOOLEAN};if(api.booleanState(session,&info,&v)!=XR_SUCCESS){frame.buttons={};return;}if(i==Secondary)out.secondaryAvailable=v.isActive!=0;if(i==Menu)out.menuAvailable=v.isActive!=0;if(v.isActive){out.active=true;bool down=v.currentState!=0;if(i==Primary)out.primary=down;if(i==Secondary)out.secondary=down;if(i==StickClick)out.stickClick=down;if(i==Menu)out.menu=down;}}
    else if(i<Stick){XrActionStateFloat v{XR_TYPE_ACTION_STATE_FLOAT};if(api.floatState(session,&info,&v)!=XR_SUCCESS){frame.buttons={};return;}if(v.isActive){if(!std::isfinite(v.currentState)){frame.buttons={};return;}out.active=true;float value=fmaxf(0,fminf(1,v.currentState));if(i==Trigger)out.trigger=value;else out.squeeze=value;}}
    else{XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F};if(api.vectorState(session,&info,&v)!=XR_SUCCESS){frame.buttons={};return;}if(v.isActive){if(!std::isfinite(v.currentState.x)||!std::isfinite(v.currentState.y)){frame.buttons={};return;}out.active=true;out.x=fmaxf(-1,fminf(1,v.currentState.x));out.y=fmaxf(-1,fminf(1,v.currentState.y));}}
   }
  }
 }
public:
 static bool Usable(const XrSpaceLocation& location){
  constexpr auto required=XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_VALID_BIT|
   XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
  if((location.locationFlags&required)!=required)return false;
  const auto& q=location.pose.orientation;const auto& p=location.pose.position;
  for(float f:{q.x,q.y,q.z,q.w,p.x,p.y,p.z})if(!std::isfinite(f))return false;
  return std::fabs(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w-1)<.01f;
 }
 Status GetStatus()const {std::lock_guard guard(mutex);return status;}
 void Invalidate(){ControllerFrame f{};f.sequence=++sequence;Publish(f,XR_SUCCESS);}
 // Call before xrBeginSession. All handles are owned by this session/instance.
 bool Init(XrInstance instance,XrSession newSession){
  Destroy();session=newSession;
  XrActionSetCreateInfo ci{XR_TYPE_ACTION_SET_CREATE_INFO};
  strcpy_s(ci.actionSetName,"dl2vr_controllers");strcpy_s(ci.localizedActionSetName,"DL2VR controllers");
  if(!Check(api.createSet(instance,&ci,&set)))return FailInit();
  if(!Check(api.path(instance,"/user/hand/left",&hands[0]))||!Check(api.path(instance,"/user/hand/right",&hands[1])))return FailInit();
  for(unsigned kind=0;kind<2;++kind){
   XrActionCreateInfo ac{XR_TYPE_ACTION_CREATE_INFO};ac.actionType=XR_ACTION_TYPE_POSE_INPUT;
   strcpy_s(ac.actionName,kind?"grip_pose":"aim_pose");strcpy_s(ac.localizedActionName,kind?"Hand grip":"Weapon aim");
   ac.countSubactionPaths=2;ac.subactionPaths=hands;
   if(!Check(api.createAction(set,&ac,&actions[kind])))return FailInit();
  }
  CreateInputs();
  unsigned accepted=0;
  for(const char* profile:{"/interaction_profiles/oculus/touch_controller","/interaction_profiles/valve/index_controller","/interaction_profiles/htc/vive_controller","/interaction_profiles/microsoft/motion_controller","/interaction_profiles/khr/simple_controller"}){
   XrPath path{};if(XR_FAILED(api.path(instance,profile,&path)))continue;
   const char* bindings[2][2]={{"/user/hand/left/input/aim/pose","/user/hand/right/input/aim/pose"},{"/user/hand/left/input/grip/pose","/user/hand/right/input/grip/pose"}};
   XrActionSuggestedBinding values[20]{};unsigned bindingCount=4;bool valid=true;
   for(unsigned k=0;k<2;++k)for(unsigned h=0;h<2;++h){auto& value=values[k*2+h];value.action=actions[k];valid&=XR_SUCCEEDED(api.path(instance,bindings[k][h],&value.binding));}
   // Touch and Index expose the ABXY/stick/analogue grip layout requested here.
   // Keep pose-only bindings on controllers without those physical buttons.
   if(inputReady&&(!strcmp(profile,"/interaction_profiles/oculus/touch_controller")||!strcmp(profile,"/interaction_profiles/valve/index_controller"))){
    const bool touch=!strcmp(profile,"/interaction_profiles/oculus/touch_controller");
    const char* primary[2]={touch?"/user/hand/left/input/x/click":"/user/hand/left/input/a/click","/user/hand/right/input/a/click"};
    const char* secondary[2]={touch?"/user/hand/left/input/y/click":"/user/hand/left/input/b/click","/user/hand/right/input/b/click"};
    const char* click[2]={"/user/hand/left/input/thumbstick/click","/user/hand/right/input/thumbstick/click"};
    const char* trigger[2]={"/user/hand/left/input/trigger/value","/user/hand/right/input/trigger/value"};
    const char* squeeze[2]={"/user/hand/left/input/squeeze/value","/user/hand/right/input/squeeze/value"};
    const char* stick[2]={"/user/hand/left/input/thumbstick","/user/hand/right/input/thumbstick"};
    for(unsigned h=0;h<2;++h)for(unsigned i=0;i<InputCount;++i){
     if(i==Menu&&(!touch||h))continue; // Right system button is runtime-owned.
     const char* name=i==Primary?primary[h]:i==Secondary?secondary[h]:i==StickClick?click[h]:i==Trigger?trigger[h]:i==Squeeze?squeeze[h]:i==Stick?stick[h]:"/user/hand/left/input/menu/click";
     auto& value=values[bindingCount++];value.action=inputs[i];valid&=XR_SUCCEEDED(api.path(instance,name,&value.binding));
    }
   }
   XrInteractionProfileSuggestedBinding bi{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};bi.interactionProfile=path;bi.countSuggestedBindings=bindingCount;bi.suggestedBindings=values;
   if(valid&&XR_SUCCEEDED(api.suggest(instance,&bi)))++accepted;
   else if(bindingCount>4){bi.countSuggestedBindings=4;if(XR_SUCCEEDED(api.suggest(instance,&bi)))++accepted;}
  }
  if(!accepted){Check(XR_ERROR_PATH_UNSUPPORTED);return FailInit();}
  for(unsigned k=0;k<2;++k)for(unsigned h=0;h<2;++h){XrActionSpaceCreateInfo sc{XR_TYPE_ACTION_SPACE_CREATE_INFO};sc.action=actions[k];sc.subactionPath=hands[h];sc.poseInActionSpace.orientation.w=1;if(!Check(api.createSpace(session,&sc,&spaces[k][h])))return FailInit();}
  XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&set;
  if(!Check(api.attach(session,&attach)))return FailInit();
  {std::lock_guard guard(mutex);status.initialized=true;status.profiles=accepted;status.result=XR_SUCCESS;}
  return true;
 }
 bool FailInit(){Destroy();return false;}
 // Exactly once for the existing XR frame; never xrWaitFrame/xrBeginFrame here.
 void Sample(XrSpace local,XrTime time,bool focused){
  ControllerFrame frame{};frame.sequence=++sequence;frame.time=time;frame.focused=focused;
  if(!set||!session||!focused||time<=0){Publish(frame,XR_SUCCESS);return;}
  XrActiveActionSet active{set,XR_NULL_PATH};XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;
  auto result=api.sync(session,&sync);
  if(result!=XR_SUCCESS){frame.focused=false;Publish(frame,result);return;}
  for(unsigned k=0;k<2;++k)for(unsigned h=0;h<2;++h){
   XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};info.action=actions[k];info.subactionPath=hands[h];
   XrActionStatePose state{XR_TYPE_ACTION_STATE_POSE};result=api.state(session,&info,&state);
   if(XR_FAILED(result)){Publish({},result);return;}
   auto& out=k?frame.grip[h]:frame.aim[h];out.active=state.isActive!=0;if(!out.active)continue;
   XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};result=api.locate(spaces[k][h],local,time,&location);
   if(XR_FAILED(result)){Publish({},result);return;}
   out.flags=location.locationFlags;out.valid=Usable(location);if(out.valid)out.pose=location.pose;
  }
  SampleInputs(frame);Publish(frame,XR_SUCCESS);
 }
 void Destroy(){
  for(auto& kind:spaces)for(auto& space:kind){if(space)api.destroySpace(space);space=XR_NULL_HANDLE;}
  if(set)api.destroySet(set);set=XR_NULL_HANDLE;session=XR_NULL_HANDLE;
  for(auto& action:actions)action=XR_NULL_HANDLE;
  for(auto& action:inputs)action=XR_NULL_HANDLE;inputReady=false;
  std::lock_guard guard(mutex);status.initialized=false;status.profiles=0;status.frame={};
 }
};
