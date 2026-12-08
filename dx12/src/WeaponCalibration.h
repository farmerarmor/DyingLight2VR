#pragma once
#include "ModCalibration.h"
#include "WeaponProfiles.h"

namespace WeaponCalibration {
using ArmIkMath::M;
enum class Phase {Idle,Neutral,Armed,Holding,Saving,Applying};
struct Context {uintptr_t player{},weapon{},model{};uint64_t asset{},epoch{},sequence{},now{};unsigned primary{1};M driver[2],placed;bool valid[2]{},allowed{};};
struct Save {uint64_t asset{},generation{};unsigned slot{};M pose;};
struct State {Context expected;Phase phase{};unsigned hand{},button{};bool support{},issued{},cooldown{};uint64_t generation{},sequence{},lastSeen{};M frozen,result;ArmIkMath::V primaryPoint{};};
inline std::mutex mutex;inline State state;inline std::string notice;
inline bool Running(){std::lock_guard lock(mutex);return state.phase!=Phase::Idle;}
inline bool Active(){return ModOptions::weaponCalibrationBusy.load();}
inline void CancelLocked(const char* text){if(state.phase==Phase::Idle||state.phase==Phase::Applying)return;state.phase=Phase::Idle;state.cooldown=true;++state.generation;notice=text;ModOptions::weaponCalibrationBusy=true;}
inline void Cancel(const char* text){std::lock_guard lock(mutex);CancelLocked(text);}
inline bool Request(const Context& context,bool support){
 const unsigned hand=support?(context.primary^1):context.primary;
 M check;if(!context.allowed||!context.asset||!context.player||!context.weapon||!context.sequence||hand>1||!context.valid[hand]||!ArmIkMath::Rigid(context.placed,check)||!ArmIkMath::Rigid(context.driver[hand],check)||!WeaponProfiles::CanStore(context.asset))return false;
 std::lock_guard lock(mutex);const auto generation=state.generation+1;state={};state.expected=context;state.generation=generation;state.hand=hand;state.support=support;state.phase=Phase::Neutral;state.lastSeen=context.now;ModOptions::weaponCalibrationBusy=true;notice="Release controls. Hold any button on the chosen hand to freeze the weapon, fit your live hand to its grip, then release the SAME button.";return true;
}
inline bool HandsLive(uintptr_t player,uintptr_t weapon){std::lock_guard lock(mutex);return state.phase!=Phase::Idle&&state.expected.player==player&&state.expected.weapon==weapon;}
inline void Observe(bool allowed,uintptr_t player,uintptr_t weapon,const bool* valid,const ControllerButtons& buttons){
 std::lock_guard lock(mutex);
 if(state.phase!=Phase::Idle&&(!allowed||player!=state.expected.player||weapon!=state.expected.weapon||!valid[state.hand]||state.support&&!valid[state.expected.primary]))CancelLocked("Weapon calibration cancelled: tracking, gameplay or equipment changed. Release controls.");
 if(state.cooldown&&ModCalibration::Neutral(buttons)){state.cooldown=false;ModOptions::weaponCalibrationBusy=false;}
}
inline void Tick(const ControllerButtons& buttons,bool focused,bool vr,uint64_t now){
 std::lock_guard lock(mutex);if(state.phase!=Phase::Idle&&(!focused||!vr||now<state.lastSeen||now-state.lastSeen>500))CancelLocked("Weapon calibration cancelled: tracking or weapon updates stopped. Release controls.");
 if(state.cooldown&&ModCalibration::Neutral(buttons)){state.cooldown=false;ModOptions::weaponCalibrationBusy=false;}
}
// Runs in the existing weapon-pose callback. It only computes poses/queues a
// result; persistence and history reset run on the settings worker.
inline bool Frame(const Context& context,const ControllerButtons& buttons,M& placed){
 std::lock_guard lock(mutex);if(state.phase==Phase::Idle)return false;
 const auto& expected=state.expected;
 if(state.phase==Phase::Applying){const bool same=context.allowed&&context.player==expected.player&&context.weapon==expected.weapon&&context.model==expected.model&&context.asset==expected.asset;if(same)placed=state.frozen;return same;}
 if(!context.allowed||!context.sequence||context.player!=expected.player||context.weapon!=expected.weapon||context.model!=expected.model||context.asset!=expected.asset||context.primary!=expected.primary||context.epoch!=expected.epoch||!context.valid[state.hand]||!buttons.hand[state.hand].active||state.support&&(!context.valid[context.primary]||!buttons.hand[context.primary].active)){CancelLocked("Weapon calibration cancelled: tracking, model or grip ownership changed. Release controls.");return false;}
 if((state.phase==Phase::Holding||state.phase==Phase::Saving)&&ArmIkMath::Length(ArmIkMath::Pos(context.driver[state.hand])-ArmIkMath::Pos(state.frozen))>2){CancelLocked("Weapon calibration cancelled: hand moved too far from the frozen weapon. Previous fit retained.");return false;}
 state.lastSeen=context.now;const bool fresh=state.sequence!=context.sequence;state.sequence=context.sequence;
 const unsigned down=ModCalibration::Buttons(buttons.hand[state.hand]);
 if(fresh&&state.phase==Phase::Neutral&&ModCalibration::Neutral(buttons))state.phase=Phase::Armed;
 else if(fresh&&state.phase==Phase::Armed&&down){state.button=down&(~down+1);state.frozen=placed;state.primaryPoint=ArmIkMath::Pos(ArmIkMath::Compose(ArmIkMath::InverseRigid(placed),context.driver[context.primary]));state.phase=Phase::Holding;}
 else if(fresh&&state.phase==Phase::Holding&&!(down&state.button)){
  state.result=state.support?ArmIkMath::Compose(ArmIkMath::InverseRigid(state.frozen),context.driver[state.hand]):ArmIkMath::Compose(ArmIkMath::InverseRigid(context.driver[state.hand]),state.frozen);
  if(state.support&&ArmIkMath::Length(ArmIkMath::Pos(state.result)-state.primaryPoint)<.06f){CancelLocked("Support grip is too close to the primary grip. Previous fit retained.");return false;}
  if(!WeaponProfiles::Valid(state.result)){CancelLocked("Weapon calibration cancelled: invalid or excessively distant grip. Previous fit retained.");return false;}state.phase=Phase::Saving;
 }
 if(state.phase==Phase::Holding||state.phase==Phase::Saving||state.phase==Phase::Applying)placed=state.frozen;
 return true;
}
inline bool TakeSave(Save& save){std::lock_guard lock(mutex);if(state.phase!=Phase::Saving||state.issued)return false;state.issued=true;save={state.expected.asset,state.generation,WeaponProfiles::Index(state.hand,state.support),state.result};return true;}
template<class Commit>inline bool Complete(const Save& save,Commit commit){
 std::lock_guard lock(mutex);if(state.phase!=Phase::Saving||state.generation!=save.generation||state.expected.asset!=save.asset)return false;
 const bool ok=commit();state.phase=Phase::Applying;ModOptions::weaponCalibrationBusy=true;notice=ok?"Weapon grip saved for this model. Release controls.":"Could not save weapon grip. The previous fit is retained. Release controls.";return ok;
}
inline bool AwaitingApply(){std::lock_guard lock(mutex);return state.phase==Phase::Applying;}
inline void Applied(){std::lock_guard lock(mutex);if(state.phase==Phase::Applying){state.phase=Phase::Idle;state.cooldown=true;}}
inline std::string Status(){std::lock_guard lock(mutex);if(state.phase==Phase::Idle||state.phase==Phase::Applying)return notice;std::string text=state.support?"SUPPORT GRIP - ":"PRIMARY GRIP - ";text+=state.hand?"RIGHT HAND\n\n":"LEFT HAND\n\n";text+=state.phase==Phase::Neutral?"Release buttons, grips and sticks to begin.":state.phase==Phase::Armed?"Hold any button on this controller to freeze the weapon. Your fitted hands stay live.":state.phase==Phase::Holding?"Weapon frozen. Place and rotate your live hand on the grip. Release the SAME button to save.":"Saving this weapon model's grip. Keep the headset on.";return text;}
}
