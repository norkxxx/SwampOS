"""Use the published Live demo credentials through the normal UART input path."""

def login(proc, log, wait, *, root=True, exercise=False):
    wait(b"login: ")
    assert b"BOOT_OK" in log and b"swamp> " not in log
    start_auth = len(log)

    def send(data, marker):
        offset = len(log)
        proc.stdin.write(data+b"\n")
        proc.stdin.flush()
        wait(marker, offset)
        return log[offset:].replace(b"\r", b"")

    user, elevated = b"swamp> ", b"root@swamp> "
    if exercise:
        send(b"root", b"Password: ")
        denied = send(b"password", b"login: ")
        assert b"Authentication denied" in denied and user not in denied
        send(b"swamp", b"Password: ")
        assert b"Authentication denied" in send(b"bad-pass", b"login: ")
    send(b"swamp", b"Password: ")
    data = send(b"password", user)
    assert b"Live session as swamp" in data and elevated not in data
    if exercise:
        assert b"uid=1000(swamp)" in send(b"id", user)
        for cmd in [b"guard-reset /bin/hello", b"umount", b"net-on", b"vpn-lock off", b"vpn-dns direct", b"vpn-dns block", b"vpn-dns required"]:
            assert b"Permission denied" in send(cmd, user)
        send(b"sudo umount", b"Password: ")
        assert b"Authentication denied" in send(b"bad-pass", user)
        assert b"EXT4 mounted: read-only RAM volume" in send(b"storage", user)
        send(b"sudo whoami", b"Password: ")
        once = send(b"password", user)
        assert b"\nroot\n" in once and elevated not in once
        assert b"\nswamp\n" in send(b"whoami", user)
        for cmd in [b"fa", b"fark", b"Admin-Priv", b"sudo -i", b"su -"]:
            send(cmd, b"Password: ")
            send(b"password", elevated)
            assert b"uid=0(root)" in send(b"id", elevated)
            assert elevated not in send(b"exit", user)
        send(b"lock", b"login: ")
        send(b"swamp", b"Password: ")
        send(b"password", user)
        assert b"uid=1000(swamp)" in send(b"id", user)
        print("PASS: role checks, failed login, one-shot sudo, interactive aliases, exit and lock")
    if root:
        send(b"su root", b"Password: ")
        send(b"password", elevated)
    assert b"password" not in log[start_auth:] and b"bad-pass" not in log[start_auth:]
