# Vermillion EQ

A free colour EQ for Mac with a warm preamp, for vocals, drums and mixes. VST3, Audio Unit and standalone app.

![The Vermillion EQ window](docs/window.png)

## Install

1. Open **Vermillion EQ Installer.pkg**.
2. macOS will block it, because this free project has no paid Apple Developer certificate and is not checked (notarized) by Apple. Open **System Settings > Privacy & Security**, scroll down, and click **Open Anyway** next to the installer's name.
3. Follow the steps, then restart your music app and rescan plugins.

You need macOS 13 or later, on an Apple silicon or Intel Mac. Nothing goes online: no account, activation or tracking.

To remove it, run **Uninstall Vermillion EQ.command**. Presets you saved yourself are kept.

## Controls

| Control | What it does |
|---|---|
| Input | How hard you push the preamp. |
| Drive | How much warmth and harmonics the preamp adds. |
| Colour | How much the preamp lifts the highs: about 2 dB in the middle, 3 dB at most. |
| Low, Low mid, High mid, High | Boost or cut up to 12 dB. Click a name to switch that band off. |
| Hertz, Span | Where each band works. High mid covers a wide, medium or tight area. |
| Width | How wide each band is, in octaves. |
| Match | Listens to about five seconds of sound, then sets the four bands to a balanced starting point. Undo brings your settings back. |
| Focus x2 | Makes the gain knobs twice as fine, up to 6 dB. It never changes the sound by itself. |
| Low cut, High cut, Slope | Removes rumble or the very top. |
| Process | Works on everything, only the middle, or only the sides. |
| Listen | Hear everything, the middle, the sides, or only what the plugin changes. |
| Oversampling | Keeps the preamp clean of digital side tones. 2x is fine for most work. |

Double-click a knob to type a value, hold Shift for fine moves, Alt-click to reset. You can also drag the dots on the graph.

## Build it yourself

`cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`, then `Installer/build-pkg.sh build dist` on a Mac.

## Licence

AGPLv3, see `LICENSE`. Built with [JUCE](https://juce.com). Tenor Sans and Barlow fonts under the Open Font License, in `Assets`.
Original code and artwork. Not connected to or endorsed by Acustica Audio.
