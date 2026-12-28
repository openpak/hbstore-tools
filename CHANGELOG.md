# Changelog — hbstore-tools

Generated from git history on 2026-11-04. `git log` stays the source
of truth; this file is the readable summary.

## v0.2.4 — 2026-12-28

- Reject and exclude packages that depend on stripped Atmosphère runtime files (`atmosphere/contents/`, `atmosphere/kips/`, `atmosphere/*_patches/`, `atmosphere/hosts/`) in `build()`, `backfill-nro`, and `discover()` (`openpak/prds#791`).
- Add confirmed sysmodule/HOME-replacement packages (`Emulanders`, `SwitchCast`, `SwitchFrameTap`, `SwitchPresence-Rewritten`, `SysDVR`, `UltrahandOverlay`, `ldn_mitm`, `ra-offline`, `sys-clk`, `syscon1x2024`, `uLaunch`) to `EXCLUDE` and remove them from `sources.json` so broken frontend-only installs are never republished.

## v0.2.3 — 2026-12-27

- Automatically sync OpenPak Switch Patcher (`01fe000000000000`) during `sync` (and standalone `openpak-sync`) whenever a newer `openpak/switch-patcher` GitHub release has a successful `release.yml` CI artifact, attaching `OpenPak-Switch-Patcher-<tag>.nsp` to the release as well (`openpak/prds#790`).
- Build and upload a Homebrew Menu NRO archive (`switch/OpenPak-Switch-Patcher/OpenPak-Switch-Patcher.nro`) alongside the HOME Menu NSP for `01fe000000000000` (keeping the NSP's hidden `/switch/.openpak/openpak.nro` path separate from `hbmenu`), and automatically backfill the NRO or release NSP if missing on the current version.

## v0.2.2 — 2026-12-27

- Fix `run-hb.sh` SSH tunnel respawn loop (`|| true` under `set -e`) so a dropped tunnel reconnects instead of terminating the background loop.
- Retry transient connection errors during `upload_nro_only` while the tunnel reconnects, and cap 5xx download retries at 1 so permanently-504'd CDN packages fail fast.

## v0.2.1 — 2026-12-27

- Retry transient HTTP 5xx (500/502/503/504) and network errors with short backoff in `get()`.
- Skip non-`switch/` NRO binaries cleanly during `build` and `backfill-nro` (matching `nx-shop`'s `switch/` path policy).
- Catch `(SystemExit, Exception)` per title and run `backfill-nro` with a bounded worker pool (`HBSTORE_JOBS`, default 4) so one failing package never aborts a catalog backfill.

## v0.2.0 — 2026-12-26

- Build and upload filtered Homebrew Menu NRO archives (`out/<id>.nro.zip` -> `PUT /internal/store/titles/<tid>/nro`) alongside every NSP (excluding OpenPak Switch Patcher), respecting 4TU `manifest.install` `G:` preserve flags and strict SD path filtering (`openpak/prds#778`).
- Add `hb2nsp.py backfill-nro [pkg...] <URL>` to backfill NRO archives for existing store titles without rebuilding NSPs.

## v0.1.0 — 2026-11-04

- run-hb.sh: forward Pakka and post the broken set after sync
- Sync hygiene: refresh distribution.source on ship, count github ships, stamp log lines
- docs: standardise README and docs layout
- OpenPak Switch Patcher: package the release run's artifact, new NSP name
- Rename the per-console patchers
- Add the platform icons for reserved titles
- Attach an OpenPak base NSP to each release
- Add the AGPL-3.0 licence; read the production SSH target from a private env file
