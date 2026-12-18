# SwampOS engineering state

Build 42 integrates the application socket milestone on Build 41 and the portable VirtualBox configuration at `a8f51083f5259000bf694eb274d83b879940d792`.

## Build 42 · Application sockets

Two ring-3 ELF clients can exchange messages with approved IPv4 services. SwampGuard sets a per-application network ceiling. SwampWall pins the protocol, IP address and port for the current mount. Dropping a permission cancels the affected request and discards its pending reply. The other process keeps its own descriptors and address space.

The implementation uses the existing resumable ring-3 scheduler, the EXT4 loader, SwampWall and VirtIO. Socket calls only copy validated bytes while a user page table is active. The main loop handles the wire protocol on the kernel page table. An endpoint change, ceiling removal or unmount invalidates the process token before the next poll. Applications share one active NIC transaction at a time.

Use `make -j4 socket-check` during development. It builds only the BIOS prerequisites and focused tests. Reuse the object directory and check `make -n build/SwampOS.img build/vault.ext4 live` for unexpected recompilation. See [ABI and commands](docs/SOCKETS.md) and [acceptance evidence](BUILD_STATUS.json).

## Next integrated stage

Share one device and lease between multiple live flows. Add nonblocking partial stream reads and writes, per-flow deadlines and bounded receive queues. Test two simultaneous on-wire TCP sessions, revocation during backpressure and lease expiry. Keep ordinary Live boot offline.
