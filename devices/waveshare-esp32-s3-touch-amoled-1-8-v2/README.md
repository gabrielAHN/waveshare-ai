# Waveshare ESP32-S3-Touch-AMOLED-1.8 V2

This is the only supported device target. It has a 368×448 AMOLED touch display, ESP32-S3,
on-board battery/power management, microphone and speaker. V1 is untested; ESP32-C6 is unsupported.
The ESP-IDF 6.0.2 project is in [`firmware/`](firmware/).

## Install

Install ESP-IDF 6.0.2 and its Python environment, then from the repository root:

```sh
cp .env.example .env
chmod 600 .env
# Add private 2.4 GHz Wi-Fi values and select providers.
NO_FLASH=1 ./dev.sh
tools/flash.sh
```

`IDF_PATH` defaults to `../esp-idf-6.0.2`. `IDF_PYTHON_ENV_PATH` may select an already provisioned
IDF Python. Build output and generated device presets stay inside this device's ignored
`firmware/build/`; tracked `sdkconfig.defaults` and `dependencies.lock` remain the source inputs.

Select a build without editing tracked configuration:

```sh
PROVIDERS=none NO_FLASH=1 ./dev.sh                   # core only
PROVIDERS=hermes NO_FLASH=1 ./dev.sh                 # Sparkles + Ask
PROVIDERS=home_assistant NO_FLASH=1 ./dev.sh         # Sensor
PROVIDERS=hermes,home_assistant NO_FLASH=1 ./dev.sh  # all tiles
```

`WAVESHARE_AI_HERMES_TILES=sparkles`, `ask`, or `sparkles,ask` narrows the Hermes tiles.
`WAVESHARE_AI_AUTO_SLEEP_MIN=0..120` controls idle battery sleep (default 2 minutes; 0 disables it).
The Kconfig value `CONFIG_WAVESHARE_AI_SLEEP_OFF_MIN` sets how long a battery sleep lasts before the
board powers off (default 10 minutes; 0 = never). Rebuild and flash after changing a device/plugin
build setting.

## Wi-Fi and flashing

Put the home network in `WAVESHARE_AI_WIFI_*` and an optional fallback hotspot in
`WAVESHARE_AI_HOTSPOT_*`. Fill both fields of a network or leave both empty. Keep `.env` mode 0600;
do not put credentials in shell arguments, logs or Git. The flash tool sends them over USB only
after a successful flash, and they are not part of the firmware image.

```sh
PORT=/dev/your-device tools/flash.sh  # select one board when several are attached
WIFI=0 tools/flash.sh                 # flash without provisioning networks
MONITOR=1 tools/flash.sh              # flash, then open the IDF monitor
export IDF_PATH="${IDF_PATH:-$PWD/../esp-idf-6.0.2}"
. "$IDF_PATH/export.sh"
python tools/set_wifi.py --env .env   # update Wi-Fi without rebuilding
python tools/set_wifi.py --forget     # logically forget saved networks
```

If USB does not enumerate, hold **PWR** for 5 seconds to turn off, hold **BOOT**, press **PWR**,
then release **BOOT** and flash. USB is only for flashing/debugging; operation uses Wi-Fi/battery.
Reflashing preserves NVS, including networks, device identity and enrollment. NVS is **unencrypted**;
forgetting is logical deletion, not a physical credential wipe.

## Controls and power

| Action | Result |
|---|---|
| Swipe sideways on Home, then tap | choose and open a tile |
| Swipe up from the bottom of the screen to its middle | back to Home: it opens in a circle that follows the finger; let go near the middle, or flick |
| Sparkles touch/sideways swipe | interact with activity; temporarily change its style (Deep, Sea) |
| Tap a choice in Settings > Sparkles | change what drives the Sparkles: Hermes sessions (default), Home Assistant (if built in), Off |
| Hold the mic (or Kotaro) on Ask, then release | listen, work and show the reply; tap during work to stop |
| Swipe sideways on Ask | the next bot: Kotaro runs off and comes back in its clothes |
| Swipe down from the top of Ask | a new chat |
| Tap a row in Settings | open that service's menu or page (Device, Sparkles, Ask, Accounts) |
| **Back**, a tap on the title (the `<`), or a sideways swipe in Settings | one level back, left or right alike; the page follows the finger |
| Press **PWR** or **BOOT** | sleep or wake |
| Hold **PWR** for 5 seconds | power off; press **PWR** to turn on |

On USB power the board always runs at full speed and never sleeps by itself. On battery it steps down
with the time since the last touch or button press, and one touch brings everything back:

| Idle on battery | Board |
|---|---|
| under 3 s | full frame rate, 50 % brightness, Wi-Fi dozes between beacons |
| 3 s | 15 fps |
| 25 s | 15 % brightness, 8 fps |
| 2 min | sleep: panel, touch and Wi-Fi off, CPU in light sleep; **PWR** or **BOOT** wakes it |
| 10 min asleep, or asleep with 5 % or less | power off; only **PWR** starts it (a normal boot) |

Battery auto-sleep does not interrupt Ask recording/work.

### Low power

At 10 % or less on battery the board switches to low power and shows a small battery icon with the
percentage at the top right of every page (not over a sign-in QR code). It stays on until the battery has been charged: plugging in
USB turns the icon into a charging one, and low power ends only once the battery is back at 20 %, so
unplugging at 12 % is still low power. The board remembers it across a restart. While
it is on and the board is on battery:

| Idle | Board |
|---|---|
| under 3 s | 30 % brightness, 30 fps (a touch is still answered at once) |
| 3 s to 10 s | 30 % brightness, 10 fps |
| after 10 s | 8 % brightness, 5 fps |
| 1 min | sleep (instead of 2 min) |

An Ask turn keeps working. On USB nothing is slowed down. The off-when-asleep-and-nearly-empty rule above
is unchanged, and the Battery page uses the same 10 % for its red colour.

### Settings

Settings opens on a short menu with one row per service, each with an icon, a name and a short line on its state:
**Device** (a menu: Wi-Fi, Display, Sound, Battery), **Sparkles** (what drives them: Hermes sessions, Home Assistant or
Off), **Ask** (a menu with one row per bot: Show on Ask, Thinking, Model) and **Accounts** (a menu with Hermes and Home
Assistant; straight to the one account page when the sign-in is shared or only one provider is built). A service with a
single page opens it directly, so no menu has more than four rows and nothing scrolls. Rows appear only when they apply.
Below the top menu, a tap on the title strip (a `<` stands before the title) and a sideways swipe, left or right, each
go back one level, and so does **Back** on a page (the menus have none); the page follows the finger and the menu it
came from slides in beside it.
Display lets you tap Theme (Light or Dark) and Accent to change them; Sign out is a red button that still
asks before it signs out. A board that never had Wi-Fi opens straight on the Wi-Fi page, which explains
how Wi-Fi is set up. Plugin account/enrollment controls are documented in the
[Hermes](../../plugins/hermes/README.md) and [Home Assistant](../../plugins/home_assistant/README.md)
installation guides.
