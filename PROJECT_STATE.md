# SwampOS engineering state

Build 43 passed the network checks on QEMU and VirtualBox. Build 44 is in progress. The current development image includes direct-traffic policy, a public Live login and a scalable native desktop.

## Native desktop and scale · 2026-12-18

The [appearance guide](docs/APPEARANCE.md) covers the four Aegis palettes, three retained themes, mixed-case and Cyrillic text, login, application windows, launcher and Settings. On a 1920 × 1080 desktop the default is 100% with 48 px tiles. Open Settings from the bottom right or type `settings` in Terminal. Choose a scale, change the tile size separately with `I` and adjust terminal text by dragging the slider. Changes apply in RAM and survive lock. The Classic desktop supports theme selection with fixed geometry.

[QEMU and host tests](https://github.com/norkxxx/SwampOS/actions/runs/50269087015) and [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/50269087055) passed on `ff30cb6fdd381d1ae2483f02a411258549f1f551`. The QEMU optical run selected 1920 × 1080 at boot, sampled all four theme accents at known physical coordinates and checked 125% after re-login. VirtualBox on Linux exercised 1280 × 720, switched to 75%, opened Files and locked the session. Both FAT volumes in the CI ISO yielded the same x64 boot application. The image digest and artifact identifiers are in BUILD_STATUS.json. This checkpoint has no release tag.

The first guest runs exposed two scheduling problems. Serial command bursts now yield to drawing at idle or after 64 keys so that redraws do not stall transport polling between bytes. Asynchronous Paint ticks update the canvas and status region. Clients can run up to three overdue steps with a fresh grant check on every resume. The optical and USB gates still require real 24- and 48-frame completions. A local comparison of 48 isolated Paint updates with eight overlapping windows at 1280 × 720 counted 1,277,952 pixel writes for regional repainting and 25,505,280 for whole-window invalidation. The final frames matched exactly. These counts apply to that workload.

Use `make compositor-host-test` for partial-frame comparisons and `make live-optical-runtime` for the optical guest and the Full HD session. At low memory, the renderer can use a fixed-size fallback. Windowed desktop scale and monitor resolution remain separate. Installed profile storage, physical GPU testing and Windows-host VirtualBox remain open.

## Live session and display · 2026-12-18

The [console and desktop guide](docs/LIVE-SESSION.md) covers sign-in, shell roles, single-command elevation, recovery and resolution selection. The Live account is `swamp`. Use `su` for `root`. Both have the public Live password `password`. The console is shared with COM1. Installed authentication and volume unlock remain open. The kernel still identifies as dev.43 while the Build 44 VPN work continues.

[General CI](https://github.com/norkxxx/SwampOS/actions/runs/50260851656) and [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/50260851624) accepted `f4ca6c5eb9bc05ae3e88deffade41a6fffa42366`. VBoxSVGA with 128 MiB of video RAM and 1 GiB of guest RAM produced a 1280×720 login and desktop. QEMU tested the R selector at 1024×768 and serial recovery, failed login, restricted commands, one-shot sudo, elevated shells, exit and lock. The optical and USB desktop checks include pointer movement and Paint. The original boot manager, locked login, boot lab and protected GPT image matched Build 43 byte for byte. See BUILD_STATUS.json for the CI image digest.

[Package acceptance](docs/PACKAGES.md) requires EXE, MSI and Unix workflows in the same login without an OS mode selector.

## Build 42 · Application sockets

Two ring-3 ELF clients can exchange messages with approved IPv4 services. SwampGuard sets a per-application network ceiling. SwampWall pins the protocol, IP address and port for the current mount. Dropping a permission cancels the affected request and discards its pending reply. The other process keeps its own descriptors and address space.

The implementation uses the existing resumable ring-3 scheduler, the EXT4 loader, SwampWall and VirtIO. Socket calls only copy validated bytes while a user page table is active. The main loop handles the wire protocol on the kernel page table. An endpoint change, ceiling removal or unmount invalidates the process token before the next poll. Applications share one active NIC transaction at a time.

Use `make -j4 socket-check` during development. It builds only the BIOS prerequisites and focused tests. Reuse the object directory and check `make -n build/SwampOS.img build/vault.ext4 live` for unexpected recompilation. See [ABI and commands](docs/SOCKETS.md) and [acceptance evidence](BUILD_STATUS.json).

## Build 43 · Shared networking

QEMU/OVMF and BIOS passed with both VirtIO and 82540EM. Two simultaneous TCP connections shared a DHCP lease and a 16 KiB response crossed the receive queue in 193-byte reads. Host checks covered partial ACKs, expired leases, renewal and backpressure. The ring-3 HTTP client can save complete bounded responses to RAMFS. The full host suite and the optical and USB Live desktop tests passed. See [logs](docs/evidence/43) and [commands](docs/SOCKETS.md).

The Live profile starts offline. [VirtualBox 7.2.24 on Linux](https://github.com/norkxxx/SwampOS/actions/runs/50256823022) booted the EFI DVD with 1 GiB RAM, 128 MiB VBoxSVGA and an Intel PRO/1000 MT Desktop (82540EM) on NAT. The driver resets the controller before publishing its descriptor queues. In the boot menu press `N`, then sign in and use `sudo net-vbox on`, `ipconfig` and `ping 10.0.2.2` in Terminal. The lab allowed NAT access to a loopback HTTP server. The guest acquired a lease, downloaded a file into RAMFS, read back its contents, reached the gateway and blocked direct networking with `vpn-lock on`. Windows hosts, public endpoints, TLS and physical adapters remain untested.

[Build and runtime checks](https://github.com/norkxxx/SwampOS/actions/runs/50256823073) and the VirtualBox run tested `8ed2b9053c26a8a7f62084118357193ef99376ba`. The two jobs built their own images. BUILD_STATUS.json records the ISO from the general build job. Earlier local logs document development checks.

## Planned sequence through Build 50

Follow the [roadmap](ROADMAP.md) for Builds 44–47. Native applications and in-OS SwampPKG come before direct execution of Windows and Linux binaries in Build 48. Build 49 must demonstrate apt, pacman, winget and swp installing, running, upgrading and removing real applications in SwampOS. Test double-click installation, automatic dependencies, one shared desktop and CLI inventory, updates and removal on a fresh user account without manual configuration. Record failures against the [package tests](docs/PACKAGES.md#builds-48-and-49). Keep DMG exploration separate. Build 50 covers stabilization and 0.20.0 preparation.

Build 42 provides host-side SWP staging and foreign file inspection. The planned package managers and foreign application execution remain unverified and unimplemented in the OS.

## Build 44 in progress · Direct traffic policy

SwampWall now enforces per-executable route selection and a global direct-traffic lock. Tests on an authorized QEMU NIC observed zero frames for the required route and global lock, then a valid ARP exchange after unlocking. See [policy logs](docs/evidence/44-policy). The development image still reports the last completed network checkpoint, dev.43. No intermediate release has been published.

Remaining work includes the authenticated VLESS and Hysteria2 data paths, credential handling, tunnel failure during transfer and DNS leak tests. Keep the route blocked until a backend has a verified connection. Do not equate the existing URI inspector or a closed route with a VPN.
