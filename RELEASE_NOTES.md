# 0.3.0 — motion controls, physical melee and calibration

Adds motion-controller gameplay to native DX12 same-frame stereo, retaining the existing rendering/UI fixes and performance work.

- Tracked weapon meshes, muzzle/projectile origins, firing and reticles, left-hand bows and paired claws.
- Physical blade contacts with enemy parts, damageable objects and world feedback; velocity-scaled native damage and posture-based blocking.
- Arms/hands IK, coupled hidden-body mode, independent hand fit and persistent per-model primary/support grip calibration.
- Xbox actions, B + left-stick D-pad, menu tap/one-second hold, horizontal turning and right-stick jump/crouch.
- Left-hand accessory aiming, physical grenade/Molotov throws and tracked grapple launch/line endpoints.
- In-game settings and optional F3 horizon lock retaining full physical head tracking.

Targets **Steam build 26889205**, Windows x64, **DirectX 12** and OpenXR. Download/extract the compiled DX12 ZIP, close the game and run Install-VR.cmd. Existing DyingLight2VR.ini and calibration are preserved. Fresh installs enable motion mode and leave free two-handed regripping OFF; both are adjustable.

Settings: **hold right B + left-stick click** or **Ctrl+F7**. Read CONTROLS.md: fit hands first, then weapon grips. Optional horizon lock is under Motion & player body and starts ON for F3 mode.

Experimental prerelease. The shipped DLL was tested in-headset; grip fitting remains experimental and may need per-model adjustment. Paired-claw/accessory-specific calibration and dynamic grapple anchors are not included. Quest Link/Oculus was tested; other runtimes have not been validated. Standalone checks and a clean source rebuild supplement headset testing.

The original v0.2.0 and v0.1.0 releases remain available. Match each release to its supported game build; preserve your profile when rolling back.
