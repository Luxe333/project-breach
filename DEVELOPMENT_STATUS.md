# Development status

Project Breach 0.1.1, Unreal Engine 5.9.0. Last updated 28 December 2026.

**The game is playable from start to finish**: main menu, matches against bots, private lobbies over the network, dedicated
server, practice range, replays. Everything below marked "verified" was run, not assumed; how is stated next to it.

## Starting it

| What | How |
|---|---|
| Editor | open `FPSgame.uproject`, press Play (the main map opens by default) |
| Standalone game | `Builds\Development\Windows\FPSgame.exe` after running `Tools\Package.ps1` |
| Dedicated server | see "Running a dedicated server" in `ARCHITECTURE.md` |

Default keys: WASD move, Shift walk quietly, Alt sprint, Ctrl crouch, Space jump, mouse fire and scope, R reload, B supply,
1 to 4 weapons, G drop, E use, F inspect, Tab scores, Esc menu. All can be changed in the settings. Players who bunny hop a
lot put Jump on the mouse wheel as well: Settings > Key bindings > "Jump (alternative)".

The two objective sites are **C** (the Pumphouse, teal) and **D** (the Gantry, amber).

## Milestones

| Milestone | State |
|---|---|
| 1 Foundation | done |
| 2 Playable FPS | done |
| 3 Tactical gameplay | done |
| 4 Multiplayer | done, dedicated server through the editor binary only (see limitations) |
| 5 Competitive systems | done, online services are interfaces with local implementations |
| 6 Map and presentation | done in an original, stylised look; animation clips are placeholders |
| 7 Testing and optimisation | automated tests, network, balance and performance measured; no test with ten people yet |

## What exists and how it was checked

| Area | State | Check |
|---|---|---|
| Movement: walk, sprint, crouch, jump, air control, landing, weapon weight | verified | played by script, replicated to clients |
| Air strafing and bunny hopping | verified | scripted hops on the range, unit test, no movement corrections at 60 ms round trip |
| Recoil, spread, stance and movement penalties | verified | unit tests (determinism, recovery, stances), range |
| 12 firearms, 5 utility items, armour, purge kit | verified | every weapon bought, held and rendered; catalog test |
| Server-side shots, rewinding, penetration, armour, falloff | verified | unit tests, live test with and without rewinding |
| Smoke, flash, frag, fire, decoy | verified | used on the range, rendered; decoy only through tests and logs |
| Rounds, two sites, seating and purging the Core, half-time, overtime, rematch | verified | complete bot matches, unit tests |
| Economy, supply menu, refunds, presets | verified | clicked and typed through the menu, server log |
| Dedicated server, listen server, password, join by address | verified | separate processes on one machine |
| Spectating, late joining, replays | verified | separate processes, replay recorded and operated |
| HUD, scoreboard, reports, all menus and settings | verified | screenshots of every page, every widget built in a test |
| Bots in three difficulties | verified | hundreds of rounds |
| Industrial Divide, Dry Dock Range, menu scene | verified | rendered, navigation test from every start to every goal |
| Local career, rating, match history | verified | two complete matches recorded |

## Measurements

Frame rate, 1920 x 1080, GeForce RTX 3050 and Ryzen 5 5500, ten characters in combat, uncooked editor binary:

| Quality | Average | 1 % low |
|---|---|---|
| Epic | 113 fps | 102 fps |
| High | 194 fps | 154 fps |
| Medium | 183 fps | 146 fps |

Hit registration, target running at 5.6 m/s in 24 m distance, sidearm, shots aimed by script at what the client drew:

| Round trip | Rewinding | Hits |
|---|---|---|
| 0 ms | on | 34 of 38 |
| 120 ms | on | 28 of 34 |
| 120 ms | off | 10 of 44 |

Balance between sides with regular bots, 79 rounds: attack 48 %, defense 52 %. Rounds end by elimination (78 %), purge (13 %)
and time (9 %).

Movement on the range, scripted at 100+ fps (running speed 560 cm/s):

| Input | Horizontal speed |
|---|---|
| jump tapped repeatedly while holding W | 560 cm/s kept through every hop |
| strafe key and a steady turn of about 110 degrees per second | +90 cm/s per second, up to the ceiling of 812 cm/s |
| one jump per landing, pressed a little late | 536 to 550 cm/s, a little lost at each landing |

