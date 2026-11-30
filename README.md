# Akai EIE Pro audio and MIDI driver for macOS

An experimental Core Audio plug-in for the Akai EIE Pro USB interface (`09e8:0010`) on Apple Silicon. It exposes four audio inputs and four audio outputs through Core Audio, with an optional bridge for the rear 5-pin MIDI ports. System Integrity Protection stays enabled. This is an independent project.

## Tested hardware and software

On an Apple Silicon Mac running macOS Tahoe 26.6.2, the plug-in streamed all four inputs and outputs simultaneously at 48 kHz. EXIT DAW saved a four-track recording at 48 kHz and routed a test tone to outputs 1–2 with a 512-frame buffer. The physical playback signal and sample rates other than 48 kHz are unverified.

On the same setup, CoreMIDI listed both Akai ports while a second Core Audio client received capture and playback callbacks. A USB capture error caused the transport to restart and the MIDI ports reappeared after recovery. The physical 5-pin MIDI loopback test is pending.

## Build and install

Install Xcode or its Command Line Tools, then run these commands from the repository root on an Apple Silicon Mac.

```sh
make -C hal_plugin sign
codesign --verify --deep --strict hal_plugin/build/AkaiEiePro.driver
```

Quit audio apps before installing. The installer backs up any previous Akai bundle under `/Library/Audio/Plug-Ins/AkaiEiePro-backups` and restarts Core Audio. It requires a macOS administrator.

```sh
sudo /bin/bash hal_plugin/install-midi.sh "$PWD/hal_plugin/build/AkaiEiePro.driver"
```

With the interface powered and connected, open Audio MIDI Setup and select **AKAI EIE Pro**. Set the format to **48 kHz**. In your DAW, select it for both input and output and start with a **512-frame** buffer.

## MIDI setup

To start MIDI when you log in, install the launch agent from your GUI account.

```sh
agent="$HOME/Library/LaunchAgents/com.akai.eie.midi-bridge.plist"
domain="gui/$(id -u)"
mkdir -p "$HOME/Library/LaunchAgents"
cp hal_plugin/com.akai.eie.midi-bridge.plist "$agent"
launchctl bootstrap "$domain" "$agent"
```

Pick **AKAI EIE Pro MIDI** as the MIDI input or output in your DAW. The bridge
keeps an audio stream open while the interface is connected so MIDI also works
with the DAW stopped. To stop it, run
`launchctl bootout "gui/$(id -u)/com.akai.eie.midi-bridge"`.

Check both directions by connecting the interface's **MIDI OUT** directly to
its **MIDI IN** with one 5-pin cable, then sending a note from a MIDI utility
while monitoring the Akai input. Disable MIDI thru during this test to avoid
feedback. The USB framing follows the [EIE Pro USB protocol
documentation](https://github.com/mmm444/eie-pro-linux#usb-protocol).

## Credits and license

Based on Ewan M.’s Core Audio prototype, with changes to the plug-in’s `Info.plist` on 29 November 2026 to declare the USB user clients used on Tahoe. The build now discovers the SDK through `xcrun`. [Upstream source at commit `6bf8ed8`](https://github.com/ewan-m/akai-eie-pro-mac/tree/6bf8ed87fc1ffbe3702199d8d270180f82c8f27c)

Distributed under the [GNU General Public License v2.0](LICENSE).
