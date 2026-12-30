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

The ordinary Live and portable VirtualBox profiles start offline. Use the Q35 opt-in profile for the tested configuration. In a separate VirtualBox test VM with one emulated Intel PRO/1000 MT Desktop (82540EM), press **N** in the EFI menu for adapter handoff, then use **Settings → N** or `net-vbox on`. This last path needs VirtualBox testing. No physical adapter is supported.

## Network tools in Build 43

- `ipconfig` prints the address, mask, gateway and resolver. With no active clients it acquires a DHCP lease and caches the address configuration until half-life for the same adapter and MAC. Stopping networking clears the cache.
- `ping 10.0.2.2` sends ICMP echo to the QEMU gateway. `nslookup NAME` uses the existing DNS A-record resolver. The loopback test namespace has no public resolver.
- `netstat` shows running clients, peak flows, leases and cumulative byte counters. Monitor exposes RX, TX and the active interface.
- `net-off` or Settings **O** stops the device and pending flows. `net-on` or Settings **N** reopens an eligible VM profile. Applications still need their own grants.

For a local HTTP server on the authorized gateway, use these commands.

```text
net-allow /bin/http tcp 10.0.2.2 4243
http-get /about
net-status
wget /about result.txt
net-status
ramcat result.txt
```

The service on port 4243 runs during the socket tests. Supply your own test server for interactive use. The argument is a path on the granted numeric endpoint. There is no implicit destination lookup. `http-get` previews the response. `wget` saves a complete HTTP 200 response body with one matching Content-Length into volatile RAMFS. The maximum header is 2048 bytes and the maximum body is 8192 bytes. The client refuses overwrites, content or transfer encoding, redirects and truncated downloads. There is no HTTPS or automatic execution. Use only public test data on an isolated network.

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
| 18 | `swamp_stream_open(fd)` | Start a stream on a bound TCP descriptor. |
| 19 | `swamp_stream_write(fd, buf, len)` | Copy as much as fits. Return the number accepted or −11 on backpressure. |
| 20 | `swamp_stream_read(fd, buf, len)` | Drain available bytes, return −11 while waiting or zero at orderly EOF. |
| 21 | `swamp_stream_shutdown(fd)` | Send FIN after buffered output. Further writes return −32. |

The SDK uses numeric IPv4 values and host-order ports. A process may hold two descriptors. In request mode each accepts one outstanding transaction. TCP performs a handshake and sends the request with a write-side close. The peer must finish its response with FIN. UDP accepts a single datagram from the pinned peer. Retries can duplicate a request. Use idempotent services. Concurrent flows share one NIC and DHCP lease. A lease response for an old transaction cannot renew a new lease. Changed routing or lease expiry cancels all affected flows. Each flow has a separate source port, retry state and deadline. The last flow releases the device.

Stream mode is explicit and preserves the earlier transaction ABI. Each descriptor buffers up to 512 unacknowledged TX bytes and 2048 RX bytes. Read and write calls accept 1–4096 bytes per user range. Yield and retry on −11. The receiver announces a zero window when full and reopens it after a read. The current scheduler retains its 100-resumption budget. Progress resets the 20-second inactivity timer, with separate bounds for retransmission. Applications use the existing capability checks. See `userspace/stream.c`.

A mount owns its endpoint table. SwampWall assigns a new generation when a grant is replaced. The kernel checks the mounted executable, the SwampGuard ceiling and the generation before each resumption and before the next packet poll. A revocation drops staged bytes and cancels that owner. Closing or faulting wipes the descriptor table. Replies already delivered to the shell remain visible in slot status until reuse. The table holds 16 grants. It is volatile.

## Reproduction

```sh
make -j4 socket-check
make socket-live-runtime
make socket-intel-runtime
make socket-intel-live-runtime
make network-live-client-runtime
```

The BIOS and Live tests run Linux peers inside an isolated loopback namespace. They transform the request, hold one reply across a revocation and check both cancellation directions. The normal Live negative test observes the raw Ethernet link. For CI without unprivileged user namespaces use `NET_NAMESPACE="sudo unshare --net"`. Listeners, DNS for user processes, TLS, physical network drivers and VirtualBox network qualification remain open. The guest tests check two simultaneous TCP connections to the same host and port, a 16 KiB reply, HTTP transfers, cancellation and cold remount. The host tests cover window pressure, sequence wrap, renewal and expiry.

## Build 44 work in progress · Direct traffic policy

[Network settings and DNS controls](NETWORK.md) expose the same policy to an elevated desktop session. The DNS rule applies in addition to the per-application route and the global device lock.

Use `net-route PATH` to check the executable's route. Add `direct`, `required` or `block` to change it. A route change revokes the existing endpoint and cancels in-flight traffic. After returning to direct mode issue a fresh `net-allow`. Policies apply per mounted executable. Unmounting discards them. Direct mode still requires a matching grant.

`vpn-lock on` cancels active clients and blocks the underlying network device, including kernel DNS, ICMP and DHCP requests. `vpn-lock off` restores ordinary policy checks. Neither Settings nor `net-on` overrides the lock. A required route currently blocks traffic because there is no tunnel backend. These controls do not establish or encrypt a VPN connection.

Run `make route-live-runtime` to check the Ethernet output of an authorized Live guest during denial, then verify an ARP reply after unlock. The socket tests exercise cancellation and independent grants.
