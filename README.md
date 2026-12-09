# EnveLight

The repository is distributed under the GNU GPLv3 license. https://www.gnu.org/licenses/gpl-3.0.en.html#header

EnveLight is an independent fork of the open source **Garage Lights** plugin by
**Saling To Mars** (https://github.com/spensbot/Garage-Lights), maintained by
**airman**. It keeps the original GPLv3 licensing and attribution while adding
fixture groups, solo/mute and colour editing.

Welcome to the EnveLight project!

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

- `build/windows-x64-release/EnveLight_artefacts/Release/VST3/EnveLight.vst3`
- `build/windows-x64-release/EnveLight_artefacts/Release/Standalone/EnveLight.exe`
- `ftd2xx64.dll` next to both binaries

Only VST3 and Standalone are built. VST2/AAX are intentionally not part of this
CMake configuration. If you use Visual Studio 2022, change the preset generator
to `Visual Studio 17 2022`.

## Interface

The editor window is freely resizable (default `910 x 760`, minimum `760 x 560`)
and scrolls in both directions. The title and footer use the embedded
`Resources/airman.ttf` font, so it does not need to be installed on the system.

- Channels without a group flow in a responsive grid at the top of the canvas.
- The **Group** field of the patch editor creates fixture groups automatically.
  Each group becomes a movable box, and its name is shown in the box header.
- Drag a group box by its header. Right-click or double-click the header to open
  the colour dialog for the group background. Use the `-`/`+` button to collapse
  or expand it. Group position, colour and collapse state are saved with the
  project.
- Every channel strip has `S` (solo) and `M` (mute) buttons. Group headers have
  the same pair. Group solo/mute are host-automatable parameters; channel solo/
  mute are UI state stored in the plugin state (they are deliberately not
  exported to patch JSON).
- Effective state is `solo = channel solo || group solo` and
  `mute = channel mute || group mute`. If any effective solo is active, only
  soloed channels receive output. Mute always wins over solo.
- The **Hide unpatched** toggle hides every channel without a patch label.
- **Export JSON** and **Import JSON** sit next to **Patch** in the toolbar and
  exchange the whole patch.

Click a channel label (or the **Patch** button) to edit the metadata for a DMX
channel:

- channel label
- fixture name
- fixture group
- title colour (palette quick pick plus a full colour dialog)
- brightness-bar outline colour (full colour dialog)
- free-form notes

The colour dialog provides a colour field, a hex field (6 or 8 digits, alpha
allowed) and RGBA inputs. If a title colour becomes unreadable against its
background, the title falls back to the default text colour. Group text
automatically switches between light and dark for the chosen background.

Fields show placeholder text until you type. Patch data is stored in the plugin
state (the same state that contains the DMX parameters), so it is saved and
restored with the DAW project.

### Patch JSON

```json
{
  "format": "envelight-patch",
  "version": 2,
  "channels": [
    {
      "channel": 1,
      "label": "Front left",
      "fixture": "PAR 64",
      "group": "Front",
      "colour": "446CB3",
      "outlineColour": "B40A5B",
      "notes": ""
    }
  ],
  "groups": [
    {
      "name": "Front",
      "x": 240,
      "y": 120,
      "backgroundColour": "013243",
      "collapsed": false
    }
  ]
}
```

Older files written by Garage Lights use the `garage-lights-patch` marker and
remain importable. Version 1 files also have no `groups` array and no
`outlineColour`. Solo/mute state is never written to JSON.

## Host parameters and Ableton Live

The plugin exposes 576 host parameters: the legacy channel levels `1`..`512`
plus `g<1..32>s` and `g<1..32>m` for group solo/mute. Their host-visible names
follow the patch labels, so Ableton Live and other DAWs show the channel names
instead of `Channel 1`, `Channel 2`, ....

Two host limits are worth knowing:

- Ableton Live's **Configure** view only lists the first 128 parameters. The
  rest are still automatable and visible in other parameter views.
- Some hosts refresh parameter names only when the plugin or the Live set is
  reloaded. Rename channels while no important automation is being recorded,
  then reload the set if the old names linger.


## Tests

`PatchData` and the DMX solo/mute mixer have small console test suites for JSON,
ValueTree and mix-rule regressions. Tests are opt-in so a normal plugin build
stays fast:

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
  EnveLight talks to Enttec DMX USB Pro compatible devices through FTDI.
  Install the FTDI D2XX driver, close other DMX software that may hold the port,
  and connect only the interface you want to use.
- **Patch labels are not restored**
  The patch is part of the plugin state. Make sure the host actually saves and
  reloads plugin state, and not only the DAW project's automation.
- **Title/footer font looks different**
  The title and footer always use the embedded `Resources/airman.ttf`, which is
  compiled into the binary. Other UI text uses JUCE's default sans-serif font.

## Licensing note

The upstream project is distributed under GPLv3. JUCE 9 is dual-licensed under
the AGPLv3 and a commercial JUCE licence. The GPLv3 and AGPLv3 are different
licences, and combining this GPLv3 project with AGPLv3 JUCE has implications for
how the combined work may be distributed. **A commercial JUCE licence may be
required** if you distribute binaries outside the scope of the AGPLv3. This is
not legal advice; review the JUCE 9 End User Licence Agreement and the GPL/AGPL
texts, or obtain legal advice, before distributing a build.

The embedded title/footer font `Resources/airman.ttf` is
Copyright (c) 2011 Stefan Vallbracht and is used under the terms in
`Resources/airman-license.txt`.

