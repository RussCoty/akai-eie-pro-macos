# Akai EIE Pro audio driver for macOS

An experimental Core Audio plug-in for the Akai EIE Pro USB interface (`09e8:0010`) on Apple Silicon. It exposes four inputs and four outputs through Core Audio while System Integrity Protection stays enabled. This is an independent project.

## Tested hardware and software

On an Apple Silicon Mac running macOS Tahoe 26.6.2, the plug-in streamed all four inputs and outputs simultaneously at 48 kHz. EXIT DAW saved a four-track recording at 48 kHz and routed a test tone to outputs 1–2 with a 512-frame buffer. The physical playback signal and sample rates other than 48 kHz are unverified. The rear 5-pin MIDI ports are outside the scope of this audio plug-in.

## Build and install

Install Xcode or its Command Line Tools, then run these commands from the repository root on an Apple Silicon Mac.

```sh
make -C hal_plugin sign
codesign --verify --strict hal_plugin/build/AkaiEiePro.driver
```

Quit audio apps before installing. The following commands install a fresh copy and restart Core Audio. If `AkaiEiePro.driver` is already installed, move the existing bundle out of `/Library/Audio/Plug-Ins/HAL` first.

```sh
driver=/Library/Audio/Plug-Ins/HAL/AkaiEiePro.driver
test ! -e "$driver" &&
  sudo ditto hal_plugin/build/AkaiEiePro.driver "$driver" &&
  sudo chown -R root:wheel "$driver" &&
  sudo killall -TERM coreaudiod
```

With the interface powered and connected, open Audio MIDI Setup and select **AKAI EIE Pro**. Set the format to **48 kHz**. In your DAW, select it for both input and output and start with a **512-frame** buffer.

## Credits and license

Based on Ewan M.’s Core Audio prototype, with changes to the plug-in’s `Info.plist` on 29 November 2026 to declare the USB user clients used on Tahoe. The build now discovers the SDK through `xcrun`. [Upstream source at commit `6bf8ed8`](https://github.com/ewan-m/akai-eie-pro-mac/tree/6bf8ed87fc1ffbe3702199d8d270180f82c8f27c)

Distributed under the [GNU General Public License v2.0](LICENSE).
