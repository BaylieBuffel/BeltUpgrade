# Belt Upgrade 1.0.1

## Summary

A belts-only adaptation of Bulk Upgrade/MassUpgrade for Satisfactory 1.2.5.x and SML 3.12.1.

## Features

- Equipable Belt Upgrade Tool with a Slate upgrade popup.
- Upgrades a whole connected conveyor-belt run in one action.
- Crosses splitters and mergers.
- Stops at machines, storage, lifts, pipes, and power infrastructure.
- Uses the vanilla in-place hologram upgrade path, preserving belt connections and items.
- Charges the vanilla, length-scaled belt cost.
- Refunds the old belt after a successful upgrade.
- Checks the whole run's affordability before touching the first belt.
- Optionally takes missing upgrade materials from the Dimensional Depot (toggle in the popup), respecting the player's inventory/depot order preference.
- Shows the block reason (for example, the missing item and amount, with inventory/depot counts) in the popup status line above the Upgrade button.
- Respects `No build cost` mode.
- Handles up to 1000 belts per click.
- `/beltupgrade unlock` and `/beltupgrade give` development commands, alias `/beltup`.

## Important notes

- Single-player is the intended path. Multiplayer and dedicated servers are not claimed.
- Back up saves before bulk-editing an important factory.
- This source tree compiles and packages against the SML 3.12.1 toolchain (verified by the included Linux CI), but it has not been runtime-tested in-game by the maintainer of this adaptation.

## Changelog

### 1.0.1
- Added **Use Dimensional Depot** toggle in the upgrade popup
- Whole-run affordability check now counts inventory + Dimensional Depot items
- `PayCost` withdraws missing materials from the depot when enabled
- `CanAffordCost` error messages show combined inventory/depot counts
- Popup status line surfaces the block reason (missing item + counts) above the Upgrade button

## Attribution

Derived from Bulk Upgrade by TazzVinnie and MassUpgrade by MarcioHuser. GPLv3. See `LICENSE` and `NOTICE.md`.
