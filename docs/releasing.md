[English](releasing.md) · [Українська](releasing.uk.md) · [Русский](releasing.ru.md)

# Build and release

From the repository root on Linux, use Zig 0.13, a C compiler and Python 3. Increase the version in `src/version.h` (X.Y or X.Y.Z) and update the guides and download links before packaging.

```sh
zig cc -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows \
  src/glide.c -o Glide.exe -luser32 -lshell32 -lgdi32 -ladvapi32 -lcomdlg32 -ldwmapi -lwinhttp -lbcrypt
cc -O2 src/test.c -lm -o /tmp/glide-motion && /tmp/glide-motion
cc -O2 tests/manifest.c -o /tmp/glide-manifest && /tmp/glide-manifest
python3 tools/package.py Glide.exe
sha256sum -c SHA256SUMS
zig cc -target x86_64-windows-gnu -O2 tests/update_win.c -o updater-test.exe -lwinhttp -lbcrypt -ladvapi32
```

In a disposable Windows folder, place updater-test.exe and copies of both files from `updates/`. Run `updater-test.exe --replace-test-exe` there. This test uses local responses and replaces its own executable. Compare it with Glide.exe using `fc.exe /b updater-test.exe Glide.exe`. Check all three languages, the tray, exclusions and scrolling on Windows.

Commit the source, guides, new ZIP, SHA256SUMS and both update files together. Exclude credentials, personal files, test binaries and backups. Tag the commit and push with `git push --atomic origin main refs/tags/vX.Y` using the actual version. Publish the ZIP link. Verify anonymous access, the ZIP checksum and the tagged binary against the manifest on main. Restrict write access because the repository controls updates. Never move published tags.
