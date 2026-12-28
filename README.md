# Anim Watch

Writes a log of the animation files that are loaded and unloaded while you play. It is a tool for modders who look for the cause of a crash in the animations. Nothing in the game changes.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.AnimWatch.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Anim Watch`, and copy `AppRecipes.AnimWatch.asi` into it.
4. Start the game. Then open `AppRecipes.AnimWatch.log`, which is in the same folder. There are two lines that start with `Watching` when the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## How it works

**The problem.** Animations come in blocks, one for each `.ifp` file. When a block is unloaded while a person or a vehicle still plays one of its animations, the next animation update reads freed memory, and the game crashes in `RpAnimBlendClumpUpdateAnimations`. The place of the crash does not show which file was unloaded.

**What we do.** We write a line to the log for each block that is loaded or unloaded. Before a block is unloaded, we look at every person and vehicle for an animation from that block. For each one that we find, there is a line that starts with `STILL IN USE`, with its model and the number of the animation.

While something is being created or deleted, its entry in the lists of the game can contain pointers that are not valid yet. We check each pointer with `IsBadReadPtr` before we read through it.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x4D15E0` | `CLUMP_FIRST_ASSOCIATION` | RpAnimBlendClumpGetFirstAssociation(RpClump *), cdecl |
| `0x4D3F40` | `REMOVE_ANIM_BLOCK` | CAnimManager::RemoveAnimBlock(int index), cdecl |
| `0x4D47F0` | `LOAD_ANIM_FILE` | CAnimManager::LoadAnimFile(RwStream *, bool, const char (*)[32]), cdecl |
| `0xB4EA30` | `ANIM_BLOCK_COUNT` | CAnimManager::ms_numAnimBlocks |
| `0xB4EA40` | `ANIMATIONS` | CAnimManager::ms_aAnimations, 2500 CAnimBlendHierarchy of 0x18 bytes |
| `0xB5D4A0` | `ANIM_BLOCKS` | CAnimManager::ms_aAnimBlocks |
| `0xB74490` | `kPools` | CPools: the list of people |
| `0xB74494` | `kPools` | CPools: the list of vehicles |
| `0xB7CD98` | `PLAYER_PED` | CWorld::Players[0].m_pPed |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

There is no test for this add-on.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
