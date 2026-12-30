"""Differential SwampPKG host producer -> actual guest verifier and in-memory store."""
import ctypes as C
import io
import stat
import sys
import unittest
import zipfile
from pathlib import Path
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives import serialization

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
import swp

lib = C.CDLL(str(root / "build/depot-host.so"))
lib.installed.restype = C.c_char_p
lib.depot_result.restype = C.c_char_p
key = Ed25519PrivateKey.generate()
pub = key.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
OK, ZIP, META, SIGN, HASH, DUP, FULL, MISSING, SAME, OLD, DEP, CYCLE, IN_USE, NO_UNDO, DENY, EMPTY, DAMAGED, ABORT = range(18)


def package(name="app", version="1.0.0", deps=None, data=b"hello", console=True, issuer=key):
    return swp.build(name, version, {"bin/"+name: data}, issuer, deps, ["console"] if console else [])


def mutate(archive, member, transform, resign=False, mode=stat.S_IFREG):
    with zipfile.ZipFile(io.BytesIO(archive)) as z:
        parts = {k: z.read(k) for k in z.namelist()}
    parts[member] = transform(parts[member])
    if resign:
        parts["signature.ed25519"] = key.sign(swp.DOMAIN + parts["manifest.json"])
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        for path, data in parts.items():
            info = zipfile.ZipInfo(path)
            info.create_system = 3
            info.external_attr = (mode | 0o644) << 16
            z.writestr(info, data)
    return out.getvalue()


def verify(blob):
    return lib.verify(blob, len(blob))


def txn(*blobs, dry=False):
    lib.begin()
    for b in blobs:
        rc = lib.push(b, len(b)) if isinstance(b, bytes) else lib.erase(b.encode())
        if rc:
            assert lib.commit(0) == ABORT
            return rc
    return lib.commit(dry)


class Depot(unittest.TestCase):
    def setUp(self):
        lib.reset(pub)

    def test_interop(self):
        for n in (0, 1, 55, 56, 63, 64, 127, 128, 8192, 58000):
            data = bytes(i % 251 for i in range(n))
            b = package(data=data)
            self.assertEqual(swp.verify(b, key.public_key())["name"], "app")
            self.assertEqual(verify(b), OK)
        b = swp.build("a-2", "999999999.2.10", {"dir/hello_x": b"ok", "bin/z": b""}, key)
        self.assertEqual(verify(b), OK)

    def test_tamper(self):
        b = package()
        self.assertEqual(verify(package(issuer=Ed25519PrivateKey.generate())), SIGN)
        for member, error in (("manifest.json", SIGN), ("signature.ed25519", SIGN), ("payload/bin/app", HASH)):
            self.assertEqual(verify(mutate(b, member, lambda part: part[:-1]+bytes([part[-1]^1]))), error)
        self.assertEqual(verify(mutate(b, "manifest.json", lambda part: part, mode=stat.S_IFLNK)), ZIP)
        for i in range(len(b)):
            self.assertNotEqual(verify(b[:i]), OK)
        self.assertEqual(verify(b + b"trailing"), ZIP)

    def test_even_signed_malformed_manifests_fail(self):
        b = package()
        for a,v in [(b'"format":1',b'"format":1,"format":1'),(b'1.0.0',b'01.0.0'),
                    (b'"console"',b'"network"'),(b'bin/app',b'../test'),(b'"name"',b' "name"'),
                    (b'"size":5',b'"size":6'),(b'"size":5',b'"size":05')]:
            self.assertEqual(verify(mutate(b,"manifest.json",lambda data: data.replace(a,v), True)), META)

    def test_upgrade(self):
        app = package(deps={"base":"1.0.0"})
        base = package("base", console=False)
        self.assertEqual(txn(app), DEP)
        self.assertEqual(txn(app,base,dry=True), OK)
        self.assertEqual(lib.revision(),0)
        self.assertIsNone(lib.installed(b'app'))
        self.assertEqual(txn(app,base), OK)
        self.assertEqual(lib.grant(b'app',1),OK)
        self.assertEqual(lib.grant(b'base',1),DENY)
        self.assertEqual(txn("base"), IN_USE)
        self.assertEqual(txn(package("base","2.0.0")), IN_USE)
        self.assertEqual(txn(package(version="2.0.0"),b"broken"),ZIP)
        self.assertEqual(lib.revision(),1)
        self.assertEqual(lib.granted(b'app'),1)
        upgrade = package(version="1.10.0",deps={"base":"2.0.0"},data=b"new")
        self.assertEqual(txn(upgrade,package("base","2.0.0")), OK)
        self.assertEqual(lib.granted(b'app'),0)
        self.assertEqual(lib.match(b'app',b'bin/app',b'new',3),1)
        self.assertEqual(txn(upgrade), SAME)
        self.assertEqual(txn(package(version="1.9.99")), OLD)
        self.assertEqual(lib.undo(), OK)
        self.assertEqual(lib.granted(b'app'),0)
        self.assertEqual(lib.match(b'app',b'bin/app',b'hello',5),1)
        self.assertEqual(lib.undo(), NO_UNDO)
        self.assertEqual(txn("base","app"), OK)
        self.assertIsNone(lib.installed(b'app'))
        self.assertEqual(lib.undo(), OK)
        self.assertEqual(lib.installed(b'app'),b'1.0.0')

    def test_graph_and_capacity(self):
        a=package("a",deps={"b":"1.0.0"})
        b=package("b",deps={"a":"1.0.0"})
        self.assertEqual(txn(a,b), CYCLE)
        self.assertEqual(txn(a,a), DUP)
        self.assertEqual(txn(), EMPTY)
        self.assertEqual(txn(*[package("pkg"+str(i)) for i in range(8)]), OK)
        self.assertEqual(txn(package()), FULL)
        self.assertEqual(txn("missing"), MISSING)
        self.assertEqual(lib.revision(),1)

    def test_recheck(self):
        self.assertEqual(txn(package()), OK)
        self.assertNotEqual(lib.damage(b'app'), OK)
        self.assertEqual(lib.grant(b'app',1),DAMAGED)
        self.assertEqual(txn(package("other")), DAMAGED)
        self.assertEqual(lib.revision(),1)


if __name__=="__main__":
    unittest.main()
