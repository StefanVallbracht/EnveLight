# EnveLight

EnveLight is an open-source DMX lighting controller. It runs as a VST3 plugin
inside a DAW or as a standalone app on its own.

In VST3 mode it exposes a full 512-channel DMX universe as host parameters, so
levels can be driven from automation, MIDI mappings, controller surfaces or the
plugin GUI. In standalone mode the same 512 channels are controlled directly in
the app. In both cases the universe is sent over FTDI to an interface that speaks
the ENTTEC DMX USB Pro widget protocol – the original Pro/Pro Mk2 and compatible
clones such as DMXKing or Eurolite. EnveLight does not process audio; the DAW or
the standalone app is the lighting desk.

EnveLight is an independent GPLv3 fork of [Garage Lights](https://github.com/spensbot/Garage-Lights)
by Saling To Mars, maintained by **airman**. It keeps the original GPLv3 licensing
and attribution and expands the original “512 DMX channels as parameters” idea
into a complete lighting workflow for live use and to get an overview of the
fixture statuses.

![EnveLight GUI Groups](Resources/EnveLight-screenshot.png)

![EnveLight GUI Channels](Resources/EnveLight-screenshot-Channels.png)

## Download

**[Download the latest Windows release](https://github.com/StefanVallbracht/EnveLight/releases/latest)**

The ZIP contains the ready-to-use **VST3 plugin** and **Standalone app**
(`EnveLight.vst3`, `EnveLight.exe`, plus `ftd2xx64.dll`) and a demo patch
(`envelight-demo-patch.json`). No building required.
Copy the VST3 bundle into your DAW's VST3 folder, or run the standalone exe directly.
To load the demo patch, use **Patches → Import patch settings...** (the file is
also available in the repository at
[Resources/envelight-demo-patch.json](Resources/envelight-demo-patch.json)).

[![Latest release](https://img.shields.io/github/v/release/StefanVallbracht/EnveLight?label=Download)](https://github.com/StefanVallbracht/EnveLight/releases/latest)

## Features

- **Fixture groups:** Channels can be organized into fixture/area groups with coloured headers, reorderable layout, per-group Solo/Mute, and a live mixed group background.
- **Clear interface:** Dark red UI, resizable/scrollable window, clean patch workflow, clear brightness bars with level guides, and “Hide unpatched” for large setups.
- **Readable DAW parameters:** Patch names are carried into the host as readable parameter names (e.g. `Front: Key light`, `Front: Solo`, `Front: Mute`), making automation and MIDI/controller mapping easy to find in Ableton Live and other DAWs.
- **Flexible patch editing:** Range-based patching (`12-19`, `12,14,20-22`), fixture/group pickers, colour editor, per-group master dimmer, import/export, and safe delete-all.
- **Reliable day-to-day use:** DMX output over FTDI using the ENTTEC DMX USB Pro widget protocol, auto-connect when a compatible interface is found (with a picker and remembered choice when several FTDI devices are attached), auto-reconnect after USB loss, blackout only when connected, and patch data saved with the DAW project.

## Compatibility

- Windows 10/11 x64
- VST3 + Standalone (CMake/JUCE 9 build)
- FTDI-based interfaces that speak the **ENTTEC DMX USB Pro widget protocol** (original Pro/Pro Mk2 and compatible clones such as DMXKing or Eurolite). The **ENTTEC Open DMX USB is not supported**. EnveLight uses one interface per instance.

> Distributed under the GNU GPLv3: https://www.gnu.org/licenses/gpl-3.0.en.html#header

## Build from source

This fork keeps the original GPLv3 licensing and upstream attribution, but builds
with JUCE 9 and CMake instead of the old Projucer project.

Requirements:

- Windows 10/11 x64
- Visual Studio 2022 or 2026 with the **Desktop development with C++** workload
- CMake 3.22 or newer (the repository presets currently target Visual Studio 2026).
  Use the CMake put on `PATH` by `scripts/env.ps1` (4.5.1); the CMake 4.3 bundled
  with Visual Studio 2026 rejects JUCE 9.0.6's `ExactVersion` value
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
- `build/windows-x64-release/EnveLight_artefacts/Release/envelight-demo-patch.json`
- `ftd2xx64.dll` next to both binaries

Only VST3 and Standalone are built. VST2/AAX are intentionally not part of this
CMake configuration. If you use Visual Studio 2022, change the preset generator
to `Visual Studio 17 2022`.

## Interface

The editor window is freely resizable (default `960 x 750`, minimum `760 x 560`)
and scrolls in both directions. The title and footer use the embedded
`Resources/airman.ttf` font, so it does not need to be installed on the system.
The dark red theme uses a black connection console, a rounded canvas and the
full-saturation 14-colour patch palette.

Not everything in the **EnveLight 2** title is revealed at first glance.

The toolbar stacks the double-height **Blackout** next to **Patch** and
**Hide unpatched**, shows the connection status in the black console and keeps
the **Patches** menu on the right. A single **Connect** button both connects
and disconnects the DMX interface; it turns green and reads **Connected** while
the device is open. EnveLight connects automatically on startup as soon as a
single compatible interface is found, and keeps polling until one is plugged in.
If several FTDI devices are attached (including non-DMX USB-serial adapters), a
popup asks which interface to use; EnveLight remembers that choice by serial
number and reconnects to it automatically on later starts and after USB loss.
If the remembered interface is missing while other FTDI devices are present,
EnveLight waits for it; clicking **Connect** opens the selection popup again.
If the interface is unplugged it is released after a few failed frames and
reconnects automatically once the device is back. A manual disconnect stays
disconnected until **Connect** is clicked again; with several devices attached,
that next **Connect** opens the selection popup again. Blackout is only
available while connected and is released on disconnect.

- Fixture groups flow first on the canvas and use the same responsive column
  count as the free-channel grid, so wide groups can span a full row. Ungrouped
  channels follow in channel-number order. Boxes never overlap.
- The **Group** field of the patch editor creates fixture groups automatically.
  Each group becomes a box with a coloured header (name, `S`/`M` buttons).
- Drag a group by its header to reorder it: the other groups move back and the
  order is saved with the project. Right-click or double-click the header to
  open the group colour dialog. Groups cannot be collapsed.
- In **Live colour mix** mode (the default) the group body is black and follows
  the current channel levels; the header always keeps the group colour. In
  manual mode the whole box uses the group colour. Empty groups are removed
  automatically when the patch is loaded or applied.
- Every channel strip has `S` (solo) and `M` (mute) buttons. Group headers have
  the same pair. Group solo/mute are host-automatable parameters; channel solo/
  mute are UI state stored in the plugin state (they are deliberately not
  exported to patch JSON).
- Effective state is `solo = channel solo || group solo` and
  `mute = channel mute || group mute`. If any effective solo is active, only
  soloed channels receive output. Mute always wins over solo.
- The **Hide unpatched** toggle hides every channel without any patch details
  (label, fixture, group, colour or notes), so grouped channels stay visible.
- The **Patches** button on the right opens a menu to import/export the whole
  patch or delete all patch settings (including channel levels) after confirmation.

Click a channel label (or the **Patch** button) to edit the metadata for a DMX
channel:

- channel label (placeholder `e.g. Color, Fog`)
- fixture name, either typed or picked from the fixtures already used in the patch
- fixture group, either typed or picked from the existing groups
- title colour, shared by the title and the brightness bar (palette quick pick
  plus a full colour dialog)
- **Master dimmer** for one channel per group: it is excluded from the live
  colour mix and scales the group background brightness instead (only editable
  for a single-channel selection)
- **Exclude from live background mix** for effect channels such as strobes: the
  channel still drives DMX and its own brightness bar, but no longer tints or
  dims the group background (works for single channels and ranges; cannot be
  combined with `Master dimmer`)
- free-form notes

The patch dialog has **Clear** (empty the fields but keep the dialog open),
**Cancel** (discard) and **Apply** (store and close). The Channels field accepts
`12`, `12-19` or `12,14,20-22`; when several channels get a label it is numbered
automatically (`Front 1`, `Front 2`, ...). The `<` and `>` arrows in
the top-right corner step to the previous or next channel and apply the current
fields first; with **Hide unpatched** active they skip channels without patch
details. The palette sits directly next to the colour button, and a chosen colour
is applied immediately and verbatim, without a contrast fallback. A custom
colour that is not part of the palette shows as **None** in the dropdown while
keeping its stored value in the colour button.

The brightness bar is black at value 0 and blends towards the full channel
colour at 255. The mouse wheel and touchpad do not change DMX levels.

The colour dialog provides a colour field, a hex field (6 digits) and RGB
inputs. Existing 8-digit values still load, but the editor writes RGB only.
Group text automatically switches between light and dark for the chosen
background.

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
      "colour": "FF0000",
      "master": true,
      "notes": ""
    },
    {
      "channel": 2,
      "label": "Strobe",
      "fixture": "Strobe",
      "group": "Front",
      "colour": "FFFFFF",
      "ignoreForLiveBackground": true,
      "notes": ""
    }
  ],
  "groups": [
    {
      "name": "Front",
      "order": 0,
      "backgroundColour": "351010",
      "liveBackground": true
    }
  ]
}
```

The format marker is `envelight-patch`; files with the old
`garage-lights-patch` marker are rejected. Solo/mute state is never written to
JSON. The optional `master` flag marks one channel per group as the brightness
master for the live background mix. The optional `ignoreForLiveBackground` flag
leaves a channel out of that preview entirely; its DMX level is still sent
normally. Old patches without the flag load with the exclusion off.

## Host parameters and Ableton Live

The plugin exposes 576 host parameters: the legacy channel levels `1`..`512`
plus `g<1..32>s` and `g<1..32>m` for group solo/mute. Their host-visible names
follow the patch labels, so Ableton Live and other DAWs show readable channel
names such as `Front: Key light`.

Ableton Live flattens VST3 parameter groups, so EnveLight expresses the fixture
groups as a text prefix instead: `<group>: <channel label>`. Group solo/mute
follow the same scheme.

| Patch state | Host-visible name |
| --- | --- |
| Group `Front`, label `Key light` | `Front: Key light` |
| Group `Front`, no label (channel 12) | `Front: Channel 12` |
| No group, label `Fog` | `Fog` |
| No group, no label (channel 200) | `Channel 200` |
| Group solo for `Front` | `Front: Solo` |
| Group mute for `Front` | `Front: Mute` |

The parameter IDs stay `1`..`512` and `g<slot>s`/`g<slot>m`, so existing
automation and saved projects keep working when labels or groups change; only
the visible names update.

Two host limits are worth knowing:

- Ableton Live's **Configure** view only lists the first 128 parameters. The
  rest are still automatable and visible in other parameter views.
- Some hosts refresh parameter names only when the plugin or the Live set is
  reloaded. Rename channels while no important automation is being recorded,
  then reload the set if the old names linger.


## Tests

`PatchData`, the DMX solo/mute mixer and the connection/group-slot policies
have small console test suites for JSON, ValueTree, mix-rule and state-mapping
regressions. Tests are opt-in so a normal plugin build stays fast:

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
- **`Bad COMPATIBILITY value used for WRITE_BASIC_CONFIG_VERSION_FILE(): "ExactVersion"`**
  Visual Studio's bundled CMake 4.3 rejects the `ExactVersion` value used by
  JUCE 9.0.6 during configure. Source `scripts/env.ps1` so the portable CMake
  from `_tools` is used, or put another compatible CMake version first on `PATH`.
- **CMake keeps using an old compiler or SDK**
  Delete the corresponding `build/windows-x64-*` directory and configure again.
  Do not mix CMake generators in one build directory.
- **`ftd2xx64.dll` is missing at runtime**
  The build copies it next to the Standalone executable and into the VST3
  bundle. If you move a binary manually, copy `ftd2xx64.dll` with it, or install
  the FTDI D2XX driver system-wide.
- **No DMX interface is found**
  EnveLight talks to FTDI-based devices that speak the ENTTEC DMX USB Pro widget
  protocol (original Pro/Pro Mk2 and compatible clones). The Open DMX USB is not
  supported.
  Install the FTDI D2XX driver, close other DMX software that may hold the port,
  and click **Connect** to check the interface list. If several FTDI devices are
  found, make sure the DMX interface is selected in the popup.
- **Several FTDI devices are listed**
  The selection popup lists every device reported by the FTDI driver, including
  USB-serial adapters that are not DMX interfaces. Pick the interface that speaks
  the ENTTEC DMX USB Pro protocol; EnveLight remembers it and connects to it
  automatically.
- **Patch labels are not restored**
  The patch is part of the plugin state. Make sure the host actually saves and
  reloads plugin state, and not only the DAW project's automation.
- **Title/footer font looks different**
  The title and footer always use the embedded `Resources/airman.ttf`, which is
  compiled into the binary. Other UI text uses JUCE's default sans-serif font.

## Development note

Parts of this fork's development were carried out with AI assistance.
The code was built and tested locally; the maintainer is responsible for releases.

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

