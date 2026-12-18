# SWAMP MATRIX // Network clients

Run `make network-desktop` on Linux with QEMU, OVMF, GTK and user namespaces. In the SwampOS terminal enter the following commands. The test namespace contains only loopback. The QEMU host gateway reaches two echo services on port 7.

```text
net-allow /bin/net-udp udp 10.0.2.2 7
net-allow /bin/net-tcp tcp 10.0.2.2 7
net-run /bin/net-udp hello-udp
net-run /bin/net-tcp hello-tcp
net-status
```

Repeat `net-status` after the TCP close interval to see both replies. Run `net-revoke /bin/net-tcp` to remove one endpoint. Open GUARD, press **P**, select an application with **J/K**, toggle **6 NETWORK** and apply with **A**. A ceiling permits a later grant. Only `net-allow` chooses the destination.

The ordinary Live and VirtualBox profiles keep network hardware inactive.

## Operator commands

| Command | Effect |
|---|---|
| `net-allow PATH PROTO IPv4 PORT` | Select one unicast IPv4 address and one nonzero port for the executable. Use either protocol word. |
| `net-show PATH` | Print the active endpoint or the denial state. |
| `net-run PATH TEXT` | Start a native ELF in one of two network slots, passing a 1–64 byte message. |
| `net-status` | Inspect slot, process ID, state, transport error and last delivered reply. Nonprintable bytes display as dots. |
| `net-stop SLOT` | Cancel slot 0 or 1. Release the VM and descriptors. |
| `net-revoke PATH` | Remove the endpoint and invalidate the current generation. |

## Application binary interface

Use `sdk/include/swamp.h`. The process enters with only `CAP_NET` (64) when the mounted ELF has a grant. A launch without a grant has zero capabilities. The sample exits with status 13 on denied socket creation. The register convention is `int 0x80` with the call number in RAX, arguments in RDI, RSI and RDX and a signed result in RAX.

| Call | C entry point | Result |
|---|---|---|
| 12 | `swamp_socket(protocol)` | Allocate a process-local descriptor for UDP (17) or TCP (6). |
| 13 | `swamp_connect(fd, ip, port)` | Bind the target. An address or port mismatch returns −1. The first send starts network I/O. |
| 14 | `swamp_socket_send(fd, data, length)` | Copy up to 64 bytes into kernel memory. Return the accepted length. |
| 15 | `swamp_socket_recv(fd, data, capacity)` | Copy one complete reply up to 256 bytes. −11 means pending. −90 preserves the reply when the output buffer is too small. |
| 16 | `swamp_close(fd)` | Drop the descriptor. A stale or foreign handle returns −9. |
| 17 | `swamp_net_request(&request)` | Copy the 76-byte launch record with the peer, message length and bytes. |

The SDK uses numeric IPv4 values and host-order ports. A process may hold two descriptors. Each accepts one outstanding transaction. TCP performs a handshake and sends the request with a write-side close. The peer must finish its response with FIN. UDP accepts a single datagram from the pinned peer. Retries can duplicate a request. Use idempotent services. The driver serializes transactions on one legacy VirtIO NIC and resets it at completion. Pending jobs yield the CPU to the desktop.

A mount owns its endpoint table. SwampWall assigns a new generation when a grant is replaced. The kernel checks the mounted executable, the SwampGuard ceiling and the generation before each resumption and before the next packet poll. A revocation drops staged bytes and cancels that owner. Closing or faulting wipes the descriptor table. Replies already delivered to the shell remain visible in slot status until reuse. The table holds 16 grants. It is volatile.

## Reproduction

```sh
make -j4 socket-check
make socket-live-runtime
make network-live-client-runtime
```

The BIOS and Live tests run Linux peers inside an isolated loopback namespace. They transform the request, hold one reply across a revocation and check both cancellation directions. The normal Live negative test observes the raw Ethernet link. For CI without unprivileged user namespaces use `NET_NAMESPACE="sudo unshare --net"`. Persistent streams, listeners, DNS for user processes, TLS, physical network drivers and VirtualBox networking are open.
