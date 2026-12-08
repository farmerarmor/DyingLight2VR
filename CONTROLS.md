# Controls and calibration

## Settings

Hold **right B, then click the left stick**, or press **Ctrl+F7**. Release all controls before navigating. Either stick up/down selects, left/right adjusts, A confirms, and B goes back/closes. Release controls again before resuming play. The menu does not pause the game.

Settings cover motion/body, hands, weapon grips, physical melee, accessories/throwing, rendering/UI and panel/diagnostics. Changes save in `DyingLight2VR.ini` beside the installed DLL. Existing settings and per-model fits survive updates. Startup does not rewrite the profile.

**Motion & player body → Lock view to horizon** starts ON. With F3 enabled it removes game-camera pitch/roll while retaining physical headset rotation/translation and horizontal stick turning. OFF restores the previous camera behavior. **Player body** couples tracked arms/IK with visibility: Hidden disables IK and hides the body/arms together, leaving weapons visible.

## Motion-mode bindings

The game retains its Xbox bindings. Game-side rebinding still applies.

| Input | Action with motion mode ON |
| --- | --- |
| Left stick / click | Move / native LS |
| Right stick left/right | Turn |
| Right stick up/down | Jump / crouch (native RB / B) |
| Right stick click | Native RS |
| Right A / B tap | Native A / B; B tap is sent on release |
| Left X / Y | Native X / Y |
| Right trigger | Native attack/fire |
| Hold right B + left-stick directions | D-pad, including diagonals |
| Left menu tap / hold ≥1 second | Player menu (View/Back) / pause (Start) |
| Right grip | Grab/regrip a two-handed melee handle when enabled |
| Left grip near a support point | Support grab |
| Left grip with the hand free | Prepare accessory |
| Left trigger while preparing a shooting accessory | Fire toward left-hand aim |
| Release left grip with a throwable prepared | Physical throw |
| Raise holding hand near headset in guard posture | Physical blocking |

Outside motion mode, original Xbox stick axes and grip-to-LB/RB mappings return. Controller buttons work independently of F3. Release controls and centre sticks after focus/mode/menu changes. The VR runtime retains its system button.

## Fit hands, then each weapon

For hands, enable motion mode and visible tracked arms, open **Hand calibration**, and select left/right/both. Release controls, hold any button on the chosen controller to freeze its virtual hand, reposition your physical controller, then release that same button to save. Both hands have independent position/rotation offsets and resets. You can fit while unarmed. Hand rotation fitting affects the anatomical wrist; weapon aiming stays tracked separately.

Draw a weapon and select **Weapons & grips → Calibrate weapon: primary grip**. Release controls, hold a chosen-controller button to freeze the weapon, place/rotate your live virtual hand on the desired grip, then release that same button to save. The weapon freezes while the fitted hands stay live. Its whole model, muzzle, reticle, projectiles and melee contacts share the fitted pose.

For right-hand weapons, repeat **Calibrate weapon: support grip** with the left controller. Place it at least 6 cm from the primary grip for valid two-hand steering. Bows use left-hand primary calibration. Paired-claw and accessory-specific calibration actions are not included. Fits persist per model and handed role, including across restarts. **Reset this weapon's grip fits** resets only that model, keeping hand calibration and other models. Menu entry, equipment changes and tracking loss cancel unfinished fitting.

Saved fits override the generic **Held palm: forward fit** fallback. Optional **Free two-handed melee grips** starts OFF in the release template and permits regripping along the handle below its original grip point. It applies to two-handed melee, not every weapon. Transfer to the left hand, release right grip, then grab a new handle point. Releasing both grips retains the last holding hand. Calibration works with free regripping OFF.

## Melee and blocking

Physical contact damage starts ON in motion mode after native bindings pass their checks. Contact/cut enemies or damageable objects with the visible blade; no attack-button pulse/attack-animation trigger is required. Withdraw before another contact: continuous overlap does not damage each frame. Native damage, stamina, item and object rules remain. World feedback does not make an indestructible object breakable.

Blade-point velocity scales native damage from the minimum (10% by default) to full damage at 2 m/s. Head motion/stick locomotion add no swing velocity. Adjust thresholds or use the five-second measurement in **Physical melee**. Measurement suppresses gameplay actions/damage.

Physical blocking feeds native block with a guard posture and holding hand within 15 cm of the headset, releasing beyond 17 cm or when lowered/pointed away/tracking is stale. The game resolves direction, stamina, parry timing and unblockable attacks. This is posture-based native blocking, not fully simulated weapon-on-weapon collision.

## Accessories

Release support grip to free the left hand. Hold left grip to prepare Ka Doom, throwing knives or the grappling hook; aim with that hand and use left trigger to fire. Knives fire on trigger press. Grip alone should not launch the hook. Aim the hook at a solid surface within native reach; a miss does not fall back to head aim. Its line follows the hand during travel. Dynamic entity anchors are not implemented.

For grenades, Molotovs and supported native throwables, hold left grip, make a throwing motion and release grip. Assistance, cap and release history are adjustable. Head movement/stick walking are excluded from release velocity. Release grips/triggers after menu/mode changes to rearm.

## Keyboard

| Key | Action |
| --- | --- |
| F3 | Motion attachments and chosen tracked/hidden body mode |
| F6 / F7 | Recenter / toggle VR |
| Ctrl+F7 | Settings |
| Ctrl+F5 | Tracked body/IK ↔ hidden body/IK off |
| Ctrl+F4 | Physical contact damage |
| Ctrl+F3 | Older tracked trigger-attack comparison; starts OFF |
| F1 / F2 | UI/markers/reticle correction / stereo visibility correction |
| F5 / F9 | Auxiliary-render comparison / shared flashlight shadows (factory OFF) |
| F10 / F11 | HUD visibility / stretching correction (default ON) |
| F12 / Insert | Temporal-history comparison / water/reflection histories |
| F4 / F8 | Bounded pose / shader diagnostics |

Rendering comparisons can reintroduce known visual issues. The accepted asynchronous GPU-copy and allocator optimizations remain in place.
