#pragma once
// Native bindings stay in the entrypoint translation unit. UI, persistence and
// calibration models contain no game addresses or native dispatch.
namespace ModRuntime {
inline void Reseed(){ContactMelee::Invalidate();ArmsIK::Invalidate();}
inline bool Body(){const bool available=ArmsIK::installed&&!ArmsIK::faulted;ArmsIK::hideBody=available&&ModOptions::On(ModOptions::Key::BodyMode);ArmsIK::enabled=available&&!ArmsIK::hideBody&&MotionProbe::nativeAimEnabled;ArmsIK::Invalidate();return available;}
inline bool Apply(ModOptions::Key key){
 using namespace ModOptions;const bool on=On(key);bool available=true;
 switch(key){
 case Key::Motion:if(!NativeRifle::installed)return false;if(MotionProbe::nativeAimEnabled!=on)NativeRifle::Toggle();Body();Reseed();break;
 case Key::HorizonLock:break; // Scene latches the option and reseeds at the shared pair boundary.
 case Key::BodyMode:available=Body();break;
 case Key::Contact:ContactMelee::enabled=on&&ContactMelee::installed&&!ContactMelee::faulted;ContactMelee::Invalidate();available=ContactMelee::installed&&!ContactMelee::faulted;break;
 case Key::TriggerMelee:MeleeSource::enabled=on&&MeleeSource::installed;available=MeleeSource::installed;break;
 case Key::Vr:if(vrRequested.exchange(on)!=on){Reseed();NativeRifle::InvalidateGrip();if(on)recenter=true;}break;
 case Key::Culling:VisualPort::culling=on;break;
 case Key::Auxiliary:VisualPort::auxiliary=on;break;
 case Key::Ui:UiPort::enabled=on;break;
 case Key::Gui:VisualPort::hideGui=!on;break;
 case Key::Projection:FirstPersonProjection::enabled=on;break;
 case Key::Water:if(WaterHistory::enabled!=on)WaterHistory::Toggle();break;
 case Key::Shadows:ShadowPort::enabled=on;break;
 case Key::Temporal:TemporalPort::mode=unsigned(Get(key));break;
 case Key::Async:screen.SetAsync(on);break;
 case Key::SupportGrip:case Key::FreeGrip:NativeRifle::InvalidateGrip();Reseed();break;
 case Key::Accessories:NativeRifle::InvalidateGrip();Reseed();break;
 case Key::PalmForward:ArmsIK::Invalidate();break;
 default:if(Catalog[size_t(key)].group==1||Catalog[size_t(key)].group==3)Reseed();break;
 }
 fprintf(logFile,"Mod setting [%s] %s=%.5f available=%u\n",Catalog[size_t(key)].section,Catalog[size_t(key)].name,Get(key),available);return available;
}
inline bool Command(ModMenu::Command command){
 if(command==ModMenu::Command::WeaponApplied){NativeRifle::profilesPending=true;return true;}
 if(command==ModMenu::Command::Recenter){Reseed();NativeRifle::InvalidateGrip();recenter=true;TemporalPort::reset=true;++ModMenu::panelGeneration;return true;}
 if(command==ModMenu::Command::PoseCapture){MotionProbe::Arm();RifleRenderProbe::Arm();MeleeProbe::Arm();return true;}
 if(command==ModMenu::Command::ShaderCapture){VisualPort::Report(true);ShadowBindings::Arm();Dump();capture=true;return true;}
 MotionProbe::Frame frame;{std::lock_guard lock(MotionProbe::mutex);frame=MotionProbe::latest;}
 const auto now=GetTickCount64();if(!MotionProbe::nativeAimEnabled||!frame.tick||now<frame.tick||now-frame.tick>100||!frame.player||!frame.controllers.focused||MapPanel::visible)return false;
 if(command==ModMenu::Command::WeaponPrimary||command==ModMenu::Command::WeaponSupport||command==ModMenu::Command::WeaponReset){
  NativeRifle::State s;ArmIkMath::M placed;if(!NativeRifle::Current(s)||!s.holderApplied||!s.grip.assetKey||!NativeRifle::PlacedPose(s,placed.v))return false;
  if(command==ModMenu::Command::WeaponReset){WeaponCalibration::Cancel("Weapon calibration cancelled: resetting this model.");if(!WeaponGripConfig::Reset(s.grip.assetKey))return false;NativeRifle::profilesPending=true;return true;}
  if(!ArmsIK::enabled||ArmsIK::hideBody||ArmsIK::faulted||NativeRifle::profilesPending)return false;
  const bool support=command==ModMenu::Command::WeaponSupport;if(support&&(NativeRifle::PrimaryHand(s)!=1||MotionProbe::SecondaryMelee(frame.fpp)))return false;
  ModCalibration::Cancel("Hand calibration cancelled: weapon fitting started.");NativeRifle::InvalidateGrip();Reseed();return WeaponCalibration::Request(NativeRifle::CalibrationContext(s,frame,placed),support);
 }
 if(command==ModMenu::Command::Swing&&WeaponTypes::Classify(Read<uintptr_t>(frame.weapon),MotionProbe::gameModule)!=WeaponTypes::Kind::Melee)return false;
 Reseed();
 if(command==ModMenu::Command::Swing)ModCalibration::RequestSwing(ControllerMilliseconds());
 else ModCalibration::Request(command==ModMenu::Command::Left?1:command==ModMenu::Command::Right?2:3);
 return true;
}
inline std::string Diagnostic(){char text[300];snprintf(text,sizeof(text),"Controller input: %s   Body: %s   Physical contact: %s   Hook launches: %llu",XInputBridge::installed?"ready":"unavailable",ArmsIK::hideBody?"hidden":ArmsIK::enabled?"tracked":"native",ContactMelee::enabled?"ON":"OFF",NativeAccessory::ropeLaunches.load());return text;}
inline void Init(){ModConfig::Init(self);ModConfig::Load();WeaponGripConfig::Load();NativeRifle::profilesChanged=&Reseed;ModMenu::apply=&Apply;ModMenu::action=&Command;ModMenu::diagnostic=&Diagnostic;XInputBridge::suppress=&ModOptions::Blocked;for(const auto& option:ModOptions::Catalog)Apply(option.key);fprintf(logFile,"Stage89 mod menu ready: Ctrl+F7 or holdB+leftstick click; %zu settings, optional F3 horizon lock, independent hand/swing/per-model weapon-grip calibration; native stereo retained\n",ModOptions::Count);}
}
