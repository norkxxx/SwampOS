#!/usr/bin/env python3
"""Package an already tested CI image, its corresponding source and VM evidence."""
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
STATUS = json.loads((ROOT / "BUILD_STATUS.json").read_text())
PREFIX = "SwampOS-" + STATUS["version"]
STAMP = tuple(map(int, STATUS["date"].split("-"))) + (0, 0, 0)
DOCS = ("README.md", "RELEASE.md", "BUILD_STATUS.json", "PROJECT_STATE.md",
        "TEST-REPORT.md", "CHANGELOG.md", "HANDOFF.md", "FEATURES.md", "MISSING.md",
        "KNOWN-BUGS.md", "DIFF-REPORT.md", "BUILD-HISTORY.md", "ROADMAP.md",
        "AGENTS.md", "CODEX-HANDOFF.md", "scripts/package-desktop.py",
        "docs/DESKTOP-43.1.md", ".github/workflows/desktop-publish.yml",
        *("docs/evidence/43.1/" + name + ".png" for name in
          ("appearance-1", "processes", "paint", "editor", "calculator", "packages")))


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def digest(data):
    return sha256(data).hexdigest()


def checksums(files):
    return "".join(f"{digest(files[k])}  {k}\n" for k in sorted(files)).encode()


def archive(dest, files, modes):
    with ZipFile(dest, "x", ZIP_DEFLATED, compresslevel=9) as z:
        for name in sorted(files):
            info = ZipInfo(name, STAMP)
            info.create_system = 3
            info.external_attr = (0o100000 | modes.get(name, 0o644)) << 16
            z.writestr(info, files[name], compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(dest) as z:
        require(z.testzip() is None, f"CRC failure in {dest}")


def source_tree(build):
    files, modes = {}, {}
    with ZipFile(build / "SwampOS-source.zip") as src:
        for item in src.infolist():
            if item.is_dir():
                continue
            path = PurePosixPath(item.filename)
            require(path.parts[0] == "SwampOS" and ".." not in path.parts
                    and "\\" not in item.filename and len(path.parts) > 1, "invalid path")
            require(path.parts[1] not in ("build", "downloads", ".git"), "unexpected payload")
            require(item.filename not in files, "duplicate source")
            files[item.filename] = src.read(item)
            modes[item.filename] = (item.external_attr >> 16) & 0o777 or 0o644
    for path in DOCS:
        files["SwampOS/" + path] = (ROOT / path).read_bytes()
    modes["SwampOS/scripts/package-desktop.py"] = 0o755
    return files, modes


def package(build, vbox, out):
    require((build / "source-commit.txt").read_text().strip() == STATUS["tested_commit"],
            "source does not match the qualified revision")
    iso = (build / "Farkuad-Live.iso").read_bytes()
    require(digest(iso) == STATUS["iso"]["sha256"] and
            len(iso) == STATUS["iso"]["bytes"], "wrong ISO")
    require(digest((build / "FARKUAD.EFI").read_bytes()) ==
            STATUS["iso"]["embedded_efi_sha256"], "wrong EFI payload")
    with tempfile.TemporaryDirectory() as td:
        work = Path(td)
        (work / "build").symlink_to(build.resolve(), target_is_directory=True)
        subprocess.run([sys.executable, ROOT / "tests/live_image.py"], cwd=work, check=True)
        other = work / "rebuilt.iso"
        subprocess.run([sys.executable, ROOT / "tools/mkiso.py", other,
                        build.resolve() / "FARKUAD.EFI"], cwd=work, check=True)
        require(digest(other.read_bytes()) == digest(iso), "ISO reconstruction mismatch")
    require((vbox / "iso.sha256").read_text().split()[0] == digest(iso),
            "VirtualBox tested a different image")
    serial = (vbox / "serial.log").read_bytes()
    for marker in (b"BOOT_OK", PREFIX.replace("-", " ", 1).encode(), b"Removed unchanged RAM tree.",
                   b"Files changed. Keeping the entire directory.", b"studio.swpaint"):
        require(marker in serial, f"missing guest evidence for {marker!r}")
    files, modes = source_tree(build)
    files["SwampOS/TREE.txt"] = "".join(n[8:] + "\n" for n in sorted(files)).encode()
    out.mkdir(parents=True, exist_ok=True)
    name = PREFIX + "-Live.iso"
    with (out / name).open("xb") as f:
        f.write(iso)
    archive(out / (name + ".zip"), {name: iso, name + ".sha256": checksums({name: iso})}, {})
    archive(out / (PREFIX + "-Source.zip"), files, modes)
    for key in ("Farkuad-Live.iso", "Farkuad-Live.iso.sha256", "Farkuad-Live.iso.report",
                "source-commit.txt", "FARKUAD.EFI", "kernel.elf", "kernel.bin",
                "SwampOS.img", "vault.ext4"):
        files["SwampOS/build/" + key] = (build / key).read_bytes()
    for p in sorted(build.glob("*.log")):
        files["SwampOS/build/logs/" + p.name] = p.read_bytes()
    for p in sorted(vbox.iterdir()):
        if p.suffix == ".png" or p.name in ("serial.log", "iso.sha256"):
            files["SwampOS/build/virtualbox/" + p.name] = p.read_bytes()
    files["SwampOS/TREE.txt"] = "".join(n[8:] + "\n" for n in sorted(files)).encode()
    files["SwampOS/SHA256SUMS"] = checksums({k[8:]: v for k, v in files.items()})
    archive(out / (PREFIX + "-Full.zip"), files, modes)
    assets = {p.name: p.read_bytes() for p in out.glob(PREFIX + "-*") if p.is_file()}
    (out / "SHA256SUMS.txt").write_bytes(checksums(assets))
    print((out / "SHA256SUMS.txt").read_text(), end="")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    for arg in ("build", "vbox", "out"):
        ap.add_argument(arg, type=Path)
    options = ap.parse_args()
    package(options.build, options.vbox, options.out)
