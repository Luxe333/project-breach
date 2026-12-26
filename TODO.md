# To do

Ordered by how much each item would improve the game. Finished work is in `DEVELOPMENT_STATUS.md`.

## Needs people or equipment

- [ ] Play a match with ten people, or at least two computers. Everything so far ran on one machine.
- [ ] Listen to the mix on headphones: loudness of weapons against footsteps, distance, announcements.
- [ ] Let experienced players judge recoil patterns and weapon prices. The numbers are consistent, not tuned by play.
- [ ] Check the frame rate of the packaged game on weaker and on faster computers.

## Content

- [ ] Own animation clips: locomotion, reloads per weapon, throws, deaths. `UTacAnimationSet` is ready for them.
- [ ] Voice lines for both factions (direction is written in `DA_Faction_*`), with captions.
- [ ] Doors, cables, signs and other small details on Industrial Divide.
- [ ] A second competitive map.
- [ ] Wear and paint variants for weapons.

## Online

- [ ] Build `FPSgameServer` with a source build of the engine and run it on a Linux host.
- [ ] A backend behind `ITacMatchmakingService` and `ITacProfileService`: accounts, queues, server allocation, results
      reported by the server. Replace the unique net id at the same time.
- [ ] Reconnecting to a running match with the same score and money.
- [ ] Vote to kick, vote for a map, chat.
- [ ] Statistical checks on the server for impossible aim, based on the match reports.

## Gameplay

- [ ] Bots: save expensive weapons in lost rounds, fight for trades as pairs, use the decoy.
- [ ] More than one spectator view after death: free camera for practice, map overview for observers.
- [ ] A mode without economy for quick practice of aim. `UTacObjectiveRules` is the place for it.

## Interface

- [ ] Gamepad navigation.
- [ ] Translations. All text already uses `LOCTEXT`.
- [ ] Colour choices for colour-blind players. Sides already differ in shape, not only in colour.
- [ ] Overview map while holding Tab.

## Technical

- [ ] Continuous integration that runs the `FPSgame.*` tests and a bot match for every change.
- [ ] Put the project under version control with Git LFS for `Content`. It is not a repository yet.
- [ ] Replication Graph or Iris once more than ten players are needed.

## After the cosmetics milestone
- A 3D inspect view for finishes in the menu (previews are 2D silhouettes for now).
- Bots using the knife at close range.
- Server-side ownership checks for finishes once a backend exists.
