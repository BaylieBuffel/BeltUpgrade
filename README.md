# Belt Upgrade

Belt Upgrade is a Satisfactory quality-of-life mod that upgrades a whole connected run of conveyor belts to another mark in one action. The run can pass through splitters and mergers. It does **not** cross machines, storage, lifts, pipes, or power infrastructure.

The mod uses the game's normal in-place upgrade path, so connections and items on the belts are kept. It charges the vanilla belt cost (scaled by belt length) and refunds the old belts, matching a normal in-place upgrade.

## Requirements

- Satisfactory **1.2.5.2** (build **523335**)
- Satisfactory Mod Loader (SML) **3.12.1**
- Windows is the supported build platform. SML 3.12.1 was compiled against the 1.2.5.1 / CL 520140 headers, so the mod targets the 1.2.5.x series.

## What it does

- Equip the **Belt Upgrade Tool**.
- Aim at any conveyor belt.
- Open the upgrade window.
- Pick a higher belt mark.
- Press **Upgrade**.

The tool walks the connected belt run from the aimed-at belt, crossing splitters and mergers, and upgrades every eligible belt. Belts already at the target mark are skipped.

### Cost handling

For every upgraded belt the mod:

1. Checks and removes the vanilla target-belt materials from the player's inventory.
2. Constructs the replacement through the normal hologram upgrade path.
3. Refunds the old belt's build materials.
4. Destroys the old belt after the replacement is connected.

Belt length is included in the cost, using the game's own belt refund/cost multiplier. `No build cost` mode is respected: no materials are charged or refunded in that mode.

The whole run is checked for affordability before the first belt is touched, so an upgrade does not stop halfway because the player ran out of one ingredient.

## Install

1. Install SML 3.12.1 through the Satisfactory Mod Manager.
2. Install the packaged `BeltUpgrade.smod` with the Mod Manager, **or** copy the `BeltUpgrade` plugin folder into the game's `FactoryGame/Mods` directory.
3. Start the game and load a save.

There is no public binary in this folder. See `BUILDING.md` to compile and package the mod.

## Unlocking the tool

Normal progression:

1. Research/purchase the **Belt Upgrade Tool** schematic.
2. Craft the tool in the **Equipment Workshop**.
3. Put it in a hand equipment slot.

Development fallback commands:

- `/beltupgrade unlock` — grants the schematic.
- `/beltupgrade give` — adds the tool to your inventory or hand slot.

The command alias `/beltup` also works.

## Scope and limitations

- **Belts only.** Lifts, pipelines, pumps, storage, wires, and power poles are intentionally not targetable.
- Connected traversal stops at machines and storage. Only splitters and mergers continue a run.
- The upgrade is designed for single-player. Multiplayer and dedicated-server behaviour is not claimed.
- Always back up saves before bulk-editing an important factory.
- Up to 1000 belts are processed per click.

## Source layout

- `BeltUpgrade.uplugin` — SML plugin descriptor.
- `Source/BeltUpgrade` — C++ runtime module.
  - `BeltUpgradeEquipment.*` — tool, targeting, popup launch, request creation.
  - `BeltUpgradePlanner.*` — connected-run BFS and eligibility.
  - `Adapters/BeltUpgradeLogisticsAdapters.*` — belt classification and splitter/merger traversal.
  - `BeltUpgradeExecutor.*` — hologram upgrade, material charge/refund, reconnection.
  - `BeltUpgradeMassUpgradePopup.*` — pure C++ Slate popup.
  - `BeltUpgradeContent.*` — tool recipe, schematic, and icons.
- `Content` — tool mesh and icon assets inherited from the GPL upstream projects.
- `Config` — SML and access-transformer settings.

## Attribution and license

Belt Upgrade is a derivative of **Bulk Upgrade** by TazzVinnie, which is a GPLv3 fork/port of **MassUpgrade** by MarcioHuser. The vanilla-cost accounting follows the approach used by MassUpgrade.

This adaptation is distributed under **GPLv3**. See `LICENSE` and `NOTICE.md`.
