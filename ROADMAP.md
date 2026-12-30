# SwampOS roadmap

Build 43.1 is the previous QEMU and VirtualBox checkpoint. Revision 43.2 is the application integration checkpoint. Builds 44–50 describe the planned sequence for 0.20.0. A build number alone does not establish readiness. Keep the work integrated and record evidence before marking a milestone complete.

| Build | Integrated work | Acceptance direction |
|---|---|---|
| 36 | Retained desktop, damage tracking and cursor composition | Host pixel comparisons and QEMU/OVMF PS/2 input passed. The Live sign-in iteration adds VirtualBox framebuffer evidence. Physical display confirmation remains open. |
| 37 | xHCI, dual USB input and VT-d | Q35 guest keyboard/mouse, table inspection, revocation and disconnect passed. Physical platform qualification remains open. |
| 38 | AHCI/NVMe, persistent storage, VFS | Two native Q35 transports passed explicit mount, alternating commits, cold boot, corrupt-record recovery and refusal tests. General file allocation and hardware qualification remain open. |
| 39 | SwampGuard, sandbox, processes, Ring 3 | Per-app GUI revocation and executable-volume detach covered by Build 39. Build 40 adds two independently revocable GUI clients. Authenticated persistent policy remains open. |
| 40 (delivered) | Dual ring-3 Paint clients | Selective revocation in both directions, mount detach, separate address spaces and verified split-canvas output. |
| 41 | Kernel network transactions | DHCPv4, ARP, DNS A, UDP and bounded TCP exchanges in the trusted VM profile. The release ISO also booted on VirtualBox 7.2.22 with a SATA DVD. Windows-host and interactive input qualification remain open. See BUILD_STATUS.json for acceptance. |
| 42 (delivered) | SwampGuard and SwampWall application sockets | UDP/TCP request and reply, two ring-3 clients, cancellation in both directions, remount cleanup. |
| 43 | Network I/O and desktop connectivity | [Host and QEMU checks passed](BUILD_STATUS.json) for concurrent flows, partial I/O, backpressure, deadlines, cancellation and lease renewal. [VirtualBox EFI with 82540EM NAT](https://github.com/norkxxx/SwampOS/actions/runs/50256823022) passed DHCP, gateway ping and local HTTP download with RAMFS readback. |
| 44 | SwampVPN and SwampWall | In progress. Per-app denial and global lock tested in QEMU. VirtualBox also passed the direct-traffic lock check. Added [per-boot DNS policy and graphical routes](docs/NETWORK.md) in source. DNS and route controls passed both guest suites. The [graphical endpoint editor](docs/evidence/44-policy/README.md) passed host checks and the VirtualBox apply and revoke scenario. Next, integrate tunnel transport and test failure, reconnection and resolver handling. |
| 45 | SwampLogin, SwampVault and verified boot | Verify the boot chain, separate authentication partition, encrypted volume unlock, failure paths and recovery. |
| 46 | Installer, partitions and persistent settings | Install on a disposable disk, cold boot without the ISO, verify saved settings and test recovery from interruption. Keep Live boot read-only on physical storage. |
| 47 | Desktop, files and native applications | Use the shared Aegis look across the new apps and file manager. Integrate the SDK, libc and in-OS SwampPKG. Exercise signed SWP installs, updates, isolation and rollback. |
| 48 | Direct binary support and package installation | Load unmodified x86-64 PE32+ and Linux ELF applications directly under SwampOS. Open EXE and MSI from the same user session as native packages. Install DEB, RPM and Arch packages and launch their payloads. Bring up apt, pacman, winget and swp. Investigate read-only DMG access separately. |
| 49 | Package manager integration and compatibility fixes | Require real apt, pacman, winget and swp workflows, including launch after install and upgrade. Verify RPM, isolation, interrupted updates, recovery and coexistence across reboots. Publish the tested compatibility matrix. |
| 50 | Stabilization and 0.20.0 preparation | Run clean builds and regressions, measure performance, test Live DVD and USB, installation, upgrades and rollback. Record VM and hardware results separately. Prepare the Hybrid UEFI ISO, cumulative archive and release documentation once acceptance passes. |

## Awakens Applications · 0.20.0-dev.43.2 · 30 December 2026

The Live catalog, direct console loaders and guest acceptance tests advance builds 47 and 48. The GNU image passed structural and host checks. Keep the following gates open until there is direct evidence.

1. [Passed for this image](docs/evidence/43.2/guests/README.md) on OVMF DVD, OVMF USB and VirtualBox EFI64. Keep timeout, recovery, fault containment and successful execution in the regression suite.
2. Complete trusted persistent installations with recovery, package discovery and per-application policies. Extend the user-mode ABI and dynamic loader using an independent application corpus.
3. Exercise real upstream apt, pacman and winget under the same account as swp. Verify installation, upgrade, removal, dependency resolution and launch.
4. Qualify installation, storage recovery, scaling and long-running process workloads before stabilization. Track macOS frameworks, signed bundles and DMG support separately.

## Desktop revision 43.1

The C/C++ host suites now cover the compact panel, window controls, calculator, text editing, Paint Studio, settings migration, process controls, RAM files and archive transactions. Python checks cover bounded extraction, metadata, MSI streams, cabinet reading and universal slices. See [the current evidence](BUILD_STATUS.json).

Revision 43.1 passed checks for optical and USB boot, scaled graphics, pointer movement and resizing, actual guest file import, extraction, undo and edited-file protection. Keep physical machines and long-running workload tests separate. The next desktop pass must check keyboard layouts, large documents, richer BMP interchange and persistent profiles. Direct ABI support and native package managers remain separate milestones.

## Native appearance and scale

The [Live desktop](docs/APPEARANCE.md) uses shared Aegis palettes, rounded controls, translucent panels, a mixed-case font and a separate UI scale. The default 48 px icon tile stays the same size from 1280 × 720 through 1920 × 1080 at 100%. Settings changes apply without a restart. Checks on [QEMU and VirtualBox](BUILD_STATUS.json) cover different resolutions. Build 46 adds persistent profiles. Build 47 extends the controls to new applications, keyboard and pointer focus feedback, accessible dialogs and file operations. Keep display geometry independent of authorization and process isolation.

The [desktop controls](docs/APPEARANCE.md#window-controls-and-tools) and client process manager are integrated in the engineering branch. Appearance remains open for keyboard navigation, general focus feedback, user review and future application surfaces. Preserve Live session defaults and do not assign synthetic PIDs to shell windows.

## Compatibility before stabilization

Early work on [package inspection and export](docs/PACKAGES.md#live-inspection-and-export) is available in the guest. The current reader can open a file from RAM or EXT4 and export a member into RAM. Next, establish signed SWP trust, an explicit transaction plan and rollback. Validate foreign imports and runtime behavior separately from container parsing. Preserve one session and one elevation policy.

Build 47 delivers native applications first. Builds 48 and 49 cover direct execution and package managers. Build 50 depends on the [four package manager checks](docs/PACKAGES.md#builds-48-and-49) passing inside SwampOS. Use the same account and elevation policy for every format. No Unix, macOS or Windows profile switch is allowed. On a clean install, double-click and standard command-line workflows must work without manual repository, library, profile or path setup. A missing manager or a failed first-use test keeps Build 49 open. DMG is a separate feasibility study.

## Longer-term proposals

The 0.20.0 target is The Swamp Awakens, a stable Live Desktop. Later proposals extend features introduced in this cycle.

- 0.30.0 Iron Onion expands hardware coverage. 0.40.0 Deep Roots expands storage.
- 0.50.0 Swamp Fortress hardens security. 0.60.0 Connected Swamp extends networking and VPN support.
- 0.70.0 Swamp Ecosystem expands packages, SDKs and applications. 0.80.0 Beyond the Swamp broadens Linux and Windows ABI coverage beyond the tested programs from Builds 48–49.
- 0.90.0 Swamp Titan covers GPU, compute and optimization. 0.95.0 The Last Onion extends installation and recovery.
- 0.99.0 is a proposed release candidate for 1.0.0, the stable supported release.

These later names and numbers are proposals. See AGENTS.md for the wider scope. Record supported hardware, interfaces, dependencies and real test results for each claim.
