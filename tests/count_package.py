"""The packaged payload must match the Linux utility and process real input."""
from pathlib import Path
import subprocess
import tempfile
import random

with tempfile.TemporaryDirectory() as folder:
    subprocess.run(["dpkg-deb","--extract","applications/catalog/count.deb",folder],check=True)
    binary=Path(folder)/"usr/bin/count"
    assert binary.read_bytes()==Path("applications/catalog/count.elf").read_bytes()
    rng=random.Random(43)
    for n in (0,1,7,31,511,512,513,4096,8192):
        source=rng.randbytes(n)
        expected=f"Count {source.count(bytes([10]))} {len(source.split())} {len(source)}\n".encode()
        result=subprocess.run([binary],input=source,capture_output=True,check=True,timeout=3)
        assert result.stdout==expected,(n,expected,result.stdout)
print("PASS: original amd64 DEB executable on Linux, line/word/byte counts, 9 boundary cases")
