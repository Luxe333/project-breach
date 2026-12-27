# Architecture

Project Breach is a server-authoritative 5v5 tactical shooter on Unreal Engine 5.9.0. This file explains how the parts
fit together and why. What is finished and what is not is in `DEVELOPMENT_STATUS.md`, open work in `TODO.md`.

## Modules

| Module | Contents | Loaded by |
|---|---|---|
| `FPSgame` | All gameplay, networking, bots, effects. Knows nothing about widgets. | everything |
| `FPSgameUI` | HUD, menus, replay overlay, written in C++ on UMG and Slate. | clients only |
| `FPSgameTests` | Automation tests. | editor only |

Feature folders are the include root (`#include "Weapons/TacFirearm.h"`). Every class carries the prefix `Tac`.

The gameplay module never links against the UI module. It names the HUD classes as soft paths in the project settings
and raises events. The HUD listens and calls the same public functions a bot would call.

```
Source/FPSgame
  Core        types, gameplay tags, UTacContent (entry point to all data assets)
  Data        definitions of data assets: items, rules, movement, surfaces, factions, input
  Movement    predicted character movement
  Weapons     firearms, recoil and spread maths, ballistics
  Character   body, health, hitboxes, inventory, interaction, animation, viewmodel, footsteps
  Equipment   thrown utility, smoke and fire volumes, pickups
  Objectives  facilities, Breach Core, objective rules
  Match       game mode, game state, player state, match format, travel
  Economy     purchases, refunds, round income, buy zones
  Player      player controller, team view, replay controller, menu mode
  AI          bots and their coordinator
  Online      interfaces for matchmaking and profiles with local implementations
  FX          client-side effects
  Settings    project settings and user settings
  Dev         script runner for automated play tests
```

## Content is data

`UTacProjectSettings` (Project Settings > Game > Tactical Shooter, stored in `Config/DefaultGame.ini`) is the single
place that ties code to content. The title of the game is stored there and nowhere else, so renaming it is one edit.

`UTacContent` loads what the settings name, once, and keeps it. Its accessors never return null: a missing asset is
replaced by class defaults, so headless tests and broken content still run instead of crashing.

| Asset | Type | Holds |
|---|---|---|
| `Data/DA_ItemCatalog` | `UTacItemCatalog` | every item, in network order |
| `Data/Items/DA_*` | `UTacFirearmDefinition`, `UTacThrowableDefinition`, `UTacGearDefinition` | all numbers of one item |
| `Data/Rules/DA_Rules_*` | `UTacMatchRules` | match format, phase lengths, money |
| `Data/DA_Movement` | `UTacMovementConfig` | speeds, acceleration, penalties |
| `Data/DA_Surfaces` | `UTacSurfaceLibrary` | penetration, effects and sounds per surface |
| `Data/DA_Hitboxes` | `UTacHitboxSet` | capsules between bones |
| `Data/DA_InputConfig` | `UTacInputConfig` | actions and default keys |
| `Data/Factions/*` | `UTacFactionDefinition` | meshes, materials, colours, voice direction |
| `Data/DA_Presentation` | `UTacPresentationSet` | shared sounds and effects |
| `Data/DA_Interface` | `UTacInterfaceSet` | symbols and patterns of the interface |

A new weapon is a new data asset in the catalog. No code is involved unless it behaves in a new way.

## Match flow

`ATacGameMode` only sequences phases. The pieces it sequences are separate and testable:

```
WaitingForPlayers -> Warmup -> Staging -> Live -> (Breach) -> Debrief -> Staging ... -> MatchOver
                                 ^ buy       ^ Core seated      ^ income, report
```

* `TacMatchFormat` holds the arithmetic: half-time, overtime, match point, winner. Pure functions.
* `UTacObjectiveRules` decides what a round is about. `UTacBreachRules` implements the two-site mode. A new mode is a
  new subclass, named in a `UTacMatchRules` asset.
* `UTacEconomyComponent` owns every movement of money. It exists on the server only.
* `UTacBotManager` fills teams and coordinates bots.
* `ATacGameState` replicates phase, server time of its end, score, history and the public state of the objective. Who
  carries the Core is deliberately not part of it: defenders could read it from memory.

