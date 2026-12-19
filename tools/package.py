"""Package the tested Windows build. Publish main and the matching tag together."""
import hashlib
import re
import sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
version = re.search(r'^#define GLIDE_VERSION "([0-9.]+)"', (root / 'src/version.h').read_text(), re.M)[1]
if not re.fullmatch(r'(?:0|[1-9][0-9]{0,3})(?:\.(?:0|[1-9][0-9]{0,3})){1,2}', version):
    raise SystemExit("Invalid version")
data = Path(sys.argv[1]).read_bytes()
if not 4096 <= len(data) <= 8*1024*1024 or not data.startswith(b'MZ') or ('Glide Scroll '+version+'\0').encode('utf-16le') not in data:
    raise SystemExit("Build does not match version.h")
pe = int.from_bytes(data[60:64], 'little')
if data[pe:pe+6] != b'PE\0\0\x64\x86':
    raise SystemExit("Expected a Windows x64 executable")
updates = root / 'updates'
updates.mkdir(exist_ok=True)
(updates/'Glide.exe').write_bytes(data)
(updates/'windows-x64.txt').write_bytes(f"{version} {len(data)} {hashlib.sha256(data).hexdigest()}\n".encode())
archive = root / 'downloads' / f'GlideScroll-{version}-Windows-x64.zip'
prefix = f'GlideScroll-{version}/'
with ZipFile(archive, 'w', compression=ZIP_DEFLATED) as z:
    z.writestr(prefix+'Glide.exe',data)
    for name in ['LICENSE','README.txt','README*.md','docs/*.png','docs/releasing*.md','src/*.h','src/*.c','Glide-Web/*.js','Glide-Web/manifest.json','Glide-Web/_locales/*/messages.json']:
        for path in sorted(root.glob(name)):
            z.write(path,prefix+path.relative_to(root).as_posix())
with ZipFile(archive) as z:
    assert not z.testzip() and z.read(prefix+'Glide.exe')==data
files = sorted((root/'downloads').glob('*.zip'))
(root/'SHA256SUMS').write_bytes(''.join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  downloads/{p.name}\n" for p in files).encode())
print(archive)
