# QuickRadio

**Vehicle radio shortcuts for story mode · Windows x64 · by legal7k**

**No Rockstar Games files are distributed in this repository or release.** No game executable, game data, recordings, artwork, station logos or fonts are included. This is an independent mod. It is not affiliated with or endorsed by Rockstar Games.

[Português](README.pt-BR.md) · [Download the latest release](https://github.com/legal7k/QuickRadio/releases/latest)

Switch stations without opening the radio selector. A six-second HUD shows the station, track and artist when available. Each switch restarts the timer. Driving, braking and camera movement stay under game control.

| D-pad | HUD closed | HUD open |
| --- | --- | --- |
| Right tap | Next station | Next station |
| Left tap | Previous after the double-tap window | Previous immediately |
| Left twice | Leave radio power to the game | Request two steps back and restore power if the game turned it off |
| Hold left | Original selector | Original selector |
| Down | Vehicle information | Dismiss QuickRadio for vehicle information |

### Install

1. Use an existing compatible installation with ViceHook and VISE 1.2.0, Luau and HUD enabled. Target game build 1.0.2.1 only. This experimental plugin accesses game memory and may crash on an incompatible build. Use offline, save first and back up existing mod files.
2. Close the game and launcher. Download the **QuickRadio-v0.9.2-win64.zip** release asset and compare its SHA-256 with the release notes. The source archive does not contain the compiled plugin.
3. Copy the contents of **plugins** and **scripts** to the corresponding folders in the launcher directory. Preserve any existing QuickRadio.ini if you have customized it.
4. Enter a vehicle with a working radio, switch it on and tap right. The public build defaults to text with the VISE font. Some stations have no track metadata. VISE chooses the rendering mode. For this VISE setup, forcing internal rendering with frame_gen_compat = off in the vise section of vise.ini disables frame generation. The mod never edits that setting.

In plugins/QuickRadio.ini, HoldMs defaults to 250 and DoubleMs to 350. To uninstall, close the game and remove only QuickRadio.asi, QuickRadio.ini and QuickRadio.luau from their respective folders. Restore any prior versions you backed up.

### Optional local customization

With the game closed, edit useCustomFont and useLogos in scripts/QuickRadio.luau independently. Supply your own permitted font at scripts/QuickRadioUI/Bold.ttf and your own square PNGs named with the eight uppercase hexadecimal digits of each station ID in the same directory. The ID table is in the script. Neither option is required.

### Build and review

Use Visual Studio 2022 C++ Build Tools, CMake 3.21+ and your own compatible ViceHook SDK with inc and lib/ViceHook.lib. No SDK binaries are vendored.

~~~powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DVICEHOOK_SDK="path/to/ViceHookSDK"
cmake --build build --config Release
./build/Release/Checks.exe
~~~

Copy build/Release/QuickRadio.asi into plugins for local testing. Build checks use SHA-256 fingerprints. The plugin reads local control state, changes radio requests in the running game and sends HUD events to the local Luau script. No telemetry is implemented. Avoid posting unredacted logs or crash dumps.

### Credits

QuickRadio by **legal7k**. Vehicle tuning adapted from Radio Wheel by qub3d2. VISE public interface by letilav0. See [Radio Wheel notice](LICENSE-RadioWheel.txt) and [VISE notice](LICENSE-VISE.txt). Third-party notices apply to their respective components.

## Support my work

If you enjoy QuickRadio, you can support development with any amount of **Bitcoin (BTC, on-chain)**. Thank you!

```text
bc1q8pf50995qezdpjhgcsqpgt69fhaq9w72f8xyxa
```
