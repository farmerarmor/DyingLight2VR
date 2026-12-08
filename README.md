# DyingLight2VR

An experimental Windows x64 OpenXR VR mod for **Dying Light 2 Stay Human**, using its **DirectX 12** renderer. **0.3.0 adds motion controllers, physical melee, tracked arms and in-game settings/calibration** to the native same-frame stereo release.

- Both eyes render the same simulation frame, with no alternate-eye rendering (AER).
- Tracked weapon meshes, muzzle/projectile origins, firing direction and reticles share one pose. Bows use the left hand; guns and ordinary melee use the right, with support grips where available.
- Physical blade contacts with enemies/parts, damageable objects and world feedback, velocity-scaled native damage and posture-based native blocking.
- Visible arms/hands IK, coupled hidden-body mode, independent hand fitting and saved per-model primary/support weapon-grip fitting.
- Xbox-style buttons, B + left-stick D-pad, menu tap/hold, horizontal turning and right-stick up/down jump/crouch.
- Left-hand accessory aiming, grip-release throwing and tracked grapple launch/rope endpoints.
- In-game settings and optional F3 horizon lock, retaining full physical headset tracking.
- Existing same-frame stereo, recommended resolution/FOV, menu panels, UI/markers/weapon reticles, effects corrections and asynchronous-copy performance work are retained.

## Download and install

Download **DyingLight2VR-0.3.0-DX12.zip** from [the 0.3.0 release](https://github.com/farmerarmor/DyingLight2VR/releases/tag/v0.3.0) and extract it into a permanent folder. Automatic source archives do not include the compiled mod.

1. Select **DirectX 12** in the game and close it. The release does not change renderer selection.
2. Run **Install-VR.cmd**. It finds Steam or asks for the game folder, checks `baseline.json`, and installs the DLL. This release targets **Steam build 26889205**; game updates may need a new mod build.
3. Activate your headset's OpenXR runtime. Quest Link/Oculus was used for headset testing.
4. Run **Launch-VR.cmd**. It uses the runtime's recommended resolution, preserves DLSS/upscaling and other graphics preferences, and starts the Steam game. Video-settings backups go under `diagnostics`.
5. Fresh installs start motion mode ON with tracked arms. **F3** toggles motion mode. Open settings with **hold right B + click left stick**, or **Ctrl+F7**, then release controls before navigating.

Requires Windows x64 and the Microsoft Visual C++ 2015–2022 x64 runtime. Steam app ID: 534380. This is a community mod, not an official Techland release.

**Existing `DyingLight2VR.ini`, including hand and weapon calibration, is preserved.** The template is copied only when absent. Legacy `DL2VR.ini` is left intact. Managed updates back up the replaced DLL/receipt. An unrelated or modified installed DLL is not overwritten.

## Controls and calibration

See **[CONTROLS.md](CONTROLS.md)** for complete bindings and calibration.

- Left stick moves; right-stick left/right turns and up/down jumps/crouches. Hold B with left-stick directions for D-pad.
- Left menu tap opens the player menu; hold it for one second for pause. **F6** recenters and **F7** toggles VR.
- **Motion & player body → Lock view to horizon** starts ON and is optional. It removes game-camera pitch/roll only in F3 mode; physical head movement and horizontal turning remain tracked.
- Fit your real hands first, then calibrate each weapon grip. Hand calibration freezes the virtual hand; weapon calibration freezes the weapon while hands stay live. Hold a chosen button, reposition, then release that same button to save.
- **Free two-handed melee grips** is optional and starts OFF in the template. Saved grip fitting works with it OFF.

The settings panel leaves the world running. Use the game's pause menu first when desired. Release controls after menu/mode/focus changes to rearm gameplay input.

## Status and limitations

The shipped DLL is the in-headset-tested development build, including the accepted optional horizon lock. Weapon/hand fitting remains experimental and may need calibration per model; the latest grip calibration was accepted as good enough for now. Paired-claw/accessory-specific calibration and dynamic grapple-entity anchors are not included. Native blocking is driven by weapon posture rather than a fully simulated weapon collision system. The reticle indicates weapon direction, not a ballistic-impact prediction.

Quest Link/Oculus was tested; other headsets/runtimes have not been validated. Some lighting, ground-detail and temporal effects remain imperfect. Leave OpenXR Toolkit disabled: it caused startup/menu-transition failures during earlier testing. Shared player menus intentionally use an anchored flat panel while gameplay remains stereo.

## Update, remove or roll back

Close the game before installing/removing the mod. Run the new installer to update a managed installation, or **Uninstall-VR.cmd** to remove its verified DLL/receipt. Settings and calibration remain.

The previous **[0.2.0 DX12](https://github.com/farmerarmor/DyingLight2VR/releases/tag/v0.2.0)** and **[0.1.0 DX11](https://github.com/farmerarmor/DyingLight2VR/releases/tag/v0.1.0)** releases retain their original assets. Each requires its own supported game binaries; an older mod is not a workaround for an unsupported game update. For DX11 use [its documentation](README-DX11.md) and its own package.

## Build and checks

Use Visual Studio 2022 with Desktop development with C++, the Windows SDK, CMake and Python 3 for checks/packaging:

```powershell
cmake -S dx12 -B build-dx12 -A x64
cmake --build build-dx12 --config Release
python tools/test_dx12.py --build build-dx12/Release
# Optional native contract/ABI tests reading your own game files:
python tools/test_dx12.py --build build-dx12/Release --game-bin "<game>/ph/work/bin/x64"
python tools/package.py --mod dx12/bin/winmm.dll --helper build-dx12/Release/XrRuntimeChecks.exe
```

The launcher helper queries runtime eye resolution with the existing D3D11 OpenXR extension; the mod renders/submits through D3D12. `dx12/src` matches the tested runtime source. The root CMake project/`src`/`tests` retain legacy DX11. Shared dependencies and licenses are in `vendor`.

Checks cover horizon/head/controller/reticle geometry, settings/save behavior, calibration, grips, IK, input, rendering and native contracts. Native fixtures map game files as data without executing game code. Some older diagnostic GPU executables require locally captured shaders or a headset and are separate from the standard test runner. Checks complement headset validation.

Release payloads use an explicit allowlist and checksums. No game binaries, captured shaders, logs, private captures or personal calibration are published.
