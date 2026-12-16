# DoubleTalk Rockbox for the AGPTEK Rocker

This is Sean Randall's experimental, speech-first Rockbox build for the
**AGPTEK Rocker / Benjie T6**. It speaks Rockbox menus and text through an
in-process DoubleTalk synthesizer, without requiring prerecorded talk clips.

The ready-to-copy Rocker package does not contain proprietary speech data. It
is intended for Rocker owners who already possess a legal 512 KiB
`doubletalkpc.bin`. Other players will be considered as suitable hardware
becomes available.

- [Download the Rocker package](prebuilt/agptekrocker/rockbox-doubletalk.zip)
- [Verify its SHA-256 checksum](prebuilt/agptekrocker/SHA256SUMS)
- [Read the DoubleTalk technical and build notes](lib/doubletalk/README.md)

## What is installed where?

The installation has three separate parts:

1. The **official Rockbox bootloader** is installed into the player using the
   official Rockbox procedure. It starts before either the original interface
   or Rockbox. This repository does not replace or distribute it.
2. This project's **`.rockbox` directory** lives on the microSD card and
   contains the Rockbox application, Talkbox accessibility interface and
   DoubleTalk emulator. Updating this directory does not reflash the player.
3. Your **DoubleTalk ROM** also lives on the card. It is not included here and
   must not be shared without permission from its copyright holder.

In short: **official Rockbox bootloader, then this ZIP, then your own ROM**.

## Install when Rockbox already works

1. Back up the existing `.rockbox` directory on the microSD card.
2. Download and extract
   [`rockbox-doubletalk.zip`](prebuilt/agptekrocker/rockbox-doubletalk.zip) at
   the **root of the card**, allowing it to replace existing `.rockbox` files.
   Do not accidentally create `.rockbox/.rockbox`.
3. Create `.rockbox/doubletalk` and place your ROM at:

   ```text
   .rockbox/doubletalk/doubletalkpc.bin
   ```

4. Confirm that `doubletalkpc.bin` is exactly **524,288 bytes**.
5. Safely eject the card, return it to the Rocker and restart. Select Rockbox
   from the initial boot menu if prompted.

On a fresh configuration, this dedicated build enables synthesized speech by
default. Existing Rockbox settings are respected. If the ROM is missing,
unreadable or the wrong size, the player reports that speech synthesis is
unavailable.

## Install when the Rocker has only its original firmware

Use Rockbox's official
[AGPTEK Rocker installation page](https://www.rockbox.org/wiki/AgptekRocker#Installation_of_the_hosted_port).
Rockbox currently describes the hosted Rocker port as stable for everyday use
and says that **Rockbox Utility fully supports it**.

The simplest route is:

1. Follow that official page or Rockbox Utility to install the Rocker
   bootloader. Do not use a firmware or bootloader intended for another model.
2. When the official procedure asks for the ordinary Rockbox build, use this
   project's ZIP instead. Alternatively, complete the official installation,
   prove that ordinary Rockbox boots, and then replace `.rockbox` using the
   preceding instructions.
3. Add your own DoubleTalk ROM at the path shown above.

For manual installation, the official page also provides a pre-patched
`update.upt` based on Rocker firmware 20171101. Follow Rockbox's instructions,
including its filename, card-root and firmware-update requirements; those are
bootloader installation steps and are intentionally not duplicated or bundled
here. Keep recovery material, charge the player, and do not interrupt a
firmware update.

## Current scope

- AGPTEK Rocker package: built and linked, with the ROM deliberately omitted.
- Spoken menus, file names, settings, errors and supported text interfaces use
  the inherited Talkbox accessibility layer.
- DoubleTalk rate, pitch, volume and voice selections use the integrated
  emulator backend.
- H2/F20 native support is future work: the current native Rockbox toolchain
  does not yet provide the C++ runtime needed by this emulator.
- This is an experimental build. Keep a known-working `.rockbox` backup.

## Building from source

The source contains the BSD-licensed emulator but not `doubletalkpc.bin`. See
[`lib/doubletalk/README.md`](lib/doubletalk/README.md) for the toolchain,
configuration command, ROM boundary and validation status. The prebuilt ZIP is
provided so existing Rocker owners do not need to reproduce that toolchain.

## Project ancestry and licensing

This project builds upon Pates2004's
[Rockbox Accessible / Talkbox](https://github.com/Pates2004/rockbox-accessible)
and [Rockbox](https://www.rockbox.org/). Talkbox is the accessibility interface;
DoubleTalk is the synthesizer backend added here. Upstream history and its
developer documentation remain in this repository.

Rockbox files generally specify GPL-2.0-or-later. Inherited eSpeak components
retain their GPL-3.0-or-later licensing. The portable DoubleTalk emulator is
under the three-clause BSD license in [`lib/doubletalk/LICENSE`](lib/doubletalk/LICENSE).
The proprietary DoubleTalk ROM is neither relicensed nor distributed by this
project. Other inherited components retain their own notices.

This fork is not an official Rockbox release and does not imply endorsement by
Rockbox, Pates2004, DoubleTalk's copyright holder or AGPTEK.