Team-only knowledge (health, money and equipment of team-mates) travels through `UTacTeamViewComponent`, which belongs
to the player controller and is therefore never sent to the other team.

## Firing a shot

Four things that games often mix up are separate here. Each has its own data and its own code:

| | Data | Code | Affects bullets |
|---|---|---|---|
| Recoil pattern | `FTacRecoilProfile::Pattern` | `TacGunMath`, spray state | yes, deterministic |
| Accuracy deviation | `FTacAccuracyProfile` | `TacGunMath`, seeded by shot id | yes, seeded |
| Camera recoil | `FTacCameraRecoil` | `UTacViewmodelComponent` | no |
| Weapon animation | `FTacViewmodelRecoil` | `UTacViewmodelComponent`, springs | no |

The pattern is a list of cumulative offsets: entry N says where round N of a held spray lands. It is learnable because
it never changes. Deviation depends on stance and movement and is derived from a seed both sides know.

```
owning client   ATacFirearm::FireOnce
                  FTacShotRequest: shot id, weapon clock, view time, origin, aim, stance (all quantised)
                  predicts spray, tracer, muzzle flash, ammunition      -> ServerFire (reliable)
server          ValidateShot: held, ready, phase, reloading, ammunition, rate of fire, timestamp, sprinting
                  ValidateOrigin: near the server's own eye position, no wall in between
                  ResolveShot: the same maths as the client, from the same quantised inputs
                  TacBallistics: trace the world, rewind hitboxes, penetrate surfaces and bodies
                  damage, armour, kill, statistics                      -> MulticastShotEffect (unreliable)
other clients   replay the effect from origin, direction and seed
```

The client never reports hits. It describes what the shooter did; the server decides what that means.

**Lag compensation.** `UTacHitboxComponent` records the capsules of every character each server tick.
`UTacHitboxSubsystem::Raycast` tests against the pose at the time the shooter was seeing, limited by
`MaxLagCompensation` (0.25 s). Walls are always tested in the present, smoke as well. Measured with the script runner
(target running at 5.6 m/s, 24 m away): 89 % hits without latency, 82 % at 120 ms round trip, 23 % at 120 ms with
rewinding switched off.

**Clock.** Shot times use integer ticks (`TacClock`). Rate-of-fire checks and recoil recovery therefore do not depend on
the frame rate of either side.

## Movement

`UTacCharacterMovement` adds quiet walking, sprinting and a landing penalty to the engine's predicted movement. All
three travel through the saved-move system, so corrections replay correctly. Speeds depend on the held weapon.
`bMovementTimeDiscrepancyDetection` is on, which catches clients that run their clock too fast.

Crouching is not a toggle of a capsule alone: the eye height is interpolated the same way on both sides, because bullets
start at the eye.

**Air strafing and bunny hopping.** In the air the input only adds speed along its own direction, up to
`AirStrafeSpeed` (`UTacCharacterMovement::AirStrafe`). Holding forward therefore gains nothing; strafing in time with a
smooth turn of the view gains speed with every hop, up to `MaxAirSpeedScale` times running speed. A jump pressed up to
`JumpBufferTime` before landing is kept (`ATacCharacter::ClearJumpInput`) and carried out on the first move on the floor;
that landing skips ground friction and the landing penalty. Everything depends on the acceleration, rotation and jump
flag that every saved move already carries, so the server replays it exactly. Shooting while airborne or faster than
running speed stays inaccurate, so hopping is a way to move, not to fight. All values are in `DA_Movement`; setting
`JumpBufferTime` to 0 and `bAirStrafing` to false restores plain movement. Releasing the jump key does nothing
(`ATacCharacter::StopJumping`): jumps have one height, and a mouse wheel notch presses and releases in the same frame.

## Thrown utility

The server simulates flight, fuse and effect (`ATacThrownProjectile` and subclasses). `UTacTossMovement` makes sure
that nothing comes to rest on a wall.

