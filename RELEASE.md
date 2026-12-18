# THE SWAMP AWAKENS · Build 42

**SWAMP MATRIX // 0.20.0-dev.42**
`ITS YOUR SWAMP - ITS YOUR LIFE`

## Build 42 · Application sockets

Two ring-3 ELF clients can exchange messages with approved IPv4 services. SwampGuard sets a per-application network ceiling. SwampWall pins the protocol, IP address and port for the current mount. Dropping a permission cancels the affected request and discards its pending reply. The other process keeps its own descriptors and address space.

[Hybrid ISO (ZIP)](https://raw.githubusercontent.com/norkxxx/SwampOS/main/downloads/build42/SwampOS-Awakens-dev42-Live.iso.zip) · [Ready-to-open VirtualBox VM](https://raw.githubusercontent.com/norkxxx/SwampOS/main/downloads/build42/SwampOS-Build42-VirtualBox.zip) · [Full archive](https://raw.githubusercontent.com/norkxxx/SwampOS/main/downloads/build42/SwampOS-v0.20.0-dev-build42.zip) · [Checksums](https://github.com/norkxxx/SwampOS/blob/main/downloads/build42/SwampOS-build42-SHA256SUMS.txt)

Run `make network-desktop` on Linux with QEMU, OVMF, GTK and user namespaces. In the SwampOS terminal enter the following commands. The test namespace contains only loopback. The QEMU host gateway reaches two echo services on port 7.

```text
net-allow /bin/net-udp udp 10.0.2.2 7
net-allow /bin/net-tcp tcp 10.0.2.2 7
net-run /bin/net-udp hello-udp
net-run /bin/net-tcp hello-tcp
net-status
```

Repeat `net-status` after the TCP close interval to see both replies. Run `net-revoke /bin/net-tcp` to remove one endpoint. Open GUARD, press **P**, select an application with **J/K**, toggle **6 NETWORK** and apply with **A**. A ceiling permits a later grant. Only `net-allow` chooses the destination.

The ordinary Live and VirtualBox profiles keep network hardware inactive. [Socket ABI, limits and tests](docs/SOCKETS.md)


Hybrid UEFI ISO SHA-256
`7276894552ef63a1a669865b3f8e663d38f242642688bf2f28aec51d407ad787`

## Build 41 · Native IPv4 network client

SwampKernel obtains a DHCPv4 lease, resolves an on-link neighbor or gateway with ARP, queries DNS and exchanges data over UDP or TCP. A fresh terminal transaction owns the VM NIC until completion or timeout.

Run `make network-desktop` on Linux and enter `net-tcp 10.0.2.2 hello-swamp` in Terminal. This exercises the native client against a Linux loopback socket. [Network profiles and commands](docs/NETWORK.md)

## Build 40 · Two native Paint clients

Paint runs two ring-3 ELF applications side by side. Each owns a separate address space, register frame, process ID and pixel buffer. The desktop gives each live client one slice per update. Revoking GUI access from either executable stops that process before its next slice. Detaching the executable volume stops both.

From Terminal, press Tab seven times to focus Paint. Press Shift+G for the color demo and Shift+B for Wave. The first client uses the full canvas. Starting the second splits it into two panes. Shift+X stops both. Esc returns to Terminal. Use `gui-status` to inspect the separate frame counters, or `guard-set /bin/gui-wave 0` to revoke Wave. After `guard-reset /bin/gui-wave`, launch it again with Shift+B.

The desktop supports two fixed GUI slots. Policy edits last for the current boot. Authenticated policy storage, arbitrary application windows and physical display validation remain open.

## Build 39 · SwampGuard live revocation

A running ring-3 Paint client keeps rendering when another application's ceiling changes. Revoking its own GUI capability stops it before its next slice. Restoring permission allows a new launch. Unmounting the executable volume also stops the old client, including a remount of the same EXT4 UUID.

In the Live desktop, press Tab seven times from Terminal to open Paint, then press Shift+G to launch the native demo. Press Esc to return to Terminal. Run `gui-status` to see the last client state and its published frame count. A completed demo reports `completed frames=24`. To revoke GUI access, run `guard-set /bin/gui-demo 0`. Restore the launch ceiling with `guard-reset /bin/gui-demo` before starting a new client.

The session policy lives in RAM. Authenticated policy storage and concurrent GUI clients remain open. The existing synchronous process paths retain their launch-time checks.

Boot the hybrid UEFI ISO to use the ordinary RAM-backed desktop. Launch the storage profile to mount a disposable disk and preserve `/persist/note` across boots. Both native transports passed cold-boot, torn-record and write-denial checks in QEMU/OVMF. The cumulative ZIP contains the sources, historical logs, ISO and lab images.

## Build 38 · Persistent storage

SwampKernel can preserve a note across guest shutdowns on an emulated AHCI disk or NVMe namespace. Mount the disposable volume explicitly, then use the same shell path with either controller. The Live root stays in RAM.

```sh
make live-storage-desktop                         # Linux/QEMU GTK, NVMe
make live-storage-desktop STORAGE_CONTROLLER=ahci # independent AHCI image
make live-storage-runtime                         # headless persistence and recovery tests
```

In SwampOS, enter `persist-mount`, `write /persist/note hello swamp`, then `cat /persist/note`. Close QEMU, repeat the same launch command, mount again and read the file. Each interactive profile keeps its own 4 MiB image under `build/`. [Storage format and limits](docs/PERSISTENCE.md)

## Commit from the integrated checkout

```sh
git switch -c engineering/42-app-sockets
git add -u
git add -- kernel include userspace tests docs downloads/build42
python3 scripts/check-git-index.py
git commit -m "Connect per-process network descriptors to SwampGuard and SwampWall"
git push -u origin HEAD
```
