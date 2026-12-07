# Building Belt Upgrade

This is a source-only mod. It can be compiled on Windows with Visual Studio, or on Linux by cross-compiling the Windows target with MSVC running under Wine. A ready-made GitHub Actions workflow is included for the latter.

## Toolchain

The SML 3.12.x toolchain requires:

- Visual Studio 2022 with the **Game development with C++** workload (or MSVC 17.8 via `msvc-wine` on Linux)
- The custom Satisfactory Unreal Engine **5.6.1-CSS**
- The matching Clang toolchain (`v25 clang-18.1.0-based` for SML 3.12)
- Wwise **2025.1.6.9117**, integrated into the starter project
- The SML 3.12.1 starter project

Follow the official setup guide rather than improvising the engine/Wwise installation:

- Requirements: <https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/dependencies.html>
- Project setup: <https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html>
- C++ setup: <https://docs.ficsit.app/satisfactory-modding/latest/Development/Cpp/setup.html>

SML 3.12.1 release: <https://github.com/satisfactorymodding/SatisfactoryModLoader/releases/tag/v3.12.1>

## 1. Prepare the starter project

1. Clone/download the **SML 3.12.1** starter project and open it once so Unreal generates the required folders.
2. Install/register the custom `5.6.1-CSS` engine.
3. Integrate Wwise `2025.1.6.9117` into `FactoryGame.uproject`.
4. Generate the Wwise sound banks.
5. Generate Visual Studio project files.

## 2. Add this plugin

Copy the whole `BeltUpgrade` folder into the starter project's `Mods` directory:

```text
<SML Starter Project>/
  Mods/
    BeltUpgrade/
      BeltUpgrade.uplugin
      Source/
      Content/
      Config/
```

The plugin module, mod reference, and content root are all named `BeltUpgrade`. Do not rename the folder unless you also rename the module and all `/BeltUpgrade/...` asset paths.

## 3. Compile the editor target

1. Open `FactoryGame.sln` in Visual Studio 2022.
2. Select **Development Editor** and **Win64**.
3. Build only the `FactoryGame` project under `Games/` (do not use *Build Solution*).

If compilation fails, open the Output window and fix the first C++ error; later errors are usually cascading.

## 4. Package with Alpakit

1. Open the project in the custom Unreal Editor.
2. Open **Alpakit Dev** from the toolbar.
3. Set the Windows target, enable **Copy to Game Path**, and point it at the Satisfactory install.
4. Find **Belt Upgrade (BeltUpgrade)** in the mod list.
5. Press **Alpakit!** next to it.

Alpakit produces a `.zip` mod package (the file you upload to the Satisfactory Mod Repository). Install it with the Satisfactory Mod Manager, or let Alpakit copy the unpacked mod into the game's `Mods` directory.

For a release package, use **Alpakit Release** and build the Windows target.

## 5. Test

1. Load a backed-up save.
2. Run `/beltupgrade unlock` and `/beltupgrade give`, or unlock/craft the tool normally.
3. Equip the tool in a hand slot.
4. Aim at a belt, open the popup, choose a target mark, and upgrade a short run first.
5. Check materials in the inventory before and after the upgrade.
6. Toggle **Use Dimensional Depot** off and on; with it on, a short inventory should be covered by uploaded depot items.
6. Check that splitters/mergers remain connected and that items continue moving.

## Linux

A Linux build needs the custom Unreal Engine plus a Windows cross-compile toolchain (MSVC via Wine). This is not a simple native Linux build:

<https://docs.ficsit.app/satisfactory-modding/latest/Development/Linux/LinuxSetup.html>

### Included CI

`.github/workflows/build.yml` runs on a self-hosted Arch Linux runner and does the whole pipeline headlessly:

1. Cleans the build directory (defaults to `/home/baylie/ci-work`; **do not** use `/tmp` if it is a small tmpfs, because the Win64 intermediate files are tens of GB).
2. Clones the SML 3.12.1 starter project.
3. Copies this repo into `Mods/BeltUpgrade`.
4. Downloads and integrates Wwise `2025.1.6.9117` (`Wwise_SDK_VERSION`) with integration `2025.1.6.4248` (`Wwise_INTEGRATION_VERSION`).
5. Builds `FactoryEditor` (Linux Development).
6. Packages the Windows mod with `RunUAT.sh ... PackagePlugin -dlcname=BeltUpgrade -merge -build -clientconfig=Shipping -platform=Win64 -nocompileeditor -installed`.
7. Uploads `Saved/ArchivedPlugins/BeltUpgrade/BeltUpgrade.zip` as a workflow artifact, and attaches it to a GitHub Release when a `v*` tag is pushed.

Required runner prerequisites: Wine 11+, MSVC 17.8 via `msvc-wine`, the custom UE `5.6.1-CSS` at `~/Programs/UnrealEngineCSS`, and `wwise-cli` on `PATH`. Wwise credentials come from the `WWISE_EMAIL` and `WWISE_PASSWORD` repository secrets.

## Common problems

- **`BeltUpgrade` module not found** — the folder, `.uplugin` module name, and `IMPLEMENT_MODULE` name must all be `BeltUpgrade`.
- **Missing assets** — keep the `Content` folder and the `/BeltUpgrade/...` paths intact.
- **Access transformer errors** — `Config/AccessTransformers.ini` must ship with the plugin. It grants the executor access to the conveyor hologram/chain members used by the upgrade path.
- **SML version mismatch** — the plugin requires `SML ^3.12.1` and game CL `>= 520140`.
- **Materials vanished / not charged** — check the log for `BeltUpgrade` cost messages and confirm the player is not in `No build cost` mode.
- **Upgrade button seems to do nothing** — read the status line directly above the button. The run is priced with the full vanilla target cost before the first belt is touched; if the inventory cannot cover the whole run, nothing is upgraded and the status line names the missing item and amount. Select a lower belt mark, gather the missing materials, or enable **Use Dimensional Depot** so uploaded materials count. The same reason is logged as `Commit message:` in `FactoryGame.log`.
