# SwampOS engineering state

## Build 44 · Network policy in progress · 30 December 2026

The [43.2 media](https://github.com/norkxxx/SwampOS/commit/db656a61e09f3a68042f94d83ebabc692abcb77d) remains unchanged. This source branch adds [Settings → Network](docs/NETWORK.md), a shared shell and desktop policy path, conventional DNS filtering and selective grant revocation. Route and DNS changes require elevation. A tunnel is still unavailable. The shared Live account and the volatile policy are intended for disposable guests.

Incremental kernel build, host networking, authorization, controls and framebuffer tests passed. [Host results](docs/evidence/44-policy/host-dns.log). DNS and application controls passed [QEMU](https://github.com/norkxxx/SwampOS/actions/runs/52831561765) and [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/52831561713). The new editor checks exact IPv4 addresses, ports and revisions before granting access. The editor passed the VirtualBox grant and revoke scenario, and the complete QEMU regression suite passed on the same code. See the [verification record](docs/evidence/44-policy/README.md). The next step is tunnel transport and failure handling.

## Awakens Applications · 0.20.0-dev.43.2 · 30 December 2026

The integrated source is based on `de869ad08e89b4f36f23e50a353fe4ded83ace5c`. The independent GNU builder, distribution packaging and evidence were added afterward. The DOS/BIOS staging image and Hybrid UEFI ISO both build. The latter is 45,217,792 bytes, SHA-256 `112e12ab5c0b29b9f10728567f66820024f3960e67e715ef62a9e0226cf67809`.

[The first candidate](https://github.com/norkxxx/SwampOS/actions/runs/52802135687) booted in both hypervisors. VirtualBox timed out in the spin test. A [separate build](https://github.com/norkxxx/SwampOS/actions/runs/52828612125) passed the VirtualBox scenario. This candidate adds a freestanding header and handles in-budget timer interrupts without a round trip through the foreign process dispatcher. The test deadline is unchanged.

The same ISO passed the QEMU/OVMF DVD and USB tests and the VirtualBox EFI64 guest scenario. [Guest evidence](docs/evidence/43.2/guests/README.md). The standard Clang pipelines build separate artifacts. Only results tied to the exact GNU image qualify this binary. See [BUILD_STATUS.json](BUILD_STATUS.json).

Live additions include a signed catalog in Files, in-kernel SWP validation and transactions, three foreign console profiles and explicit standard input from RAM. Keep the transition to user mode, timer escape, PE import binding, rollback and display behavior under regression. Do not mark 47–50 complete.

[Release checks](https://github.com/norkxxx/SwampOS/actions/workflows/desktop-publish.yml) · [Application guide](docs/APPLICATIONS-43.2.md) · [Component sizes](docs/evidence/43.2/Farkuad-Live.iso.report)

## Awakens Desktop · 0.20.0-dev.43.1 · 2026-12-28

The new kernel links with C++ and passes the desktop, application and package host suites. BIOS staging now accepts 384 KiB. Desktop scene storage moves into pinned frames after VM setup. The window manager has a compact dock, right-side controls, context menus and app pinning. Calculator offers Standard, Scientific and Programmer modes. [QEMU](https://github.com/norkxxx/SwampOS/actions/runs/52332405688) and [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/52332405654) passed on [the tested source](https://github.com/norkxxx/SwampOS/commit/44095938ca1d1fc7956b2137b247c4cb7424b543). ISO SHA-256 `020eaee5b323175a9731e92189c9e00391b2c3dfbc5cf83921d660dd4196283a`.

Monitor now tracks cooperative GUI and network clients by PID. Sorting does not retarget a pending action. The chart shows step deltas per observation. It is not a CPU utilization estimate. The RAM browser supports folders, text and image associations, package inspection, file duplication and a four-item Trash. Destination collisions and stale source bytes block changes. The Apps settings page adds six preferences and supports loading the prior 18-field desktop.cfg layout. Ctrl+C and Ctrl+V exchange text with Calculator. Integer-only expressions that exceed the eight-place fixed-point range have a separate checked path. It rejects inexact division instead of truncating fractions.

Host swp.py can inspect a Windows Installer database and export individual streams or selected cabinet members. It never follows external paths from an MSI. An external cabinet must be passed explicitly. The guest now has source for bounded MSI stream and Mach-O Universal slice extraction. VirtualBox checked guest DEB staging. MSI stream and universal slice extraction have host fixture coverage.

Package changes are split by environment. Live source now has a single-session RAM staging transaction for ZIP, supported DEB and regular TAR files, with exact-content undo and no script or program execution. Host tests exercise conflicts and rollback. Host Python inspection adds PE imports, ELF loaders, Mach-O slices, MSIX manifests, zipped macOS app metadata, UDIF resource maps, Debian control and Arch package fields. The host command can export a single member to an explicitly chosen new file. These operations do not implement foreign application execution or package manager integration.

The editor integrates selected PowerEditor and Scintilla code. It has four independent 8192-byte RAM documents, six undo steps per tab, clipboard operations, search and replace, line numbers and nine syntax dictionaries. Save As refuses collisions. Ctrl+O opens a RAM path. Ctrl+I inserts an indent. Tab cycles applications by default. The Apps page can switch it to indentation in the editor. Text entry uses the current keyboard layout. The editor uses a native front end and has no Win32 plugin host.

Paint defaults to Quick canvas to preserve the existing user-mode clients. T opens Studio with three indexed layers, undo, redo, fill, shape previews, brushes, transformations and a color palette. Studio saves studio.swpaint separately from paint.swpaint. BMP exchange is restricted to 96 × 48 uncompressed 4-bit files in the Studio layout. Palette index zero with a white matte is treated as transparent. All files remain in RAM.

## Prior verified snapshot

Build 43 passed the network checks on QEMU and VirtualBox. Build 44 is in progress. The current development image includes direct-traffic policy, a public Live login and a scalable native desktop.

## Interactive desktop, clients and packages · 2026-12-28

The previous engineering snapshot was [bd504b4e73](https://github.com/norkxxx/SwampOS/commit/bd504b4e73ec05091926dc8e9048e3401b968280). [Build and QEMU](https://github.com/norkxxx/SwampOS/actions/runs/52291759528) and [VirtualBox](https://github.com/norkxxx/SwampOS/actions/runs/52291759513) passed. The two jobs built separate media from this commit. The Hybrid UEFI ISO from the build job is 45,109,248 bytes. Its SHA-256 is `30aaddc2d6b4a588d7d86456398c20b56dd9b421007ba1eb5bbc5039c68148f7`. Both EFI payloads match the built application. Repacking that application reproduced the same ISO bytes. The protected BOOTX64, BOOTLAB, LOGIN and SwampBoot GPT artifacts matched the prior accepted build.

All ten [windowed tools](docs/APPEARANCE.md#window-controls-and-tools) share the new title controls and dock. The desktop design stays open for user review, focus navigation and future app surfaces. Classic retains its fixed keyboard layout. Monitor distinguishes shell windows from cooperative clients. The Full HD guest paused two native clients before their first dispatch, checked frozen counters, accepted a resume request, rejected a stale PID and confirmed cleanup. Host tests verified progress after resume, network dispatch pause and PID reuse. These controls belong to the single Live seat.

The [guest package inspector](docs/PACKAGES.md#live-inspection-and-export) accepts files by content. The VirtualBox guest read a gzip DEB made by dpkg-deb, a PE32+ executable made by GNU ld and a Mach-O object made by Clang over a local endpoint. It exported bytes from all three and read the expected text from the DEB. QEMU checked the bundled ELF, duplicate output rejection and unsupported input. No external runtime, installation, package trust or upstream package manager has been accepted.

The kernel binary in the build artifact uses 249,884 of the 262,144 bytes available in the legacy BIOS staging buffer. Track both the binary limit and the linker reservation before adding further decoders or runtimes. Continue the Build 44–50 gates in [ROADMAP.md](ROADMAP.md). No release tag was created.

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

Build 42 provides host-side SWP staging. The current guest supports read-only inspection and RAM export. Signed installation, upstream package managers and direct foreign execution remain open.

## Build 44 in progress · Direct traffic policy

SwampWall now enforces per-executable route selection and a global direct-traffic lock. Tests on an authorized QEMU NIC observed zero frames for the required route and global lock, then a valid ARP exchange after unlocking. See [policy logs](docs/evidence/44-policy). The development image still reports the last completed network checkpoint, dev.43. No intermediate release has been published.

Remaining work includes the authenticated VLESS and Hysteria2 data paths, credential handling, tunnel failure during transfer and DNS leak tests. Keep the route blocked until a backend has a verified connection. Do not equate the existing URI inspector or a closed route with a VPN.
