# Project Breach

A five against five tactical shooter for Unreal Engine 5.9. Attack or defend two sites in full matches against bots, or warm up on the range. It is an alpha: playable from start to finish, with placeholder animations.

## Set up

You need Windows, Unreal Engine 5.9 with Templates and Feature Packs, a Visual Studio C++ toolchain that Unreal Engine 5.9 supports, and [Git LFS](https://git-lfs.com).

1. Clone the repository with Git LFS installed. The "Download ZIP" button may leave out the real asset files.
2. Copy Epic's template assets from your own engine. They can't be shared here:

   ```
   powershell -ExecutionPolicy Bypass -File Tools\Get-EpicContent.ps1
   ```

3. Compile, or open `FPSgame.uproject` and let Unreal compile it, then close the editor:

   ```
   "<UE_5.9>\Engine\Build\BatchFiles\Build.bat" FPSgameEditor Win64 Development "-Project=<path>\FPSgame.uproject"
   ```

4. Make the characters, which are built on Epic's mannequin:

   ```
   powershell -ExecutionPolicy Bypass -File Tools\BuildContent.ps1 characters
   ```

5. Open `FPSgame.uproject` and press Play.

## Controls

| Key | Action |
|---|---|
| WASD | Move |
| Mouse | Fire and scope |
| Space / Ctrl | Jump / crouch |
| Shift / Alt | Walk quietly / sprint |
| R | Reload |
| 1 to 5 | Weapons and equipment |
| B / G | Buy / drop |
| E / F | Use / inspect |
| Tab | Scores |
| Esc or P | Menu |

## Read more

- [ARCHITECTURE.md](ARCHITECTURE.md): how the code fits together
- [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md): what is finished, and how it was checked
- [TODO.md](TODO.md): what is still open
- [Tools/ContentBuild/README.md](Tools/ContentBuild/README.md): the scripts that generate the art, sound and maps

## Licence

The code and the assets in this repository are under the [GNU General Public License, version 3](LICENSE), with an [extra permission for Unreal Engine](LICENSE-EXCEPTION.md). In short: you can use, change and share them, also for money, but if you share a version of your own, you have to share its source code under the same licence. The extra permission lets you combine them with Unreal Engine, which isn't under the GPL.

That doesn't cover Unreal Engine or Epic Games' template assets, which stay under the Unreal Engine EULA. The game uses Epic's mannequin and its animations. They aren't in this repository, and neither are the characters built from them.

Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.
