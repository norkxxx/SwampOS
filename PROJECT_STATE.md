# SwampOS engineering state

The current implementation builds on the published Build 40 source, `afc171c9e45604ca5df4e9811680e48444560e27`. The bootable system uses its own x86-64 kernel, ring-3 ELF programs and a RAM-backed Live desktop. Build 40 runs two independently revocable GUI clients. Build 38 provides the separate opt-in AHCI/NVMe note volume.

## Network client milestone

Operator commands in the trusted VM shell acquire a DHCPv4 lease, select an on-link neighbor or the default gateway, resolve a DNS A record and exchange a bounded payload over UDP or TCP. Sessions end by resetting the VirtIO device and disabling bus mastering. Ring-3 programs have no socket syscall. The normal Live boot profile keeps the NIC disabled.

- Packet processing and TX/retry state live in `kernel/net_lookup.c`. `kernel/virtio_net.c` owns the legacy PCI queues. The UEFI handoff for the explicit network profile lives in `boot/uefi/pci_resource.c`.
- Use `make network-check` for host tests and the BIOS packet tests. Use `make network-live-client-runtime` for the optical Live profile and its default-deny test. Reuse the build directory. Check dependencies with `make -n build/SwampOS.img`.
- Detailed acceptance results, artifact identity and remaining work are in `BUILD_STATUS.json`. The published archives are cumulative.

## VirtualBox optical boot

The published Build 41 ISO reached the desktop and kernel shell under Oracle VirtualBox 7.2.22 on a Linux host. The diskless reference VM used EFI64, one CPU, 1024 MiB RAM, VBoxSVGA with 128 MiB and a SATA DVD. The compatibility download pairs native VM settings with the original ISO. The cause on the reporting user's host remains unknown. See the VirtualBox section in `docs/LIVE.md`.

## Next integrated stage

Introduce a process-owned socket table, an explicit SwampGuard network capability, destination policy checks at connect/send, live revocation and process-exit cleanup. Acceptance requires two real ring-3 clients, one permitted and one denied, plus revocation without affecting the other process. The kernel-shell diagnostics are a reference transport for this work.

Checkpoint open work locally with the changed source, a test command and its outcome. Publish a full image and release documentation after the stage's guest acceptance tests pass.
