# SpaceNet

**SpaceNet** is a world editor for **Gothic 1**, **Gothic Sequel** and **Gothic 2: Night of the Raven**.
It opens a world (.ZEN) right in the game engine, so you see it as it looks in the game, and lets you place, move and
set up objects, waypoints, light and materials.

SpaceNet grew out of Spacer.NET, the editor made by Liker.

The code is in two repositories:

- **SpaceNet_Union**, this one: the editor itself (C++) and `SpaceNet.exe`, which starts the game with it;
- **SpaceNet_Interface**: the windows of the editor (C#).

## Features

- Runs as a program, `SpaceNet.exe`. No mod and no mod starter is needed.
- Gizmo: move and rotate objects and waypoints with the mouse. Keys `1` and `2` switch between moving and rotating.
- Group selection: frame several objects, then move or rotate them together.
- Interface in Ukrainian, English, German, Polish and Czech.

## Install

The game needs Union 1.0l or newer.

| File | Folder of the game |
| --- | --- |
| `SpaceNet.exe`, the folder `SpaceNet`, `SPACENET.PATCH` | `system` |
| `SpaceNet.vdf` | `Data` |
| `spacer_net.ini` (Gothic 1 and 2) | `system` |

Start `SpaceNet.exe`.

Keep the folder `SpaceNet` next to `SpaceNet.exe`: it has the two DLLs of the editor. Do not put them into `Autorun`,
or the editor will also start in the normal game.

The editor takes files from `_work` first and only the missing ones from `*.vdf`, so a saved world is opened even if
`worlds.vdf` has a world of the same name. Fonts (`FONT_*`) are the exception. A damaged model,
animation or texture is replaced by its copy from the archives; if there is no copy, it is not loaded and the info window says so.
The game itself is not affected.

**Gothic 1 and 2:** remove the mod version of the editor, `Data\ModVDF\SpacerNET.mod`. To keep your old `spacer_net.ini`,
delete the line `VDF=` in it (GothicStarter lists every ini that has this line). Do not rename the ini: the GD3D11 renderer recognises the editor by it.

**Gothic Sequel:** if the game crashes in `ZGAMEPAD.DLL`, add to the section `[PLUGINS]` of `system\SystemPack.ini`:

```ini
IgnoreList = ZGAMEPAD.DLL
```

## Build

You need:

- Visual Studio 2022 or its Build Tools with the C++ (x86) tools, and Python 3;
- Union SDK 1.0l with the DirectX 7 SDK. If it is not in `%ALLUSERSPROFILE%\Union\SDK`, create `build_local.cmd`
  next to the scripts with the line `set "SDK=<folder that contains Union\v1.0l and DirectX7>"`;
- the repository SpaceNet_Interface in the same folder as this one, built with its `build.cmd`.
  Another place is set in `build_local.cmd`: `set "INTERFACE=<folder of SpaceNet_Interface>"`;
- `SpacerNET.mod` and `spacer_net.ini` of the
  [SpacerNET release](https://forum.worldofplayers.de/forum/threads/1557793-WORLD-EDITOR-Spacer-NET) for Gothic 1,
  put into the folder `original`. Models, textures and engine patches are taken from there:
  they are not stored in this repository.

First take the files of the release, for all games at once:

```bat
python package_resources.py
```

Then build the game you need. The results are written outside, into folders next to this repository:

| Game | Commands | Result |
| --- | --- | --- |
| Gothic 1 | `build_g1_union.cmd`, `build_g1_exe.cmd` | `..\Bin_G1` |
| Gothic Sequel | `build_g1a_union.cmd`, `build_g1a_exe.cmd` | `..\Bin_G1A` |
| Gothic 2 | `build_g2a_union.cmd`, `build_g2a_exe.cmd` | `..\Bin_G2A` |

## Folders

| Path | Contents |
| --- | --- |
| `SpaceNet_Union` | the editor, built as `SpaceNet_Union.dll`; the gizmo is in `gizmo.c`, `gizmo.h`, `Gizmo.cpp` |
| `launcher` | `SpaceNet.exe`: starts the game and loads the editor DLLs into it from the folder `SpaceNet` |
| `tests` | tests of the group selection |

## Notes for developers

- `vdfs\Vdfs.h` and `vdfs\Vdfs32g.lib` are not the ones of the SDK: they have the additional function `vdf_getvolumename`.
- Most of the hooks are in `Spacer_Hooks.cpp`. `HOOK ... AS` works for all engines, `CInvoke` with an address only for one.
- `SpacerApp::PluginLoop()` is the main loop, `Export.cpp` has the functions for C#.
- The plugin and the interface pass arguments through a stack: `Stack_PushInt`, `Stack_PushString` and so on.
- The functions of the group selection are described in [docs/GROUP_SELECTION_API.md](docs/GROUP_SELECTION_API.md).

## Credits

- **Liker**: the original Spacer.NET ([postm1/SpacerNET_Union](https://github.com/postm1/SpacerNET_Union)).
- **[Bezimienny111](https://github.com/Bezimienny111)**: group selection.
- **PanGur**: SpaceNet: the separate program, the gizmo, the Gothic Sequel version, the Ukrainian interface.

## License

MIT, see [LICENSE.md](LICENSE.md).
