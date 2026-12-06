# Third-Party Notice and Lineage

`BeltUpgrade` is a modified GPLv3 fork/adaptation of **Bulk Upgrade**, which is itself a GPLv3 fork/port of **MassUpgrade**.

## Upstream projects

- **MassUpgrade** by MarcioHuser
  - Original mass-upgrade concept, logistics selection, and hologram-based upgrade flow.
  - License: GPLv3.
- **Bulk Upgrade** by TazzVinnie
  - SML 3.12 fork/port of MassUpgrade.
  - Connected belt/lift/pipe traversal, equipable tool, pure Slate upgrade popup, hologram commit path, and conveyor-chain safety work.
  - License: GPLv3.
- **Belt Upgrade** (this project)
  - Belts-only adaptation of Bulk Upgrade.
  - Restricts traversal to belts and splitters/mergers.
  - Adds explicit vanilla material charging and old-belt refunds.

## Assets

The tool icon textures, schematic icons, and the skeletal mesh in `Content/` come from the GPL upstream projects. They remain under the GPLv3 terms inherited from those projects.

## License

The complete GPLv3 license text is included in `LICENSE`. Any redistribution of this project or a modified version must remain GPLv3 and must preserve this attribution and the upstream attribution.

## Source snapshot note

This folder is a source adaptation, not an official upstream release. Build output and runtime behaviour have not been verified by the upstream Bulk Upgrade or MassUpgrade authors.
