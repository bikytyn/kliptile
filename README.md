# KlipTile

A touch display for Klipper printers that runs on a cheap 3.5" ESP32 board. It talks directly to Moonraker over Wi-Fi or USB, so your Raspberry Pi does not have to render anything.

![Screens: printing, files, live tuning, macros, Wi-Fi, keyboard](docs/screens.png)

## What it does

- Print status with the slicer thumbnail, time left, finish time and layer
- Start a file from a list with thumbnails, pause, resume, cancel
- Live tuning during a print: Z offset, speed, flow, fan
- Move and home the axes, load and unload filament, set temperatures
- Run your macros (names starting with `_` stay hidden)
- Emergency stop: press and hold the red icon
- Setup on the display itself: Wi-Fi and password, up to three printers, API key
- Klipper over the USB cable instead of Wi-Fi
- Firmware updates from a browser
- Auto brightness, screen sleep, 180° rotation, a status LED, optional sound
- English and Czech

## Hardware

You need the **ESP32-3248S035C**: 3.5", 480×320, ESP32-WROOM-32, **capacitive** touch. It is often sold as a "3.5 inch CYD". The version with the letter R at the end has resistive touch and will not work, and neither will the 2.8" boards.

The board I use has a micro USB connector. Sound needs an 8 Ω speaker on the SPEAK connector and is off by default. I have not tested it with a real speaker yet.

## Install

1. Install [PlatformIO](https://platformio.org/install/cli) and clone this repository.
2. Connect the board over USB and run:

   ```sh
   cd firmware
   pio run -t upload
   ```

   If more than one serial port is connected, add `--upload-port COM5` (or `/dev/ttyUSB0`).
3. On the display, choose your Wi-Fi and type the password.
4. Enter the address of the machine running Moonraker, for example `192.168.1.50`. The port is 7125 unless you add another one, like `192.168.1.50:7126`.

If the display cannot reach the printer, check that its network is listed under `trusted_clients` in `moonraker.conf`, or enter an API key in the printer settings.

### Thumbnails

In PrusaSlicer, set *Printer Settings → General → G-code thumbnails* to `48x48/PNG, 300x300/PNG`. The display reads PNG images up to 300 px wide.

### Updating

Build the new version with `pio run`. On the display, open *Settings → System → Firmware update*, go to the address it shows and choose `firmware/.pio/build/cyd35/firmware.bin`. The page works only while that screen is open, and never during a print. If an upload fails, the display keeps its old firmware.

## Klipper over USB

This is useful when Wi-Fi near the printer is poor. Plug the display into the machine that runs Moonraker and start the bridge there:

```sh
pip install pyserial
python3 firmware/tools/usb_bridge.py --port /dev/ttyUSB1
```

Then turn on *Settings → System → Klipper over USB*. The display restarts with Wi-Fi off. Check the port carefully, because your printer's main board may also appear as `/dev/ttyUSB*`. The names in `/dev/serial/by-path/` do not change after a restart.

**If your printer board also uses a CH340** (common on Creality boards), both devices share the name in `/dev/serial/by-id/`, and Klipper may open the display instead of the printer. This happens even when the USB cable only powers the display. Set `serial:` under `[mcu]` in `printer.cfg` to the printer's name from `/dev/serial/by-path/` and leave both cables in the same USB ports.

To start the bridge at boot, save this as `/etc/systemd/system/kliptile.service` with your own user, paths and port, then run `sudo systemctl enable --now kliptile`:

```ini
[Unit]
Description=KlipTile USB bridge
After=moonraker.service

[Service]
User=pi
ExecStart=/usr/bin/python3 /home/pi/kliptile/firmware/tools/usb_bridge.py --port /dev/serial/by-path/YOUR-PORT
Restart=always

[Install]
WantedBy=multi-user.target
```

## Case

![Case with the two interchangeable fronts](docs/case.png)

[`case/`](case/) holds a printable case with a tilting hinge for the top frame of an Ender-3 V2. **It is a prototype**: the fit has not been confirmed yet. See [case/README.md](case/README.md) before you print it.

### Exploded view

![Exploded view of the case with numbered parts, screws and assembly steps](docs/exploded.png)

## Good to know

- The display has as much control over the printer as Moonraker gives it. Use it only on a network you trust. The Wi-Fi password is stored on the board unencrypted.
- The emergency stop is a network command. It does not replace a power switch.
- The preheat buttons are fixed at 220/60 °C for PLA and 240/70 °C for PETG. You can change them in `firmware/src/net.cpp` and `firmware/src/ui.cpp`.
- Tested with one Ender-3 V2 and Klipper v0.13. Reports from other printers are welcome.

## Development

`sim/` draws the interface on a computer and saves a picture of every screen, so you can work on it without the board. Run `sh sim/run.sh en`; the script lists what it needs. `firmware/tools/dev.py` takes screenshots from the real display and sends touches over USB. Those touches are real and control the printer.

Code comments are mostly in Czech.

## Credits

Made by [bikytyn](https://github.com/bikytyn) and Claude (Anthropic). Built on [LVGL](https://lvgl.io), [LovyanGFX](https://github.com/lovyan03/LovyanGFX) and [ArduinoJson](https://arduinojson.org). The text font is [Inter](https://rsms.me/inter/) (SIL OFL 1.1) and the icons are [Material Design Icons](https://pictogrammers.com/library/mdi/) (Apache 2.0). Their license texts are in [`licenses/`](licenses/).

## License

[MIT](LICENSE). The fonts and icons keep their own licenses, see [`licenses/`](licenses/).

---

**Česky:** KlipTile je dotykový displej ke Klipperu na levné 3,5" desce ESP32-3248S035C (kapacitní verze). Wi-Fi, heslo i adresu tiskárny zadáš přímo na displeji. Češtinu zapneš na úvodní obrazovce nebo v *Settings → System → Language*.
