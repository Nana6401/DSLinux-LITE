# Making a DSLinux-LITE package

`dspkg` installs local packages from the SD card. A package is an uncompressed
USTAR archive named after the package, such as `hello-ds.tar`. Put it in
`/linux/Packages` on your SD card. DSLinux-LITE installs the files under
`/linux/Installed/<name>` and runs apps with `dspkg run <name>`. This guide targets DSLinux-LITE 1.2.0
with a writable DLDI-compatible FAT SD card.

## Choose a package type

Start with `shell` for scripts. Use `data` for assets or shared files. Use
`flat` if you already have a native DS Linux bFLT executable.

| On the SD card | Purpose |
| --- | --- |
| `linux/DS/` | Your home folder and personal files |
| `linux/Packages/hello-ds.tar` | Archive you copy from your computer |
| `linux/Installed/hello-ds/` | Files created by `dspkg install hello-ds` |

## Build a shell package

Save the script below as `make_hello.py` on your computer. Run
`python3 make_hello.py`, or `py make_hello.py` on Windows. The script creates
`hello-ds.tar` in your current folder. Inside it, `package.ini` describes the
package and `bin/hello.sh` is the program.

```text
hello-ds.tar
  package.ini
  bin/hello.sh
```

```python
from io import BytesIO
from tarfile import TarInfo, USTAR_FORMAT, open as tar_open

manifest = b"name=hello-ds\nversion=1.0.0\ntype=shell\nentry=bin/hello.sh\n"
script = rb"""printf 'Hello from DSLinux-LITE, %s!\n' "${1:-DS}"
"""
with tar_open("hello-ds.tar", "w", format=USTAR_FORMAT) as archive:
    for name, content in (("package.ini", manifest), ("bin/hello.sh", script)):
        entry = TarInfo(name)
        entry.mode = 0o755 if name.startswith("bin/") else 0o644
        entry.size = len(content)
        archive.addfile(entry, BytesIO(content))
```

Copy `hello-ds.tar` to `linux/Packages` on your SD card. Start DSLinux-LITE
and run the following commands at the `ds#` prompt.

```sh
dspkg install hello-ds
exec dspkg run hello-ds yourusername
```

You should see `hello-ds: installed` after the first command and
`Hello from DSLinux-LITE, yourusername!` after the second. Arguments after the
package name are passed to the entry point.

Use `exec dspkg run` from the boot shell for shell packages on the 4 MiB
DS. It releases the current shell's memory before starting the package's
shell. DSLinux-LITE starts a fresh shell when the package exits.

## Add files to your own package

Change `name`, `version`, and `entry` in the manifest, and use the same name
in the output `.tar` filename. Replace the sample script with your own code.
To package a file from your computer, use `Path("example.txt").read_bytes()`
from Python's `pathlib` module, then add a pair such as
`("share/example.txt", contents)` to the archive's file list. Keep
`package.ini` first. The installed file is available at
`"$DSPKG_PACKAGE/share/example.txt"`.

## Manifest and archive rules

- `name` is required. Start with a lowercase ASCII letter, then use lowercase
  ASCII letters, digits, or hyphens. The maximum is 31 characters. The archive
  filename must match the name plus `.tar`.
- `version` is required. Use up to 31 digits and dots, such as `1.0.0`.
  Empty components and leading or trailing dots are invalid.
- `type` is required. Use `shell` for BusyBox `sh` scripts, `flat` for Nintendo
  DS ARM Linux bFLT programs, or `data` for files another app reads.
- `entry` is required for `shell` and `flat`. It must name a regular file in the
  archive. Leave it out for `data`.
- `depends` is optional. List up to six package names separated by spaces,
  such as `depends=hello-data shared-art`. Put their tar files beside the
  main archive. The installer resolves dependencies by name and accepts
  installed dependencies. One install can resolve up to 12 distinct
  packages in total, including the requested package. Dependency cycles
  cause the install to fail.
- Put `package.ini` first. Use one `key=value` per line, LF endings, and no
  byte-order mark (BOM). Keep it smaller than 1 KiB. Write each field once
  and keep comments and extra keys out of the manifest.
- Include only regular files in an uncompressed USTAR archive. The installer
  creates parent directories from file paths. Use relative paths of at most
  99 ASCII characters made from letters, digits, `-`, `_`, `.`, and `/`.
  Empty path components, `.`, and `..` are invalid. Keep the payload at or
  below 32 MiB. The Nintendo DS has 4 MiB of RAM, so runtime memory has a
  much smaller budget.

## Package shared data

Make a `hello-data.tar` archive with this `package.ini` first, followed by
a text file at `share/message.txt`.

```ini
name=hello-data
version=1.0.0
type=data
```

Add `depends=hello-data` to your app's manifest. Copy both archives to
`linux/Packages` and install the app by name. `dspkg` installs the
dependency first.

When an app runs, `DSPKG_PACKAGE` is its own installed directory and
`DSPKG_INSTALLED` is `/linux/Installed`. For example:

```sh
cat "$DSPKG_PACKAGE/share/example.txt"
cat "$DSPKG_INSTALLED/hello-data/share/message.txt"
```

These paths work from any current directory. Use an explicit path to
launch a bundled executable or read a file. Place files your app needs
alongside it or in a named data dependency.

## Package a native executable

Build a bFLT program for ARMv5TE soft-float and the DS's no-MMU Linux
kernel. The [build notes](BUILD.txt) show how the project compiles and
wraps its freestanding ARM programs as bFLT. Use your compiled bFLT file
as the `bin/my-app` archive entry and set:

```ini
name=my-app
version=1.0.0
type=flat
entry=bin/my-app
```

Save the archive as `my-app.tar`, then use `dspkg install my-app` and
`dspkg run my-app`. The loader for `flat` expects bFLT. Renaming a Windows
executable or an ordinary Linux ELF file leaves its format unchanged.
Keep your executable and its working memory small enough to run alongside
the kernel and shell.

## Test a new build

The current commands are `install` and `run`. Installing again under an
already installed name reuses that package, even when a newer archive is on
the card. For quick iteration, use a unique test name for each build. The
manifest version records the build. For a second test build, create
`hello-ds-test2.tar` with `name=hello-ds-test2` and use that name when
installing and running it.

## Common errors

| Message | What to check |
| --- | --- |
| `mount a writable microSD before using packages` | Boot with a writable FAT card in your DLDI-compatible flashcart. |
| `missing Packages/NAME.tar` | Check the archive filename and the `linux/Packages` folder. For a dependency, copy its archive to the same folder. |
| `invalid manifest in NAME.tar` | Check that the first entry is `package.ini`, the manifest uses LF line endings, and `name` matches the archive filename. |
| `could not safely extract NAME.tar` | Rebuild as uncompressed USTAR. List the files individually so the archive contains regular files only. Check that the entry point is present. |
| `dependency cycle at NAME` | Look for packages that depend on each other, directly or through other packages. |
| `no installed app named NAME` | Run `dspkg install NAME` first and check that its type is `shell` or `flat`. Data packages are read by apps. |
| `Out of memory` or `Segmentation fault` while launching a shell package | If the boot shell is still running, try `exec dspkg run NAME` from its prompt. |
