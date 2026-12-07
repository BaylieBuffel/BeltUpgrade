# Belt Upgrade

**Belt Upgrade** is a belts-only GPLv3 mod for Satisfactory 1.2.5.x (build 523335) and SML 3.12.1 that mass-upgrades a connected conveyor-belt run in a single action.

## Features

- **Equipable tool** with a Slate-powered upgrade popup UI
- **Whole-run upgrade**: selects an entire connected belt run and upgrades every segment at once
- **Belt-only scope**: upgrades ConveyorBelts and crosses splitters/mergers; stops at machines, storage, lifts, pipes, and power infrastructure
- **Vanilla upgrade path**: uses the in-place hologram `TryUpgrade`/`Construct` + `PreUpgrade_Implementation`/`Upgrade_Implementation` flow, preserving belt connections and on-belt items
- **Vanilla material charging**: `Hologram->GetBaseCost()` × `GetDismantleRefundReturnsMultiplier()`, refunding old belts after successful upgrade
- **Whole-run affordability check**: preflights the entire connected run before any mutation; if materials are insufficient, the popup status line surfaces the exact missing item and amount (including Dimensional Depot counts when enabled)
- **No build cost respected**: when the player is in `No build cost` mode, materials are not charged
- **Up to 1000 belts per click** (configurable via `MaxOperations`)
- **Crosses splitters and mergers** safely
- **Optional Dimensional Depot withdrawal**: an opt-in toggle in the popup. When enabled, missing target materials are withdrawn from the player's Dimensional Depot (central storage) before showing a "not enough materials" block. The error text shows combined inventory + depot counts.
- **Development commands**: `/beltupgrade unlock` and `/beltupgrade give` (alias `/beltup`)

## Installation

### Manual install

1. Ensure Satisfactory 1.2.5.2 (build 523335) and SML 3.12.1 are installed
2. Place the `BeltUpgrade` folder into:
   - `/mnt/1tbSSD/steamapps/common/Satisfactory/FactoryGame/Mods/BeltUpgrade`
3. Launch the game and enable the mod via SML mod menu

### GitHub release

Download the latest `BeltUpgrade-Windows.zip` from the [GitHub Releases page](https://github.com/BaylieBuffel/BeltUpgrade/releases) and extract it into `FactoryGame/Mods/BeltUpgrade`.

## Usage

1. Equip the **Belt Upgrade** tool
2. Look at a conveyor belt segment belonging to a connected run
3. Open the upgrade popup (default key or tool action)
4. Select the target belt recipe (e.g., Mk4 upgrade from Mk1)
5. Optionally toggle **Use Dimensional Depot** on if you want missing materials pulled from your depot
6. Click **Upgrade** — the whole connected run is upgraded in one action

If the run cannot be afforded:
- The status line above the **Upgrade** button displays the missing item and amount, including how many are in inventory vs. the Dimensional Depot
- No belts are mutated
- The same reason is logged as `Commit message:` in `FactoryGame.log`

## Development commands

| Command | Description |
|---|---|
| `/beltupgrade unlock` | Unlocks the Belt Upgrade tool blueprint |
| `/beltupgrade give <player>` | Gives the tool to a player |
| `/beltup` | Alias for `/beltupgrade give` |

## Attribution

This mod is a belts-only GPLv3 fork/adaptation of **Bulk Upgrade** (from **MassUpgrade**).

- **MassUpgrade** by MarcioHuser — original mass-upgrade concept, logistics selection, and hologram-based upgrade flow
- **Bulk Upgrade** by TazzVinnie — SML 3.12 fork/port with connected belt/lift/pipe traversal, equipable tool, pure Slate upgrade popup, hologram commit path, and conveyor-chain safety work

Full license and third-party notices are in `LICENSE` and `NOTICE.md`.

## Build

- Compiles with UE 5.6.1-CSS and SML 3.12.1 toolchain
- CI: GitHub Actions on self-hosted Arch Linux runner, `PackagePlugin` produces `BeltUpgrade-Windows.zip`
- Editor: `Build.sh FactoryEditor Linux Development`; Package: `RunUAT.sh PackagePlugin -dlcname=BeltUpgrade -merge -build -clientconfig=Shipping -platform=Win64 -nocompileeditor -installed`