Walking distance to the sites: attack 78 m to both, defense 47 m to C and 46 m to D.

## Limitations

* **Dedicated server executable**: the launcher version of the engine has no server libraries. The target `FPSgameServer`
  exists but needs an engine built from source. The editor binary with `-server` was used instead.
* **No matchmaking**: there is no backend. The menu says so and keeps the buttons disabled. Ranks and career are local
  files and labelled as unofficial.
* **Placeholder animations**: movement, reload and death clips are Epic's template animations. They are shared by weapons
  of a family, so reloads do not match every magazine. Inspection, recoil, sway, crouching and the left hand are original
  and procedural.
* **No voice lines**: both factions have written voice direction, nothing is recorded. Announcements are tones.
* **Sound was checked by measurement, not by ear**: all sounds are synthesised, free of clipping and silence, but nobody
  has listened to the mix yet.
* **Network tests ran on one machine** with emulated delay and loss, with at most two human clients.
* **Keyboard and mouse only**: no gamepad support.
* **English only**: all text is prepared for localisation, nothing is translated.

## Known issues

* First use of an effect or weapon in the editor can stall while shaders compile. A packaged build does not do this.
* Bots do not save weapons for the next round and do not play together as a pair on purpose.
* Bodies are simulated on each client separately, so they may lie differently for different players.

## Knife, weapon finishes, coins and cases (2026-12-18)

| Feature | State | Verified by |
|---|---|---|
| Knife (SKUA, key 3; utility moved to 4, Core to 5) | verified | range dummies: slash 34, thrust 58, thrust from behind kills, 49 through armour, held slash repeats every 0.48 s; server-validated with lag compensation |
| Knife animation | verified | screenshots: scripted first-person stroke, procedural third-person arm swing |
| 28 original procedural finishes, 5 rarities (Ripple, Swell, Surge, Breaker, Maelstrom) | verified | in-game first person, inspect, menu previews |
| Finishes replicate; dropped weapons keep their finish; bots wear random ones (35%) | verified | dedicated server + client: identical finish lists |
| Coins: 5 per round + 2 per elimination, max 15 | verified | bot match: "+5 coins for your locker" in the round report, Locker.json written |
| Cases (Tideline, Foundry; 50 coins; odds shown) and pressure-gauge opening | verified | screenshots of the whole sequence |
| Inventory page (filters, sort, equip, scrap) | verified | screenshots |
| Radial supply dial (replaces the list buy menu) | verified | screenshots, purchase by click |
| Tests | 29/29 pass | new: Cosmetics.RoundCoins, CaseOdds, Locker, Content; Combat.KnifeRules |

Fixed on the way: weapons of survivors were never destroyed when their body was replaced at round start (orphaned, replicated actors).

Limitations: coins and finishes are stored in `Saved/Profile/Locker.json` with no backend, so the owner can edit them, and a server cannot verify that a client owns the finishes it reports. Bots never use the knife.

Packaged build: `Builds\Development` rebuilt with all of the above (BUILD SUCCESSFUL, 4 min). Checked in the package: inventory, case opening through to equipping, radial dial, knife finish and inspect.

## Bot knowledge and utility (2026-12-27)

| Change | State | Verified by |
|---|---|---|
| Defenders rotate only on attackers their team has seen (`FTacTeamMemory`), and a death no longer reveals the killer's position | verified | unit test `Bots.TeamMemory`; rotations in bot matches |
| Bots use every throwable they carry, attackers also the frag | verified | bot matches: 6.4 throws per round instead of 3.6 |
| Defenders deny the choke point a noise comes from | verified | bot matches: all six points of Industrial Divide used |
| A throw that is not possible no longer uses up the attempt | verified | bot matches: throws are repeated after an interruption |
| Tests | 30/30 pass | new: Bots.TeamMemory; Content.Maps also asks for choke points |

Balance with regular bots, measured the same way before and after: attack won 75 % of 194 rounds before and 61 % of 251
rounds after. The 48 % further up is older and no longer holds. Attackers still win too often.
