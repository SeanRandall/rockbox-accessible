# DoubleTalk speech backend

This directory contains an optional Talkbox speech backend based on the
portable DoubleTalk emulator.  It preserves the existing Talkbox user
interface: speech is still queued through the normal voice thread and the
existing speech settings remain available.

## Licensing and ROM

The emulator source in `core/` is distributed under the three-clause BSD
license in `LICENSE`.  The DoubleTalk ROM is proprietary and is deliberately
not included in this repository or in built firmware.

To use this backend, supply a 524,288-byte ROM named
`doubletalkpc.bin` in:

```text
.rockbox/doubletalk/doubletalkpc.bin
```

Talkbox reports speech as unavailable if the file is absent, unreadable, or
the wrong size.  Do not publish the ROM with a build unless you have separate
permission to redistribute it.

## Configure

### Prebuilt AGPTEK Rocker package

Rocker owners with an existing working Rockbox installation can use the
[prebuilt experimental ZIP](../../prebuilt/agptekrocker/rockbox-doubletalk.zip).
Back up `.rockbox`, extract the ZIP at the root of the microSD card, add the ROM
at the path above, safely eject, and restart. The ZIP contains no ROM and no
bootloader. Do not use it on another player.

If Rockbox is not already installed, first use Rockbox's official
[Rocker installation procedure](https://www.rockbox.org/wiki/AgptekRocker#Installation_of_the_hosted_port).
Its bootloader is separate from this card package. Once the official bootloader
works, this ZIP replaces the ordinary `.rockbox` files on the card.

### Building from source

The backend currently targets the hosted AGPTEK Rocker port and the native
HiBy-family `erosqnative` port used by the H2/F20.  It is selected explicitly:

```sh
tools/configure --target=agptekrocker --type=n --integrated-doubletalk
tools/configure --target=erosqnative --type=n --integrated-doubletalk \
    --allow-experimental-espeak
```

`--integrated-doubletalk` also enables the common Talkbox/eSpeak-facing API;
the DoubleTalk adapter implements that API so the accessibility UI does not
need an engine-specific copy.

The H2 is not binary-compatible with the Rocker.  Use the correct H2 Rockbox
bootloader for the physical hardware revision and install a freshly built
`erosqnative` firmware image.  Never install the Rocker update image on an H2.

## Validation status

The AGPTEK Rocker path has been exercised on hardware.  The H2 path is a
build target pending physical-device testing.  In particular, audio latency,
battery use, available heap, suspend/resume, and long-form reading must be
measured on the player before release.

The native build requires the Rockbox `mipsel-elf` cross-toolchain.  Build it
with:

```sh
tools/rockboxdev.sh --target=i
```

Keep a normal Rockbox installation available for recovery while testing an
experimental speech image.
