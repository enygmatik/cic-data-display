# Dependencies

[`dependencies.lock.json`](../dependencies.lock.json) lists everything the build takes from outside, and nothing else is downloaded:

| Dependency | What we take | Pinned by |
| --- | --- | --- |
| CIC Plugin Framework, installer | The files in `CFW/` and `copie_scr.sh`, copied unchanged by `make usb` | Release, SHA-256, list of files |
| CIC Plugin Framework, source | `cicfw/module.h` for our module, and what [our change](#our-change-to-cfw) is built from | Commit, one SHA-256 over all files, its ABI numbers |
| CIC Live Monitor, engine reader | The 16 files `n57-collect` is compiled from, unchanged, `n57/core.h` for our module, its notice and license, and two of its tests | Version, commit, SHA-256 of every file |
| QNX SH4 compiler image | The cross compiler | Image digest |

`min_framework` in `plugin.ini` is the oldest framework the app runs on: 7, which is CFW 0.12. `make test` fails when it is higher than the pinned one.

The app has no other dependency. The tools use only Python's standard library and the tests use Node without packages.

## Our change to CFW

[`cfw/hmi_dashboard.patch`](../cfw/hmi_dashboard.patch) adds a page to the pinned CFW, [`hmi_dashboard`](hmi-dashboard.md). `make usb` does not use it: that stick has CFW exactly as released. `make usb-dashboard` replaces two of its files, both on the CIC's hard disk:

| File | What it is | How we make it |
| --- | --- | --- |
| `CFW/runtime.so` | CFW's main program, which runs inside BMW's software | Compiled from the patched source with our compiler image, by `.cic-dev/compile-cfw.sh` |
| `CFW/slot.xml` | The template for the pages of an app that is opened from a BMW menu | Written by the patched `tools/build.py` of CFW |

The author builds CFW with another, older compiler. The unchanged source compiled with ours gives a program with the same functions and the same library, but **our build has not run in a car**. The files for the flash memory are always the released ones. Inserting the `stick/standard/` stick brings the released files back.

`make test` applies the patch and runs its test of the page. The rest of CFW's own tests need Linux, and are run by hand when the patch changes.

When CFW has the page in a release, the patch and `make usb-dashboard` go.

## Moving a pin

```sh
make deps-check                 # is there a newer release of CFW or of the reader?
make deps-bump CFW=0.13.0       # move the lock, show what changed in the header and the installer, and try our change on it
make deps-bump READER=0.5.10    # the same for the reader: a release, or a full commit
```

After a bump, review the printed changes, update [NOTICE.md](../NOTICE.md) and the documents that name the version, run `make test usb usb-dashboard`, and repeat the [bench checks](bench.md) on a head unit. The installer and the source always move together. Nothing is updated automatically.

## The engine reader

The reader is pinned file by file and not by its archive, because GitHub makes the archive of a commit on request and its bytes can change. `sources` in the lock lists what `n57-collect` is compiled from. When a newer reader is built from another file, add it to `sources` and to `files` with `""` as its SHA-256 and run the bump again; the bump fills in the digest. The bump prints what changed in `include/n57/core.h` and in the sources. The build stops when the reader's license differs from ours or `NOTICE.md` lacks its notice and commit.

[Engine data](engine-data.md#public-and-private-builds-of-the-reader) says which parts of the upstream package we leave out, and why.
