# GTA4KeepDents

Keeps the dents on cars when you alt-tab out of **GTA IV: The Complete Edition** in fullscreen.
Without it, every car looks repaired when you tab back, although its engine is still damaged.

There are no settings and no keys: install it and play.

## Install

Works on game versions **1.2.0.59** (the one Steam installs today) and **1.0.8.0**.
Version 1.0.7.0 does not need it: the game already keeps the dents there.

To check yours, right-click `GTAIV.exe` > Properties > Details > File version.

FusionFix versions after 5.1.2 keep the dents by themselves, on up to 40 cars, so you don't need this mod with them.

1. Install an ASI loader, such as [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
   Skip this if you have [FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix), which already includes it.
2. Download the zip from [Releases](https://github.com/fromthemoonx/GTA4KeepDents/releases/latest).
3. Extract it into the folder that has `GTAIV.exe`.

To uninstall, delete the `GTA4KeepDents` files from the game's `plugins` folder.

## How it works

The game keeps dents in 16 textures, one per dented car. When the graphics device is lost (aka the user tabs out), it deletes them and later
makes blank ones. The plugin keeps a copy of each and puts it back on its car after the reset.

The game itself shows dents on at most 16 cars at once. The plugin does not change that.
If another mod raises that limit, the plugin leaves the dents to it.

## If it does not work

Look at `GTA4KeepDents.log` in the `plugins` folder and share it. On a game version it does not recognise, the plugin stays off.

## Credits

- Code patterns: [FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix).
- [MagicAl6244225](https://github.com/MagicAl6244225) made the upgrade in FusionFix that keeps the dents and raises the limit
  from 16 to 40 cars ([#1774](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix/pull/1774)).

## License

[GPL-3.0](LICENSE). The source code is in [`src`](src).
