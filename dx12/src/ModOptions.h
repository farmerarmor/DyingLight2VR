#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <span>
#include <utility>

namespace ModOptions {
// Defaults match the accepted native stereo/controller build. Names are stable
// INI keys; presentation labels and units may change without losing a profile.
#define DL2VR_OPTIONS(X) \
 X(Motion,0,"Motion controllers","Controls","MotionControls",0,0,1,1,"Attach weapons to the tracked controllers. Also available on F3.") \
 X(HorizonLock,0,"Lock view to horizon","Controls","HorizonLock",1,0,1,1,"In F3 motion mode, remove the game's camera pitch and roll. Keep full headset tracking and horizontal stick turning. Off restores the original view.") \
 X(Buttons,0,"Controller gamepad input","Controls","ControllerButtons",1,0,1,1,"Use VR buttons and sticks for Xbox actions. Tracked grips and accessories are separate; the mod menu stays available.") \
 X(BodyMode,0,"Player body","Controls","BodyMode",0,0,1,1,"Tracked: show arms with IK. Hidden: disable IK and hide the local player body; weapons remain visible.") \
 X(TurnScale,0,"Horizontal turn scale","Controls","TurnScale",1,.1f,2,.1f,"Scale the native right-stick horizontal turn input. Up and down remain jump and crouch.") \
 X(Guard,0,"Physical blocking","Controls","PhysicalBlock",1,0,1,1,"Raise the holding hand near your headset to use the game's native block action.") \
 X(BlockEnter,0,"Block entry distance (cm)","Controls","BlockEnterCm",15,5,50,1,"Maximum hand-to-headset distance to start blocking.") \
 X(BlockExit,0,"Block release distance (cm)","Controls","BlockExitCm",17,5,60,1,"Release block beyond this distance. Always at least the entry distance.") \
 X(LeftX,1,"Left hand: right (cm)","Calibration","LeftXcm",0,-30,30,.5f,"Fit the hand and weapon grip position. Weapon rotation stays tracked.") \
 X(LeftY,1,"Left hand: up (cm)","Calibration","LeftYcm",0,-30,30,.5f,"Fit hand and weapon height together. Weapon rotation stays tracked.") \
 X(LeftZ,1,"Left hand: back (cm)","Calibration","LeftZcm",0,-30,30,.5f,"Fit hand and weapon forward/back position. Negative moves forward.") \
 X(LeftPitch,1,"Left hand: pitch (degrees)","Calibration","LeftPitch",0,-180,180,1,"Rotate the visible left hand about its local right axis.") \
 X(LeftYaw,1,"Left hand: yaw (degrees)","Calibration","LeftYaw",0,-180,180,1,"Rotate the visible left hand about its local up axis.") \
 X(LeftRoll,1,"Left hand: roll (degrees)","Calibration","LeftRoll",0,-180,180,1,"Rotate the visible left hand about its local forward axis.") \
 X(RightX,1,"Right hand: right (cm)","Calibration","RightXcm",0,-30,30,.5f,"Fit the hand and weapon grip position. Weapon rotation stays tracked.") \
 X(RightY,1,"Right hand: up (cm)","Calibration","RightYcm",0,-30,30,.5f,"Fit hand and weapon height together. Weapon rotation stays tracked.") \
 X(RightZ,1,"Right hand: back (cm)","Calibration","RightZcm",0,-30,30,.5f,"Fit hand and weapon forward/back position. Negative moves forward.") \
 X(RightPitch,1,"Right hand: pitch (degrees)","Calibration","RightPitch",0,-180,180,1,"Rotate the visible right hand about its local right axis.") \
 X(RightYaw,1,"Right hand: yaw (degrees)","Calibration","RightYaw",0,-180,180,1,"Rotate the visible right hand about its local up axis.") \
 X(RightRoll,1,"Right hand: roll (degrees)","Calibration","RightRoll",0,-180,180,1,"Rotate the visible right hand about its local forward axis.") \
 X(SupportGrip,2,"Support-hand grips","Weapons","SupportGrip",1,0,1,1,"Allow authored support grips on guns and other supported weapons.") \
 X(FreeGrip,2,"Free two-handed melee grips","Weapons","FreeGrip",1,0,1,1,"Regrip along the handle below its original grip point; keep the last holding hand.") \
 X(PalmForward,2,"Held palm: forward fit (cm)","Weapons","PalmForwardCm",1,-5,5,.25f,"Fallback for uncalibrated grips. Saved weapon-grip fits take priority; weapon pose and unarmed hands stay unchanged.") \
 X(SupportRadius,2,"Support grab distance (cm)","Weapons","SupportRadiusCm",14,5,35,1,"Maximum distance from an authored support grip when squeezing.") \
 X(FreeRadius,2,"Handle grab distance (cm)","Weapons","FreeRadiusCm",3,1,3,.5f,"Maximum distance from the handle centreline. Hands attach to that line; blade, head and handle ends are excluded.") \
 X(Contact,3,"Physical contact damage","Melee","ContactDamage",1,0,1,1,"Damage follows blade contact without a trigger attack. Native damage, stamina and item rules remain in use.") \
 X(TriggerMelee,3,"Tracked trigger attacks","Melee","TriggerDamage",0,0,1,1,"Comparison mode: normal trigger attacks use tracked weapon hit poses. Separate from physical contact damage.") \
 X(TouchSpeed,3,"Light-touch speed (m/s)","Melee","TouchSpeed",.15f,0,1.5f,.05f,"Contacts below this blade-point speed use minimum damage.") \
 X(FullSpeed,3,"Full-damage speed (m/s)","Melee","FullSpeed",2,.5f,8,.1f,"Blade-point speed that reaches full native damage. Use swing calibration to measure your own.") \
 X(MinDamage,3,"Minimum contact damage (%)","Melee","MinimumDamagePercent",10,10,100,5,"Damage from a light touch. Faster cuts scale up to the native weapon's full damage.") \
 X(WithdrawMs,3,"Contact withdrawal gap (ms)","Melee","WithdrawMs",80,40,400,10,"Required gap before the same part can be damaged again. Continuous overlap does not repeat damage.") \
 X(Accessories,4,"Tracked accessories","Accessories","Enabled",1,0,1,1,"Use left-grip preparation, hand aiming and physical throws. Off restores native accessory input.") \
 X(ThrowAssist,4,"Throw velocity assistance","Accessories","ThrowAssist",3.2f,.5f,6,.1f,"Multiply measured hand release velocity. Head movement and stick walking are excluded.") \
 X(ThrowCap,4,"Maximum throw speed (m/s)","Accessories","ThrowCap",20,5,30,1,"Cap assisted physical release speed; native gravity is unchanged.") \
 X(ThrowHistory,4,"Release history (ms)","Accessories","ReleaseHistoryMs",80,20,140,10,"Short pre-release motion history helps avoid a weak throw from release timing.") \
 X(Vr,5,"VR rendering","Render","Enabled",1,0,1,1,"Enable same-frame native stereo. F7 can re-enable VR from the keyboard when this is off.") \
 X(Culling,5,"Stereo visibility correction","Render","Culling",1,0,1,1,"Use the existing tracked stereo visibility correction. F2 comparison toggle.") \
 X(Auxiliary,5,"Secondary-render workaround","Render","Auxiliary",0,0,1,1,"Existing optional secondary-renderer comparison. F5 toggle.") \
 X(Ui,5,"VR UI correction","Render","UiCorrection",1,0,1,1,"Keep the game's UI projection and aspect correction. F1 comparison toggle.") \
 X(Gui,5,"Show game HUD","Render","ShowGui",1,0,1,1,"Show the native game HUD. The mod settings panel remains available when hidden.") \
 X(Projection,5,"First-person projection correction","Render","FirstPersonProjection",1,0,1,1,"Keep weapons and arms from stretching with head movement. F11 comparison toggle.") \
 X(Water,5,"Stereo water / reflection histories","Render","WaterHistories",1,0,1,1,"Keep the existing per-eye water and reflection histories. Insert comparison toggle.") \
 X(Shadows,5,"Shared flashlight shadows","Render","SharedShadows",0,0,1,1,"Optional existing shadow comparison. F9 toggle.") \
 X(Temporal,5,"Temporal history mode","Render","TemporalMode",2,0,2,1,"Existing F12 comparison modes:0,1,2. Mode2 is the accepted default.") \
 X(Async,5,"Asynchronous eye copies","Render","AsyncCopies",1,0,1,1,"Keep native-queue transfers asynchronous, waiting only before a busy slot is reused.") \
 X(PanelDistance,6,"Settings panel distance (m)","Menu","Distance",2,.75f,3.5f,.1f,"Distance from the headset when the panel opens or recentres.") \
 X(PanelWidth,6,"Settings panel width (m)","Menu","Width",1.5f,.8f,2.2f,.1f,"Physical width of the anchored settings panel.")
enum class Key {
#define DL2VR_ENUM(name,...) name,
 DL2VR_OPTIONS(DL2VR_ENUM)
#undef DL2VR_ENUM
 Count
};
struct Setting {Key key;int group;const char* label;const char* section;const char* name;float initial,low,high,step;const char* help;};
inline constexpr Setting Catalog[]{
#define DL2VR_ROW(name,group,label,section,key,initial,low,high,step,help) {Key::name,group,label,section,key,initial,low,high,step,help},
 DL2VR_OPTIONS(DL2VR_ROW)
#undef DL2VR_ROW
};
#undef DL2VR_OPTIONS
inline constexpr const char* Groups[]{"Motion & player body","Hand calibration","Weapons & grips","Physical melee","Accessories & throwing","Rendering & game UI","Panel & diagnostics"};
inline constexpr size_t Count=size_t(Key::Count);
struct Values {std::array<std::atomic<float>,Count> data;Values(){for(const auto& row:Catalog)data[size_t(row.key)].store(row.initial);}};
inline Values values;inline std::atomic<uint64_t> revision{1},sequence{};inline std::mutex writeMutex;
inline std::atomic<bool> menuBlocked{},calibrationBusy{},weaponCalibrationBusy{};
inline float Get(Key key){return values.data[size_t(key)].load(std::memory_order_relaxed);}
inline bool On(Key key){return Get(key)>=.5f;}
inline bool Blocked(){return menuBlocked.load(std::memory_order_relaxed)||calibrationBusy.load(std::memory_order_relaxed)||weaponCalibrationBusy.load(std::memory_order_relaxed);}
inline float Normalize(Key key,float value){
 const auto& row=Catalog[size_t(key)];if(!std::isfinite(value))return Get(key);value=std::clamp(value,row.low,row.high);
 if(key==Key::BlockEnter)value=std::min(value,Get(Key::BlockExit));if(key==Key::BlockExit)value=std::max(value,Get(Key::BlockEnter));
 if(key==Key::TouchSpeed)value=std::min(value,Get(Key::FullSpeed)-.1f);if(key==Key::FullSpeed)value=std::max(value,Get(Key::TouchSpeed)+.1f);
 return value;
}
using Change=std::pair<Key,float>;
inline bool SetMany(std::span<const Change> changes){
 for(const auto& c:changes)if(size_t(c.first)>=Count||!std::isfinite(c.second))return false;
 std::lock_guard lock(writeMutex);++sequence;for(const auto& [key,value]:changes)values.data[size_t(key)]=Normalize(key,value);++revision;++sequence;return true;
}
inline bool Set(Key key,float value){const Change c{key,value};return SetMany(std::span(&c,1));}
inline std::array<float,Count> Snapshot(){std::array<float,Count> out;for(;;){auto before=sequence.load(std::memory_order_acquire);if(before&1)continue;for(unsigned i=0;i<Count;++i)out[i]=values.data[i].load(std::memory_order_relaxed);if(before==sequence.load(std::memory_order_acquire))return out;}}
inline void Defaults(bool keepCalibration=true){std::lock_guard lock(writeMutex);++sequence;for(const auto& row:Catalog)if(!keepCalibration||row.group!=1)values.data[size_t(row.key)]=row.initial;++revision;++sequence;}
}
