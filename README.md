# Anim Watch

Logs which animation files the game loads and unloads, to find the cause of crashes.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file into a new folder in `modloader`, for example `modloader/Anim Watch/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the file again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.AnimWatch.asi: logs which animation files GTA San Andreas 1.0 US loads and unloads, to help find the
cause of crashes in the animation update.

Animations come in blocks, one per .ifp file. CAnimManager::LoadAnimFile reads a file into its block, and
CAnimManager::RemoveAnimBlock frees the animations of a block. When a block is freed while a ped or a vehicle still
plays one of its animations, the next animation update reads freed memory and the game crashes in
RpAnimBlendClumpUpdateAnimations. So before each unload we look through every ped and vehicle for an animation from
that block, and log each one we find, with its model.

A slot of a pool can be marked as used while its entity is being created or deleted, with pointers that are not
valid yet. We check every pointer we follow with IsBadReadPtr before reading through it.

The log is AppRecipes.AnimWatch.log, next to the .asi. We only read game data and change no behaviour.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x4D15E0` | `CLUMP_FIRST_ASSOCIATION` | RpAnimBlendClumpGetFirstAssociation(RpClump *), cdecl |
| `0x4D3F40` | `REMOVE_ANIM_BLOCK` | CAnimManager::RemoveAnimBlock(int index), cdecl |
| `0x4D47F0` | `LOAD_ANIM_FILE` | CAnimManager::LoadAnimFile(RwStream *, bool, const char (*)[32]), cdecl |
| `0xB4EA30` | `ANIM_BLOCK_COUNT` | CAnimManager::ms_numAnimBlocks |
| `0xB4EA40` | `ANIMATIONS` | CAnimManager::ms_aAnimations, 2500 CAnimBlendHierarchy of 0x18 bytes |
| `0xB5D4A0` | `ANIM_BLOCKS` | CAnimManager::ms_aAnimBlocks |
| `0xB7CD98` | `PLAYER_PED` | CWorld::Players[0].m_pPed |

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
