# Protocol: hbstore-tools

How the OpenPak eShop gets its homebrew: every [hb-appstore](https://switch.cdn.fortheusers.org)
(ForTheUsers) package with an NRO, plus homebrew found on GitHub, is wrapped as a no-rights-ID
Switch title (`01fe…000`) and served by **nx-shop**. Updates come from each app's own GitHub
releases wherever it publishes them (`sources.json`), 4TU only for the rest; OpenPak itself ships the same way as `01fe000000000000`. Installing one
needs OpenPak's boot package (FS NCA-signature patch + Loader ACID gate for `0x01FE…`, built by
OpenPak Switch Patcher's Enable).

## What it ships
Every homebrew package — including OpenPak Switch Patcher (`01fe000000000000`) — is uploaded in
both formats:
- **NSP (HOME Menu):** wrapped as a no-rights-ID Switch title (`01fe…000`) via `hacBrewPack`
  and `loader/hbl.nso` (for Switch Patcher, its embedded binary extracts to the hidden
  `/switch/.openpak/openpak.nro` path so HOME Menu installs do not duplicate in `hbmenu`).
- **NRO (Homebrew Menu):** a filtered compressed zip (`out/<id>.nro.zip`, excluding
  `atmosphere/`, `bootloader/`, `sept/`, `emummc/`, `nintendo/`, `hbmenu.nro`, and store
  metadata, with 4TU `manifest.install` `G:` entries marked `preserve`; for Switch Patcher,
  `switch/OpenPak-Switch-Patcher/OpenPak-Switch-Patcher.nro`) uploaded to
  `PUT /internal/store/titles/<tid>/nro`. Use `hb2nsp.py backfill-nro [pkg...] <URL>` to
  backfill NRO bundles for existing store titles without rebuilding NSPs.

## Excluded system-module packages
Because the store intentionally strips `atmosphere/` and `bootloader/` from every package,
archives that ship Atmosphere runtime components under `atmosphere/contents/`,
`atmosphere/kips/`, `atmosphere/*_patches/`, or `atmosphere/hosts/` (such as `sys-clk`,
`sys-con`, `ldn_mitm`, `SysDVR`, `uLaunch`, and `UltrahandOverlay`) cannot function when
installed from the eShop and are rejected automatically by `build()`, `backfill-nro`, and
`discover()` as well as listed in `EXCLUDE`.

## Versions
Store version = `(major*10000 + minor*100 + micro) << 16`; the low 16 bits are a packaging
revision (a loader or icon fix without a new app version). A base is version 0; anything
above it is served as an update.