Smoke and fire are grids filled by a flood fill from the replicated origin. Every machine runs the same fill, so a cloud
costs one actor and one location on the network, flows around corners and never leaks through walls. The sight of bots,
the flash device and the "through smoke" mark in the kill feed ask the same grid that draws the puffs, so what hides a
player on screen hides them in logic.

## Characters and animation

`ATacCharacter` wires components together and turns intent into calls. `UTacAnimInstance` is a native animation graph:
eight-way walk and jog sets blended by speed and direction, aim offset, layered actions, procedural crouch, and IK that
puts the left hand on the support point of whatever weapon is held. It evaluates on the server as well, so hitboxes
follow what players see. All clips come from `UTacAnimationSet`; replacing the placeholder clips needs no code.

Deaths start with a short stagger clip and continue as a ragdoll on each client. Bodies never block players or bullets.

First-person arms and weapon use the engine's first-person rendering (own field of view, scaled towards the camera), so
they do not clip into walls. `UTacViewmodelComponent` reads gameplay state and never writes it.

## Interface

Widgets derive from `UTacWidget` and build themselves in C++. Colours, fonts and text formats are in `TacStyle`,
so a visual change is made once. `ATacMatchHUD` owns the layers: overlay, scoreboard, supply menu, pause menu, report.
HUD elements get an `FTacHudContext` once per frame and only touch widgets whose value has changed.

## Bots

`ATacBotController` plays through the public interface of a character: same triggers, same movement, same shop. It
knows only what it has seen (view cone, line of sight, smoke, blindness) or heard. `UTacBotManager` assigns sites, sends
lurkers, shares sightings. `FTacTeamMemory` holds what a team has really seen: defenders rotate on that, never on where
attackers are. When somebody dies, the team learns where it happened, not where the killer stands.

`ATacTacticalPoint` actors in the map give bots positions to hold, routes, smoke targets and choke points. Attackers throw
smoke, flash and frag on their way in. Defenders throw at the choke point a noise comes from, or at the noise itself. A
throw that is not possible uses nothing up, and nobody throws a damaging item next to a team-mate.

Difficulty changes reaction time, aim speed, aim error, share of headshots and recoil control. Bots never cheat with
information or damage.

## Online services

The game talks to two interfaces in `Online/TacOnlineServices.h`:

* `ITacMatchmakingService`: queues, search state, tickets. `FTacOfflineMatchmaking` is what ships: it reports that no
  service is connected, the menu shows that text and disables the buttons. Nothing pretends to search.
* `ITacProfileService`: career, rating, history. `FTacLocalProfile` stores them in `Saved/Profile/Career.json`.
  The interface names the source next to the rank, because a file on the player's own disk proves nothing.

To connect a backend, implement the interfaces and swap them in `UTacOnlineSubsystem::Initialize`. A real ranked mode also
needs results reported by the dedicated server, not by clients. `ATacGameMode::WriteMatchReport` already writes such a
summary (`Saved/MatchReports/*.json`) on whatever machine runs the match.

`OnlineSubsystemNull` is disabled in the project file: it would put the name of the computer into the network id of
every player. `UTacLocalPlayer` keeps it out of the player name.

## Running a dedicated server

The launcher version of the engine contains no server libraries, so the target `FPSgameServer` only builds with an
engine compiled from source. Until then the editor binary acts as a full dedicated server:

```
UnrealEditor-Cmd.exe <path>\FPSgame.uproject /Game/Tac/Maps/L_IndustrialDivide?Bots=5 -server -log -port=7777
```

Clients join through Play > Join a server, or with `open <address>:7777` in the console.

| Option | Meaning |
|---|---|
| `?Bots=N` | fill both teams up to N players with bots |
| `?BotSkill=0..2` | recruit, regular, veteran |
| `?Rules=DA_Rules_Casual` | asset in `/Game/Tac/Data/Rules` |
| `?Password=xyz` | private lobby |
| `?Record=1` | record a replay of every match |
| `?AutoStart=1` | start without waiting for a human |
| `?TimeScale=X` | faster clocks, for tests |

