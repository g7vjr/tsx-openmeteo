# Open-Meteo virtual weather station for TheSkyX

This plugin gives TheSkyX Professional a weather station that reads the [Open-Meteo](https://open-meteo.com/) forecast for the observatory site you have already set in TheSky. I wrote it so a session can have air temperature, humidity, dew point, station pressure and wind without a weather instrument attached to the computer. TheSky already knows the latitude, longitude and elevation, and the plugin sends those to Open-Meteo when you connect.

The values it places on TheSky's weather page are the forecast air temperature at 2 m, in degrees Celsius, the relative humidity, the dew point, the station pressure in hectopascals (hPa), and the wind speed at 10 m, in metres per second. Station pressure is the pressure at the site, which is the figure TheSky's pointing calculations expect, and a sea-level pressure would be the wrong input. The air temperature is the forecast at 2 m, so it is separate from a temperature probe on a focuser, and the plugin does not move a focuser.

Open-Meteo also returns a cloud-cover percentage, and the plugin shows that percentage in its own settings window. Sky temperature, rain, wetness, and the cloud, wind, rain and daylight condition flags are left unset, so TheSky treats those sensors as absent. I left them unset because TheSky can open or close a roof from those flags, and a forecast can be wrong at the telescope. This station should therefore not be the only input that decides whether a roof closes. The forecast is from Open-Meteo.com and is used under the [Creative Commons Attribution 4.0](https://creativecommons.org/licenses/by/4.0/) licence. Open-Meteo offers that API free of charge for non-commercial use. While the station is connected it fetches a new forecast about once every 10 minutes, and it drops a sample that is more than three hours old, so a long outage does not keep looking like the current weather.

You need TheSkyX Professional build 13488 or later, because that is the build in which Software Bisque published the weather-station driver interface. Builds of version 10.5.0 that are current meet that requirement.

The folders `macos` and `windows` contain copies I have already built. The source and the build scripts are here as well. Software Bisque's X2 examples are not included, because they belong to Bisque's developer package. You need that download only if you are going to compile the plugin yourself.

## Installing a ready-made copy

Quit TheSky before you copy the files. It reads the plugin list when it starts, so a copy made while it is running stays invisible until the next launch.

On a Mac, use the folder `macos`. That plugin is built for Apple silicon. TheSky writes its install path to `~/Library/Application Support/Software Bisque/TheSkyX Professional Edition/TheSkyXInstallPath.txt` the first time it runs, and the path in that file is the application's Contents folder. Copy `libOpenMeteo.dylib` and `OpenMeteo.ui` into `PlugIns/WeatherStationPlugIns` under that Contents folder, and copy `weatherstationlist OpenMeteo.txt` into `Resources/Common/Miscellaneous Files`. Create `WeatherStationPlugIns` if the folder is not already there. `OpenMeteo.ui` has to stay in the same folder as the plugin, because that is the settings window. Start TheSky, and in Telescope Setup choose the weather station **Open-Meteo / Virtual Station**.

On Windows, use the folder `windows`. That plugin is the 64-bit build, `libOpenMeteo64.dll`, and I use it with TheSky 64-bit. The window title ends with `(64 bit)`. The shortcut named TheSkyX starts the 32-bit program, which keeps a separate device list, so this station shows up when you open TheSky 64-bit. The usual install folder is `C:\Program Files (x86)\Software Bisque\TheSkyX Professional Edition`. If `TheSky64.exe` is inside a `TheSky64` subfolder, the `Resources` folder is still in the parent. Copying into Program Files needs an elevated command prompt, or a File Explorer window you have opened as administrator. Copy `libOpenMeteo64.dll` and `OpenMeteo.ui` into `Resources\Common\PlugIns64\WeatherStationPlugIns`, and copy `weatherstationlist64 OpenMeteo.txt` into `Resources\Common\Miscellaneous Files`, beside TheSky's own `weatherstationlist.txt`. Keep `OpenMeteo.ui` next to the DLL. Start TheSky 64-bit, and choose **Open-Meteo / Virtual Station** in Telescope Setup.

## Building on macOS

The plugin is compiled against header files that Software Bisque ships in the X2 Examples download. Create a free account at [bisque.com](https://www.bisque.com/), sign in, and download **X2 Examples** from Other Downloads. Unzip the archive somewhere you can find it again.

The build script copies the plugin sources into a folder called `weatherplugins/OpenMeteo` inside that unzipped tree, and it compiles from there. Bisque's headers refer to one another with a relative path that only resolves when the sources really are inside that tree. They then refer to the same headers a second time, along a path that lands in a folder next to the examples rather than inside them. The script therefore also creates a link called `licensedinterfaces` beside the examples folder, pointing back at the headers you downloaded. You can leave that link where it is.

From this directory, pass the script the path to the unzipped examples. For example, if you unzipped them into your Downloads folder:

```bash
scripts/build-macos.sh ~/Downloads/X2-Examples
```

When the script finishes it writes `libOpenMeteo.dylib` in this directory. The binary matches the Mac you compiled it on, so an Apple silicon Mac produces an Apple silicon plugin and an Intel Mac produces an Intel plugin. The script will stop at the start if it cannot find `weatherstationdatainterface.h` in the examples, which usually means the path points at the wrong folder or the archive was not fully unzipped.

If you only want to check the forecast parser and the cache, you can skip the X2 download. From this directory, run `make test`. That builds a small program and runs it against a saved Open-Meteo response.

Quit TheSky, then install the build you have just made:

```bash
scripts/install-macos.sh
```

TheSky has to have been launched at least once on that Mac, because the first launch writes `TheSkyXInstallPath.txt`, and the install script reads that file to find the application. The script copies `libOpenMeteo.dylib` and `OpenMeteo.ui` into `WeatherStationPlugIns`, and it copies `weatherstationlist OpenMeteo.txt` into `Resources/Common/Miscellaneous Files`. Start TheSky again after the copy.

## Building on Windows

On the Windows 11 PC, install Visual Studio 2022 or Visual Studio 2026, and include the workload named **Desktop development with C++**. That workload supplies the Microsoft C++ compiler, MSBuild, and a Windows SDK. TheSkyX Professional on Windows is built with that compiler, and it calls into a plugin using Microsoft's C++ calling convention, so the plugin has to be built with Visual Studio as well. A DLL produced by MinGW or Clang will typically fail to load. Download and unzip X2 Examples in the same way as on the Mac.

From this directory, in a command prompt, pass the script the path to the unzipped examples:

```bat
scripts\build-windows.cmd C:\path\to\X2-Examples
```

The script builds `libOpenMeteo64.dll` and copies it into this directory. The `64` is Bisque's convention for a 64-bit Windows plugin, and TheSky looks for that name. The C runtime is linked into the DLL, so you do not need to install a separate Visual C++ redistributable before TheSky can load it. If the script says Visual Studio was not found, the C++ workload is missing from the installation, even when the Visual Studio editor itself is present. The same layout point applies as on the Mac: the script copies the sources into the examples tree and links `licensedinterfaces` beside that tree, because that is where Bisque's headers expect to find one another.

Quit TheSky, then install the build. TheSky writes `TheSkyXInstallPath.txt` under Documents, in `Software Bisque\TheSkyX Professional Edition\` (or Serious Astronomer Edition). On Windows 11 that Documents folder is often the OneDrive copy, and an elevated command prompt sometimes cannot see OneDrive at all. When the path file is missing from the folders the script can read, it uses the install location in the registry, and then the usual folder `C:\Program Files (x86)\Software Bisque\TheSkyX Professional Edition`.

```bat
scripts\install-windows.cmd
```

If TheSky is installed under Program Files, run that command from an elevated command prompt, because an ordinary user cannot write into that folder. The script copies `libOpenMeteo64.dll` and `OpenMeteo.ui` into `Resources\Common\PlugIns64\WeatherStationPlugIns`, and it copies `weatherstationlist64 OpenMeteo.txt` into `Resources\Common\Miscellaneous Files`. It will refuse to copy if that Miscellaneous Files folder does not already contain TheSky's own `weatherstationlist.txt`, because that means the path it found is a different tree from the one you launched. Start TheSky 64-bit after the copy. In Telescope Setup the station is still listed as **Open-Meteo / Virtual Station**.

## Using the station

Set the observatory under **Input > Location**, and include the elevation in metres. The plugin reads the latitude, longitude and elevation from TheSky and sends the elevation with the forecast request, so the returned pressure matches the site rather than the height of the surrounding forecast grid.

Open **Telescope Setup**, which is the imaging-system tree, and choose the weather station **Open-Meteo / Virtual Station**. When you connect, the plugin requests a forecast. The connection fails if TheSky has no usable site, or if Open-Meteo cannot be reached, and the reason is written to TheSky's plugin log. After it connects, open the plugin's settings. You should see the air temperature, humidity, dew point, station pressure and wind, together with the site that was queried.

West longitudes are negative. That matches TheSky's convention that the time zone is about the longitude divided by 15, and it matches the convention Open-Meteo uses. If the place name in the settings window is mirrored across the Greenwich meridian, tick **Flip longitude sign**, press **Refresh**, and check the place name before you press **OK**.

On the weather page, the cloud, wind, rain and daylight lines stay on "not equipped", which is the result of leaving those flags unset. Wind speed is still shown as a number, because that number is the forecast wind, while the red wind line is a separate calm or windy judgement that this plugin does not make. If **Weather Station Status** stays on **No Go**, open **Weather Station Setup** and turn off the checks for the sensors this station does not have. You can keep a numeric limit, such as a maximum wind speed, if you want TheSky to apply one.

The plugin does not write the focuser temperature. If a temperature-compensated focus run should follow this air temperature, choose the weather station as the focuser's temperature source in TheSky, and confirm that the control is live in your build. The 2018 manual still described that choice as an add-on that had not been released.
