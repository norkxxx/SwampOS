# Applications revision 43.2 · Source delta

Baseline `c55e95f9349f0af486fd72ecabafaabceda6dfe6`. Engine and examples through `de869ad08e89b4f36f23e50a353fe4ded83ace5c`. Additional GNU media verification, qualification scripts, reports and the two distribution ZIPs follow in the delivery commit.

| Area | Changes |
| --- | --- |
| Package engine | Strict SWP v1 parser, upstream Ed25519 and SHA-256 verification, immutable generations and explicit capability grants |
| Execution | Isolated user-page tables, bounded data copying, checked SYSCALL entry, Win64 imports and typed ABI dispatch |
| Desktop | Files catalog, selection, grant, update, rollback and removal confirmation using the existing layout system |
| Inputs | Assembly examples, a freestanding C utility, seven signed SWPs, a Debian archive and an EXT4 package directory |
| Verification | Host parsers and services, guest acceptance scenarios, cross-check of actual volume contents, GNU ISO reconstruction |

The in-kernel package and ABI interfaces are voluntary additions. The existing RAM unpacker, host tools, native SwampGuard and desktop applications remain available.

# Desktop revision 43.1 · Tested source delta

[Compare trees](https://github.com/norkxxx/SwampOS/compare/8b18ca797fad65594ecf67d63ee1f58b36fe67d3...44095938ca1d1fc7956b2137b247c4cb7424b543)

41 new paths, 43 modified paths and 0 removals. The comparison covers the tested source before publication metadata. Prior releases and their logs are retained in Git. The cumulative archive omits nested download packages and replaces historical build outputs with the tested payloads.

## Added

* `applications/system/art.c`
* `applications/system/art.h`
* `applications/system/calculator.c`
* `applications/system/calculator.h`
* `applications/system/editor.c`
* `applications/system/editor.h`
* `applications/system/engines.cpp`
* `applications/system/engines.h`
* `applications/system/files.c`
* `applications/system/files.h`
* `applications/system/keywords.inc`
* `applications/system/raster.inc`
* `desktop/calculator.inc`
* `desktop/dock.inc`
* `desktop/files.inc`
* `desktop/job_details.inc`
* `desktop/jobs.inc`
* `desktop/notepad.inc`
* `desktop/preferences.inc`
* `desktop/studio.inc`
* `docs/evidence/43/workspace-status.json`
* `kernel/pkg_compound.inc`
* `kernel/pkg_stage.c`
* `scripts/ci-net-firmware.sh`
* `tests/foreign_packages_host.py`
* `tests/workspace_controls.c`
* `third_party/README.md`
* `third_party/libresprite/src/doc/LICENSE.txt`
* `third_party/libresprite/src/doc/algo.cpp`
* `third_party/libresprite/src/doc/algo.h`
* `third_party/notepad-plus-plus/LICENSE`
* `third_party/notepad-plus-plus/PowerEditor/src/Utf8.h`
* `third_party/notepad-plus-plus/PowerEditor/src/langs.model.xml`
* `third_party/notepad-plus-plus/scintilla/License.txt`
* `third_party/notepad-plus-plus/scintilla/src/CharacterType.cxx`
* `third_party/notepad-plus-plus/scintilla/src/CharacterType.h`
* `tools/cabinet.py`
* `tools/editor_imports.py`
* `tools/foreign_images.py`
* `tools/foreign_packages.py`
* `tools/installer_streams.py`

## Changed

* `.github/workflows/build.yml`
* `BUILD_STATUS.json`
* `Makefile`
* `PROJECT_STATE.md`
* `README.md`
* `RELEASE.md`
* `ROADMAP.md`
* `applications/system/tools.c`
* `applications/system/tools.h`
* `boot/boot.S`
* `boot/layout.inc`
* `boot/uefi/live_menu.h`
* `desktop/compositor.c`
* `desktop/compositor.h`
* `desktop/panels.inc`
* `desktop/window.c`
* `desktop/window.h`
* `docs/PACKAGES.md`
* `drivers/usb/hid/boot_hid.c`
* `install.sh`
* `kernel/desktop.c`
* `kernel/hardware.h`
* `kernel/keyboard.c`
* `kernel/lineedit.h`
* `kernel/live.h`
* `kernel/main.c`
* `kernel/packages.c`
* `kernel/packages.h`
* `kernel/pkg_format.c`
* `scripts/boot_layout.py`
* `scripts/build-live.sh`
* `tests/bios_layout_host.py`
* `tests/compositor_host.c`
* `tests/ecosystem_host.py`
* `tests/live_pointer_guest.py`
* `tests/ovmf_config.py`
* `tests/packages_host.c`
* `tests/packages_host.py`
* `tests/usb_rtc_host.c`
* `tests/virtualbox_net.py`
* `tests/window_host.c`
* `tools/compat_inspect.py`
* `tools/swp.py`

# Incremental source delta against base.zip

Previous source/docs paths: 499; current source/docs paths: 511.
Added: 12; changed: 46; removed: 0.

## Added
- `.github/workflows/virtualbox-efi.yml`
- `LICENSE`
- `docs/SOCKETS.md`
- `include/socket_abi.h`
- `kernel/app_socket.c`
- `kernel/app_socket.h`
- `kernel/net_apps.c`
- `kernel/net_apps.h`
- `tests/socket_guest.py`
- `tests/socket_host.c`
- `tests/virtualbox_optical.sh`
- `userspace/net_client.c`

## Changed
- `.github/workflows/build.yml`
- `AGENTS.md`
- `BUILD-HISTORY.md`
- `BUILD_STATUS.json`
- `CHANGELOG.md`
- `CODEX-HANDOFF.md`
- `FEATURES.md`
- `HANDOFF.md`
- `KNOWN-BUGS.md`
- `MISSING.md`
- `Makefile`
- `PROJECT_STATE.md`
- `README.md`
- `RELEASE.md`
- `ROADMAP.md`
- `START-CODEX.txt`
- `TEST-REPORT.md`
- `applications/system/tools.c`
- `applications/system/tools.h`
- `boot/uefi/live_menu.h`
- `desktop/window.c`
- `docs/ABI.md`
- `docs/GUARD-CEILINGS.md`
- `docs/GUARD-EDITOR.md`
- `docs/LIVE.md`
- `docs/NETWORK.md`
- `kernel/guard.c`
- `kernel/main.c`
- `kernel/net_lookup.c`
- `kernel/network/client.h`
- `kernel/policy.c`
- `kernel/policy.h`
- `kernel/storage.c`
- `kernel/storage.h`
- `kernel/swampwall.c`
- `kernel/swampwall.h`
- `kernel/user.c`
- `kernel/user.h`
- `kernel/virtio_net.c`
- `kernel/virtio_net.h`
- `sdk/include/swamp.h`
- `tests/guard_host.c`
- `tests/integration_host.py`
- `tests/network_lab_boot.py`
- `tests/network_slirp.py`
- `tools/mkvolume.c`

## Removed
None

Path retention does not prove functional equivalence. See TEST-REPORT.md.

## Git handoff

Run these commands from a development checkout to record follow-up changes.

```sh
git switch engineering/43-shared-network
git status --short
git add -p
git diff --cached --check
git commit -m "Validate the Live application catalog and x64 console profiles"
git push origin HEAD:engineering/43-shared-network
```