`listen` as first option turns a normal client into a host. The menu builds these options in one place
(`FTacMatchSetup::ToOptions`), where user input is also stripped of everything that has a meaning in a URL.

## Replays

`?Record=1` uses the engine's replay system, which stores the regular replication stream. `ATacReplayController` plays
it back with first-person views, a free camera, pause and skipping. Files are in `Saved/Demos`.

## What the server checks

| Attempt | Answer |
|---|---|
| shooting too fast, while reloading, without ammunition, while frozen | shot ignored, ammunition given back |
| shooting from somewhere else or through a wall | origin replaced by the server's |
| claiming a better stance than possible | stance recomputed from the server's movement |
| claiming an old view to hit the past | rewinding limited to `MaxLagCompensation` |
| buying outside the zone, the time, the side or the budget | refused with a reason |
| using the objective from a distance | range and state checked during the whole interaction |
| speeding up the clock | movement time discrepancy detection |
| reading enemy money, health or the Core carrier | never sent |

## Performance choices

The target is 144 fps on mid-range hardware. No global illumination, no virtual shadow maps, no Nanite: the sky light
carries bounced light instead. Each character is one skinned mesh with its gear merged in and four levels of detail. Smoke
is masked, not translucent, so it costs the same on every quality level and hides equally well. Effects are small bursts
with a distance limit. Numbers are in `DEVELOPMENT_STATUS.md`.

## Content pipeline

Everything under `Content/Tac` is generated by the Python scripts in `Tools/ContentBuild`. See the README there. Editing
generated assets by hand works, but the next run of the same step overwrites them.

## Tests and tools

* `FPSgame.*` automation tests: gun maths, damage, lag compensation, penetration, match format, round decisions, economy,
  rating, travel options, all content references, baked navigation, construction of every widget.

  ```
  UnrealEditor-Cmd.exe FPSgame.uproject -ExecCmds="Automation RunTests FPSgame.;Quit" -unattended -nullrhi -nosound
  ```
* `UTacScriptRunner` plays the game from a text file (`-TacScript=<file>`): keys, mouse, clicks, typing, frame-time
  measurements, aimed shots. It routes input the way real input arrives, so menus are tested as well. Not in Shipping.
* Bot soak tests at fixed time step run about twelve times faster than real time:
  `-server -nullrhi -benchmark -fps=64` with `?AutoStart=1?Bots=5`.
* Console: `TacScreen supply|pause|settings|scores|result|none` and `TacPage 0..4` open screens directly.

## Cosmetics and the knife

- `Cosmetics/TacCosmetics`: `UTacSkinDefinition` (material overrides per slot, UI swatch), `UTacCaseDefinition` (odds, `Roll`), `UTacCosmeticsCatalog` (coin rules, scrap values; finishes travel as a 16-bit index).
- `Cosmetics/TacLocker`: `FTacLocker` (pure logic, JSON) and `UTacLockerSubsystem` (local file, `OnChanged`). The client sends `ServerSetCosmetics` at join; the server validates it into `ATacPlayerState` and dresses weapons in `UTacInventoryComponent::GiveWeapon`. `ATacWeapon::Skin` replicates; pickups and saved loadouts carry it. Coins are sent per round by `ATacGameMode::AwardRoundCoins` → `ClientRoundCoins`.
- `Weapons/TacMelee`: strike = `ServerStrikeStarted` (cosmetic) + `ServerStrike` after the wind-up (rate, origin and rewind checks, cone search via `UTacHitboxSubsystem`).
- Content: `Tools/ContentBuild/cosmetics.py` (finish table) → `build_cosmetics.py` (M_Tac_Skin / M_Tac_SkinIcon share one HLSL pattern, new pipeline step `cosmetics` after `data`).
- UI: `Menus/TacInventory` (inventory, cases, pressure gauge), `Menus/TacSupplyMenu` (radial dial), `Widgets/TacShape`.
- Dev script commands: `coins N`, `grantskin`/`equipskin Name`, `unbox Case`, `skins`, `camera x y z yaw pitch`, `pawn fire|alt`.
