# SwampOS engineering state

Build 42 integrates the application socket milestone on Build 41 and the portable VirtualBox configuration at `a8f51083f5259000bf694eb274d83b879940d792`.

## Build 42 · Application sockets

Two ring-3 ELF clients can exchange messages with approved IPv4 services. SwampGuard sets a per-application network ceiling. SwampWall pins the protocol, IP address and port for the current mount. Dropping a permission cancels the affected request and discards its pending reply. The other process keeps its own descriptors and address space.

The implementation uses the existing resumable ring-3 scheduler, the EXT4 loader, SwampWall and VirtIO. Socket calls only copy validated bytes while a user page table is active. The main loop handles the wire protocol on the kernel page table. An endpoint change, ceiling removal or unmount invalidates the process token before the next poll. Applications share one active NIC transaction at a time.

Use `make -j4 socket-check` during development. It builds only the BIOS prerequisites and focused tests. Reuse the object directory and check `make -n build/SwampOS.img build/vault.ext4 live` for unexpected recompilation. See [ABI and commands](docs/SOCKETS.md) and [acceptance evidence](BUILD_STATUS.json).

## Build 43 · Shared networking

QEMU/OVMF and BIOS passed with both VirtIO and 82540EM. Two simultaneous TCP connections shared a DHCP lease and a 16 KiB response crossed the receive queue in 193-byte reads. Host checks covered partial ACKs, expired leases, renewal and backpressure. The ring-3 HTTP client can save complete bounded responses to RAMFS. The full host suite and the optical and USB Live desktop tests passed. See [logs](docs/evidence/43) and [commands](docs/SOCKETS.md).

The unmodified Live profile remains offline. VirtualBox boot was tested on Build 42 only. The new EFI network handoff and adapter need a separate VirtualBox run. A public network, TLS and physical adapters were outside the tests. The next step is Build 44 routing and VPN work.

## Planned sequence through Build 50

Follow the [roadmap](ROADMAP.md) for Builds 43–47. Native applications and in-OS SwampPKG come before direct execution of Windows and Linux binaries in Build 48. Build 49 must demonstrate apt, pacman, winget and swp installing, running, upgrading and removing real applications in SwampOS. Test double-click installation, automatic dependencies, one shared desktop and CLI inventory, updates and removal on a fresh user account without manual configuration. Record failures against the [package tests](docs/PACKAGES.md#builds-48-and-49). Keep DMG exploration separate. Build 50 covers stabilization and 0.20.0 preparation.

Build 42 provides host-side SWP staging and foreign file inspection. The planned package managers and foreign application execution remain unverified and unimplemented in the OS.

## Build 44 in progress · Direct traffic policy

SwampWall now enforces per-executable route selection and a global direct-traffic lock. Tests on an authorized QEMU NIC observed zero frames for the required route and global lock, then a valid ARP exchange after unlocking. See [policy logs](docs/evidence/44-policy). The development image still reports the last completed network checkpoint, dev.43. No intermediate release has been published.

Remaining work includes the authenticated VLESS and Hysteria2 data paths, credential handling, tunnel failure during transfer and DNS leak tests. Keep the route blocked until a backend has a verified connection. Do not equate the existing URI inspector or a closed route with a VPN.
