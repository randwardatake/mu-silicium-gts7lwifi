# Mu-Silicium — Galaxy Tab S7 Wi-Fi (gts7lwifi) patch set

I keep my Mu-Silicium changes for the Galaxy Tab S7 Wi-Fi (SM-T870, `gts7lwifi`)
in this repository. I do **not** fork the whole Mu-Silicium tree: most of it is
upstream code, so I publish only the files I changed or added, plus the
instructions to apply them to a clean checkout.

My full port lives in [unixnu-gts7lwifi](https://github.com/randwardatake/unixnu-gts7lwifi).
This repository only carries the firmware side.

## What I changed

| File | What I do there |
|---|---|
| `Platforms/Samsung/gts7lwifiPkg/` | New platform package adapted from `pipaPkg` (Xiaomi Pad 5): DSC/FDF/DEC, `MemoryMapLib` (DXE heap `0x98900000..0x9BC00000`, display reserved `0x9C000000..0x9E400000`, Kernel row `0xA0000000..0xB0000000`, firmware FD at `0x9FC00000`, 3 MiB), `ConfigurationMapLib`, `DeviceBuild.py`, include lists, and `RamLogDumpDxe` |
| `Platforms/Samsung/gts7lwifiPkg/Driver/RamLogDumpDxe/` | Dumps the framebuffer serial RAM log ring (`0xB0000000`, magic `DBGC`) over adb / recovery on request |
| `Platforms/Samsung/gts7lwifiPkg/Driver/AndroidEntryDxe/` | Prefers the `LoadedImage` device FV for `AndroidLoader` lookup, falls back to scanning FVs, and checks file presence with `ReadFile` instead of `ReadSection` |
| `Resources/Configs/gts7lwifi.toml` | Build config: FD base `0x9FC00000`, size `0x300000`, `requires_kernel_header = true`, `header_version = 1`, gzip, `append_dtb = true` |
| `BootShim/BootShim.S` | One-line fix: `.quad FD_SIZE` → `.quad FD_SIZE + 112` (the 112-byte Android boot image header must be counted, otherwise the FD offset is wrong by 112 bytes) |
| `Silicon/Silicium/SiliciumPkg/Library/FrameBufferSerialPortLib/FrameBufferSerialPortLib.c` | Serial console hardening: static cursor instead of a framebuffer-tail cursor, cached framebuffer geometry, checked memory-region lookup, and a 4 MiB `DBGC` RAM log ring at `0xB0000000` that mirrors serial output before the framebuffer |
| `Silicon/Silicium/SiliciumPkg/Library/MsBootOptionsLib/MsBootOptionsLib.c` | Falls back to `ReadFile` when `ReadSection` fails during FV boot option creation |
| `Mu_Basecore/UefiCpuPkg/Library/CpuExceptionHandlerLib/AArch64/CpuExceptionHandlerLib.c` | Minimal exception dump: I removed the V-register block and the stack walk. On this panel the framebuffer serial path clears the whole screen on Y wrap, which erased the register block; two smaller prints survive |

Everything else in my Mu-Silicium checkout is upstream or belongs to UniXNU's
own patches (BootManagerMenuApp, UsbBusDxe, AuthVariableLib, timer counter
libs). I do not publish those here; they are not mine.

## How I apply this patch set

```bash
git clone --recurse-submodules https://github.com/Project-Silicium/Mu-Silicium
cd Mu-Silicium
cp -r <this-repo>/src/mu-silicium/* .
```

Then I build the `gts7lwifi` target the usual way and get `boot.img` out of
`Binaries/gts7lwifi/`.

The recovery partition on my device (`sda22`, 128 MiB) is the boot slot, and
the firmware FD sits at `0x9FC00000` after the 36 MiB display-reserved region —
that is why `MemoryMapLib` looks the way it does. The stock DTB's
`cont_splash_region@0x9c000000` (size `0x2300000`) confirms the framebuffer
base.

## Notes

- **CR-only line endings.** Mu-Silicium tracks parts of the tree with CR-only
  endings. `CpuExceptionHandlerLib.c` is one of them; I keep the original
  endings so the diff stays reviewable (`git diff --ignore-cr-at-eol`).
- **PILDxe binary patch.** The vendor `PILDxe.efi` calls
  `GetSectionFromAnySection` and dereferences the result without a NULL check,
  which faults at `NULL + 0x28` when no PIL firmware section exists. I patch
  the one unchecked call site (`cbz`) in the binary and document it in my
  STATUS.md rather than vendoring the binary here.
- **Symlinks.** `DarwinBootPkg` and `UniXNUPkg` in my checkout are symlinks
  into the UniXNU tree. I do not publish them; they are UniXNU code, not
  firmware changes.

## License

BSD-2-Clause, see [LICENSE](LICENSE). The files under `src/` keep their
original upstream copyright headers.
