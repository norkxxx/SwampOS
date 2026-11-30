from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
from hashlib import file_digest
import shutil

root = Path('SwampOS-Farkuad')
output = Path('downloads/build39')
output.mkdir(parents=True, exist_ok=True)
previous = Path('downloads/build38/SwampOS-v0.20.0-dev-build38-r1.zip')
image = 'SwampOS-Awakens-dev39-Live.iso'
archive = output / 'SwampOS-v0.20.0-dev-build39.zip'
wrapper = output / (image + '.zip')
report = output / (image + '.report')
screen = output / 'SwampOS-build39-SwampGuard.png'

def digest(p):
    with p.open('rb') as f:
        return file_digest(f, 'sha256').hexdigest()

with ZipFile(previous) as z:
    prior = set(z.namelist())
    z.extractall()
    for info in z.infolist():
        mode = (info.external_attr >> 16) & 0o777
        if mode:
            Path(info.filename).chmod(mode)
for rel in ["AGENTS.md","BUILD-HISTORY.md","CHANGELOG.md","CODEX-HANDOFF.md","DIFF-REPORT.md","FEATURES.md","HANDOFF.md","KNOWN-BUGS.md","MISSING.md","README.md","RELEASE.md","ROADMAP.md","START-CODEX.txt","TEST-REPORT.md","TREE.txt","assets/awakens-banner.svg","boot/uefi/live_menu.h","kernel/main.c","kernel/storage.c","tests/guard_host.c","tests/live_boot.py"]:
    shutil.copy2(rel, root / rel)
build = root / 'build'
protected = {'BOOTLAB.EFI', 'BOOTX64.EFI', 'LOGIN.EFI', 'SwampBoot-GPT.img'}
for p in build.iterdir():
    incoming = Path('build') / p.name
    if p.is_file() and incoming.is_file() and p.name not in protected:
        shutil.copy2(incoming, p)
for name in ['SHA256SUMS', 'IMAGE-SHA256SUMS', 'Farkuad-Live.iso.sha256']:
    path = build / name
    entries = [line.split(maxsplit=1)[1] for line in path.read_text().splitlines()]
    path.write_text(''.join(digest(build / n) + '  ' + n + '\n' for n in entries))
logs = build / 'logs'
for name in ['build', 'host', 'usb', 'optical']:
    shutil.copy2('ci-' + name + '.log', logs / ('build39-ci-' + name + '.log'))
for name in ['farkuad-usb-guest.log', 'farkuad-optical-guest.log']:
    shutil.copy2(Path('build') / name, logs / ('build39-ci-' + name))
iso = build / 'Farkuad-Live.iso'
report.write_text((build / 'Farkuad-Live.iso.report').read_text().replace('ISO: Farkuad-Live.iso', 'ISO: ' + image))
note = '## GitHub runner build\n\nThis ZIP was rebuilt on GitHub from Build 39 source. The local development build and its checks are recorded below. The runner image SHA-256 is `' + digest(iso) + '`. The protected Farkuad fallback components and previous logs are retained from Build 38 r1. Build, host and guest outputs are in `build/logs/build39-ci-*`.\n\n'
p = root / 'TEST-REPORT.md'
s = p.read_text()
first, rest = s.split('\n', 1)
p.write_text(first + '\n\n' + note + rest)
files = sorted(p for p in root.rglob('*') if p.is_file())
(root / 'TREE.txt').write_text(root.name + '/\n' + ''.join('  ' + str(p.relative_to(root)) + '\n' for p in files))
with ZipFile(archive, 'w', ZIP_DEFLATED, compresslevel=6) as z:
    for p in files:
        z.write(p)
with ZipFile(wrapper, 'w', ZIP_DEFLATED, compresslevel=9) as z:
    z.write(iso, image)
with ZipFile(archive) as z, ZipFile(previous) as old, ZipFile(wrapper) as w:
    assert z.testzip() is None and w.testzip() is None and prior.issubset(z.namelist())
    for n in prior:
        if '/build/logs/' in n or n.split('/')[-1] in protected:
            assert old.getinfo(n).CRC == z.getinfo(n).CRC
    for line in (build / 'SHA256SUMS').read_text().splitlines():
        expected, n = line.split(maxsplit=1)
        with z.open(str(build / n)) as f:
            assert file_digest(f, 'sha256').hexdigest() == expected
    with w.open(image) as f:
        assert file_digest(f, 'sha256').hexdigest() == digest(iso)
manifest = output / 'SwampOS-build39-SHA256SUMS.txt'
manifest.write_text(''.join(digest(p) + '  ' + (image if p == iso else p.name) + '\n' for p in [archive, iso, wrapper, report, screen]))
print(manifest.read_text())
