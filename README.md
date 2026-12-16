# SpaceNet_Union

The engine plugin and the launcher of **SpaceNet**, a world editor (.ZEN) for **Gothic 1** (1.08k_mod),
**Gothic Sequel** (1.12f) and **Gothic 2: Night of the Raven** (2.6).

A fork of Spacer.NET by Liker: [postm1/SpacerNET_Union](https://github.com/postm1/SpacerNET_Union).

The windows of the editor (C#) are in the repository **SpaceNet_Interface**.

## What is new in this fork

- The editor is a program, `SpaceNet.exe`, and not a mod.
- Support of Gothic 1 (1.08k_mod) and Gothic Sequel (1.12f) besides Gothic 2: Night of the Raven (2.6).
- Gizmo: move and rotate vobs, waypoints and groups with the mouse. Keys `1` and `2` switch between moving and rotating.
- Ukrainian interface language (it replaces the Russian one).
- Group selection from the forks of [Bezimienny111](https://github.com/Bezimienny111).

## Folders

| Path | Contents |
| --- | --- |
| `SpaceNet_Union` | `SpacerUnionNet.dll`, the editor inside the engine; the gizmo is in `gizmo.c`, `gizmo.h`, `Gizmo.cpp` |
| `launcher` | `SpaceNet.exe`: carries the DLLs and loads them into the game |
| `tests` | tests of the group selection |

## Build

You need:

- Visual Studio 2022 or its Build Tools with the C++ (x86) tools, and Python 3;
- Union SDK 1.0l with the DirectX 7 SDK. If it is not in `%ALLUSERSPROFILE%\Union\SDK`, create `build_local.cmd`
  next to the scripts with the line `set "SDK=<folder that contains Union\v1.0l and DirectX7>"`;
- the repository SpaceNet_Interface in the same folder as this one, built with its `build.cmd`.
  Another place is set in `build_local.cmd`: `set "INTERFACE=<folder of SpaceNet_Interface>"`;
- `SpacerNET.mod` and `spacer_net.ini` of the
  [SpacerNET release](https://forum.worldofplayers.de/forum/threads/1557793-WORLD-EDITOR-Spacer-NET) for Gothic 1,
  put into the folder `original`. Models, textures, engine patches and `ZWE_CONTROLLER.DLL` are taken from there:
  they have no sources and are not stored in this repository.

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

## Install

The game needs Union 1.0l or newer.

| File | Folder of the game |
| --- | --- |
| `SpaceNet.exe`, `SPACENET.PATCH` | `system` |
| `SpaceNet.vdf` | `Data` |
| `spacer_net.ini` (Gothic 1 and 2) | `system` |

Start `SpaceNet.exe`.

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

## Notes for developers

- `vdfs\Vdfs.h` and `vdfs\Vdfs32g.lib` are not the ones of the SDK: they have the additional function `vdf_getvolumename`.
- Most of the hooks are in `Spacer_Hooks.cpp`. `HOOK ... AS` works for all engines, `CInvoke` with an address only for one.
- `SpacerApp::PluginLoop()` is the main loop, `Export.cpp` has the functions for C#.
- The plugin and the interface pass arguments through a stack: `Stack_PushInt`, `Stack_PushString` and so on.

## Group selection and movement

Enable **Multi selection mode** on the main toolbar. A separate modeless **Group selection and transform** window opens after a world is loaded.
The render viewport keeps its full size. Closing the tool window exits group-selection mode.
The window follows the editor's theme and participates in hiding/showing tool windows.

The initial five group filters are:

- **All objects**: editable scene objects, including objects without visible models.
- **Without movers**: exclude movers and their entire descendant hierarchies.
- **Without WP and freepoints**: exclude waypoints and freepoints.
- **Items only**: oCItem objects and derived classes.
- **VOBs (no items or movers)**: any editable VOB except oCItem and zCMover, including other specialized VOB classes.

The list now has **24 filters**, covering both lists in **VOB List** and the selection filter in the object tree:
WP + freepoints, WP only, freepoints only, oCMOB, dynamic collision enabled, oCMobInter, lights, sounds,
ignore PFX, invisible objects, ignore decals, ignore decals and PFX, decals only, PFX only, zCTrigger, zCZone, oCZoneMusic,
exact `zCVob` instances only, and exact `zCVob` base instances plus `oCMOB` and all its subclasses.
The old selection list labels its oCMobInter test as "Trigger"; the group window explicitly offers oCMobInter and zCTrigger separately.
"Invisible" includes objects with no visual or with showVisual disabled.

The active viewport camera, editor helpers, temporary objects marked not to be archived, and level-composition geometry are excluded from every filter.
Changing the filter immediately removes nonmatching objects from the existing selection.

Drag a rectangle to replace the selection. Hold **Shift** to add or **Alt** to subtract.
The rectangle tests object origins, rather than requiring the whole model to fit.
Enable **Through obstacles**, or hold **Ctrl** during selection, to include objects hidden by world geometry.
The same selection algorithm is used with DX7 and DX11.

The **Objects list window** can also build the same group selection, from either
the **Objects** tree or its **Fast access** tab:
**Ctrl+left click** or **Shift+left click** adds an object, **Alt+left click** removes it,
and an unmodified left click replaces the group with that object.
Adding an already selected object keeps it selected. Group filters still apply;
objects rejected by the filter leave the group unchanged. Tree selection ignores camera visibility and obstacles.
Selected nodes follow selection changes in the viewport, including clearing and filter changes.
Folders and expand/collapse buttons navigate the tree without changing the group.
Sorting or rebuilding tree nodes preserves selection by object address.
These controls require Multi selection mode and are disabled in play mode.
Outside group mode, the tree retains its usual single-object selection behavior.
The separate **VOB List** search window retains its original behavior.

Returning from a tool window with a left click activates the viewport without changing the group.
That activating gesture is ignored until the button is released; the next drag selects normally.
A click without a rectangle also keeps the selection. A deliberate empty rectangle still clears it.
The group tool window includes a visible **Controls** section for mouse selection, the object tree,
camera movement, mode-specific keyboard transforms and undo. The descriptions follow the interface language.

Move the group with **WASD**, **Space/X**, **Shift** (faster), and **Ctrl** (slower), using the configured movement bindings.
Hold the right mouse button to move the camera instead.
Choose **Translation** or **Rotation** in the tool window, or use the configured tool shortcuts (default **1** / **2**) in the viewport.
In translation mode, enter **delta X/Y/Z** and click **Move selection**.
In rotation mode, enter world-axis angles in degrees and click **Rotate selection**.
The numeric rotation order is X, then Y, then Z.
Rotation uses the shared arithmetic center of all selected object origins; W/S rotate about X, A/D about Z, Q/E about Y.
The configured rotation speed, faster/slower modifiers, hierarchy protection and undo also apply.
Every selected object receives the same world-space offset, preserving relative positions.
A selected child is moved once even if its parent is selected. Unselected descendants retain their original world-space transforms.

Waypoint network positions, camera splines, and PFX bounds are refreshed.
Moving a selected mover also offsets all its saved keyframe positions. Rotating it rotates its keyframe positions about the group pivot and composes its keyframe orientations.
The existing option that blocks movement of objects with children is respected.

**Undo operation** or **Ctrl+Z** restores the complete translation or rotation, including object orientations and mover keyframes.
One uninterrupted keyboard movement is one operation; one numeric move is another.
History stores up to 32 group operations, and is cleared when leaving group mode or deleting objects.
Undo refuses changed worlds, changed hierarchies, or changed mover keyframe counts.
Parent-cut in group mode uses **Ctrl+X**; **Ctrl+V** applies the chosen parent.

The group window uses its own transformation implementation with either controller setting.
Group movement by dragging an external-controller gizmo is not part of this implementation.

## Group-selection regression tests

From an **x86 Visual Studio Developer Command Prompt**, run:

    tests\run-multiselection-tests.cmd

The tests compile the actual MultiSelect.cpp against an engine double that propagates parent transforms to children.
They cover filters, occlusion, DX7/DX11 candidate parity, mixed hierarchies, selected-only translation and rotation, mover keyframe positions and orientations, collision flags, keyboard gestures, bounded undo, deletion, changed worlds, and rejected input.
Twenty deterministic generated hierarchies exercise another 1,200 objects.
Objects-list selection cases also cover additive/removal/replacement operations, duplicate clicks,
stale addresses, filters, editor-state guards, and transform/undo integration without viewport focus.
Focus-return cases cover activation clicks, delayed input, held buttons, camera activation,
cancelled drags, zero-area clicks and normal rectangle selection after returning.
These tests do not replace an in-game check with the actual engine and renderer.

## License

MIT, see [LICENSE.md](LICENSE.md).
