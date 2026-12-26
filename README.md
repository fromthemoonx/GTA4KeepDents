# GTA4KeepDents

Keeps the dents on cars when you alt-tab out of **GTA IV: The Complete Edition** in fullscreen.
Also for a game downgraded to 1.0.8.0. Without it the game makes every car look repaired, although its engine stays damaged.

## Install

| Game version | |
| --- | --- |
| 1.0.8.0 | [v1.0.0](https://github.com/fromthemoonx/GTA4KeepDents/releases/tag/v1.0.0-gta-1.0.8.0) |
| 1.2.0.59, the one Steam installs today | No release yet: this build still has to be tested in the game |
| 1.0.7.0 and 1.0.4.0 | Not needed: these keep their dents by default |

To check yours, right-click `GTAIV.exe` > Properties > Details > File version. On a version it does not recognise, the plugin
stays off.

1. Install an ASI loader, such as [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
   [FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix) already includes it.
2. Download the zip and extract it into the folder that has `GTAIV.exe`.

To uninstall, delete the `GTA4KeepDents` files from `plugins`. There are no settings.
If something does not work, look at `GTA4KeepDents.log` in the same folder.

## How it works

The game keeps dents in 16 textures, one per dented car. When the graphics device is lost, it deletes them and later
makes blank ones. The plugin keeps a copy of each and puts it back on its car after the reset.

The game itself shows dents on at most 16 cars at once. The plugin does not change that.

## Credits

Code patterns: [FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix).

## License

[GPL-3.0](LICENSE). The source code is in [`src`](src).
