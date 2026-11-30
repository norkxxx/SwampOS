# THE SWAMP AWAKENS · Build 41

**SWAMP MATRIX // 0.20.0-dev.41**  
`ITS YOUR SWAMP - ITS YOUR LIFE`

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
git switch -c engineering/41-network-client
git add -u
git add -- kernel tests downloads/build41
python3 scripts/check-git-index.py && git commit -m "Integrate DHCP, DNS, UDP and bounded TCP transactions"
```
