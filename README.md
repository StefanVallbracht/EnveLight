# Garage Lights

The repository is distributed under the GNU GPLv3 license. https://www.gnu.org/licenses/gpl-3.0.en.html#header

Welcome to the Garage Lights project!

This project aims to create an open source audio plugin that provides simple control of DMX lighting within a DAW. The plugin will provide a DMX universe (512 channels) of parameters that users can control within the DAW via automation, midi control, the plugin GUI, or any other method the DAW provides for parameter adjustment.

Created with the Juce application framework. The contents of this repository can be copied into a JUCE projucer project "Source" folder to be compiled. https://juce.com/get-juce

Currently only supports ENNTEC DMX Pro compatible USB interfaces. Several of the functions in "UsbDmxPro.h" are based on a C++ code example found on ENNTEC's site. https://www.enttec.com/us/products/controls/dmx-usb/open-dmx-usb/

Communicates with the USB device using the included FTDI driver. The included driver is for windows 64 bit. Additional drivers can be downloaded here: http://www.ftdichip.com/Drivers/D2XX.htm


I'm not opposed to adding features/fixing bugs within the code. Let me know if you have ideas/problems and I might look into it :)

I created this plugin because I searched far and wide for something with the same features.  It either doesn't exist, or I couldn't find it... Until now. 
Hope you enjoy the plugin!

![alt text](https://github.com/spensbot/Garage-Lights/blob/master/Builds/Gui_Purple.png)

## Modern CMake build (JUCE 9)

This fork keeps the original GPLv3 licensing and upstream attribution, but builds
with JUCE 9 and CMake instead of the old Projucer project.

Requirements:

- Windows 10/11 x64
- Visual Studio 2022 or 2026 with the **Desktop development with C++** workload
- CMake 3.22 or newer (the repository presets currently target Visual Studio 2026)
- The JUCE submodule in `third_party/JUCE` (JUCE 9.0.6)

From the repository root:

```powershell
git submodule update --init --recursive
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
. .\scripts\env.ps1
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
```

`Set-ExecutionPolicy -Scope Process` only affects the current PowerShell window, so
it does not change the machine-wide policy.

The release build produces:

- `build/windows-x64-release/GarageLights_artefacts/Release/VST3/Garage Lights.vst3`
- `build/windows-x64-release/GarageLights_artefacts/Release/Standalone/Garage Lights.exe`
- `ftd2xx64.dll` next to both binaries

Only VST3 and Standalone are built. VST2/AAX are intentionally not part of this
CMake configuration. If you use Visual Studio 2022, change the preset generator
to `Visual Studio 17 2022`.

## Patch editor

Click a channel label (or the **Patch** button) to edit the metadata for a DMX
channel:

- channel label
- fixture name
- fixture group
- colour swatch
- free-form notes

The **Export JSON** and **Import JSON** buttons in the patch overlay exchange
the whole patch. The JSON format is:

```json
{
  "format": "garage-lights-patch",
  "version": 1,
  "channels": [
    {
      "channel": 1,
      "label": "Front left",
      "fixture": "PAR 64",
      "group": "Front",
      "colour": "446CB3",
      "notes": ""
    }
  ]
}
```

Patch data is stored in the plugin state (the same state that contains the
512 DMX parameters), so it is saved and restored with the DAW project.

## Tests

`PatchData` has a small console test suite for the ValueTree and JSON
round-trips. Tests are opt-in so a normal plugin build stays fast:

```powershell
cmake --preset windows-x64-release-tests
cmake --build --preset windows-x64-release-tests
ctest --preset windows-x64-release-tests
```

## Troubleshooting

- **`... kann nicht geladen werden, da die Ausführung von Skripts ... deaktiviert ist`**
  PowerShell's execution policy blocks `env.ps1`. Run
  `Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass` first, or add the
  portable tools to `PATH` yourself.
- **`Could not find generator "Visual Studio 18 2026"`**
  The presets target Visual Studio 2026. With Visual Studio 2022, change both
  configure presets to `Visual Studio 17 2022`, or install the 2026 toolset.
- **CMake keeps using an old compiler or SDK**
  Delete the corresponding `build/windows-x64-*` directory and configure again.
  Do not mix CMake generators in one build directory.
- **`ftd2xx64.dll` is missing at runtime**
  The build copies it next to the Standalone executable and into the VST3
  bundle. If you move a binary manually, copy `ftd2xx64.dll` with it, or install
  the FTDI D2XX driver system-wide.
- **No DMX interface is found**
  Garage Lights talks to Enttec DMX USB Pro compatible devices through FTDI.
  Install the FTDI D2XX driver, close other DMX software that may hold the port,
  and connect only the interface you want to use.
- **Patch labels are not restored**
  The patch is part of the plugin state. Make sure the host actually saves and
  reloads plugin state, and not only the DAW project's automation.
- **Custom fonts look different**
  The UI requests `Caviar Dreams` and `Terminal`. JUCE falls back to a default
  font when they are not installed; this does not affect functionality.

## Licensing note

The upstream project is distributed under GPLv3. JUCE 9 is dual-licensed under
the AGPLv3 and a commercial JUCE licence. The GPLv3 and AGPLv3 are different
licences, and combining this GPLv3 project with AGPLv3 JUCE has implications for
how the combined work may be distributed. **A commercial JUCE licence may be
required** if you distribute binaries outside the scope of the AGPLv3. This is
not legal advice; review the JUCE 9 End User Licence Agreement and the GPL/AGPL
texts, or obtain legal advice, before distributing a build.
