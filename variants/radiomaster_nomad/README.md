# RadioMaster Nomad

Wi-Fi companion for station KD2PBU. The Nomad is an external ExpressLRS module: one ESP32-PICO-D4 and two LR1121s. This image uses radio 1 on 916.000 MHz. It does not run ExpressLRS.

The chip stays at -17 dBm with the external PA DAC at 120 on GPIO 26. That is ExpressLRS power step 0. The only transmission the gate allows is a cleartext advert whose name is exactly `KD2PBU`. Direct messages, channel text, and any other advert are refused. Repeat is off. The advert carries no position. Nothing is sent at boot.

Put the antenna on radio 1 before the first advert. USB powers the ESP32. The LR1121s stay quiet until the module has XT30 or bay power.

## Build

Copy `platformio.local.ini.example` to `platformio.local.ini` in the repo root and set the SSID and password. That file and the generated header are gitignored. The build script writes `nomad_wifi_local.h` and prints only the lengths.

```sh
pio run -e Radiomaster_Nomad_companion_radio_wifi
```

Saved preferences override the SSID in the header. After changing the network, erase the flash or the old SSID wins:

```sh
pio run -e Radiomaster_Nomad_companion_radio_wifi -t erase
pio run -e Radiomaster_Nomad_companion_radio_wifi -t upload --upload-port /dev/cu.SLAB_USBtoUART
```

Upload through the module's USB-C port. The CP2102 shows up as `/dev/cu.SLAB_USBtoUART`. EdgeTX's firmware upload writes the transmitter, not this ESP32. Recovery is the ESP32 ROM bootloader on that same USB port.

The script also patches RadioLib's LR1121 version check in `.pio/libdeps`. This chip reports use-case `0xF3` and firmware 1.4. The low nibble is the LR1121 id.

## Connect

The companion listens on TCP port 5000. The framing is the same as USB: `>` and `<` frames with a two-byte length. Use the MeshCore app's Wi-Fi tab, or `meshcore-cli --tcp <ip> 5000`. BLE will not see this node. There is no page on port 80.

The node is station-only on 2.4 GHz Wi-Fi. mDNS is off.

After an explicit self-advert, the node sends that same advert again every 9 minutes while a TCP client is connected, and once more when the client drops. That is the station identification. Nine minutes leaves margin inside the 10-minute rule.

## Radio

| | GPIO |
| --- | --- |
| SPI SCK, MISO, MOSI | 25, 33, 32 |
| Radio 1 NSS, RST, BUSY, DIO1 | 27, 15, 36, 37 |
| Radio 2 NSS, RST, BUSY, DIO1 | 13, 21, 39, 34 |
| PA DAC | 26 |
| Fan | 2, held low (strap pin) |
| Backpack EN, BOOT | 19 held low, 23 low |
| CRSF to the GX12 bay | 4, half duplex |

Radio 2 is not a second protocol. Holding its reset low stops radio 1 from answering, so reset stays high. Do not start Wire. GPIO 21 is radio 2's reset and GPIO 22 is the RGB LED. Do not use GPIO 25 as a DAC. That pin is SPI SCK.

The signal has to sit inside 903–927 MHz, including the occupied bandwidth. The build is 916.000 MHz, 62.5 kHz, SF7, CR5.

## GX12

The Nomad sits in the external bay. CRSF is 3750000 baud, inverted once in the GPIO matrix. EdgeTX on this STM32F4 rewrites a stored 5.25M setting down to 3.75M.

The module does not send link statistics or a flight-mode string. Those sensors belong to the transmitter's internal ExpressLRS module. Once a second the bay sends one passthrough status line:

```
KD2PBU WIFI OK RSSI -- SNR --
```

`RSSI` and `SNR` fill in after a LoRa packet is heard. The node's own advert does not count. Another station has to be on the same frequency and modem settings.

The page is `edgetx/SCRIPTS/TELEMETRY/mesh.lua`. EdgeTX only lists six characters, so the file is `mesh.lua`. Copy it onto the transmitter SD card and delete a stale `mesh.luac` if one is there:

```sh
cp variants/radiomaster_nomad/edgetx/SCRIPTS/TELEMETRY/mesh.lua /Volumes/<card>/SCRIPTS/TELEMETRY/mesh.lua
```

Attach it on the model. The script entry has to sit under `u`, or EdgeTX ignores it:

```yaml
screens:
  0:
    type: SCRIPT
    u:
      script:
        file: "mesh"
```

On a GX12 the slot file `model03.yml` is shown as model 04. **TELE** opens the page. A long **RTN** leaves it. The page draws the companion home screen and parses only a status line that starts with `KD2PBU`. It does not call `getValue`, so 1RSS, RQly, and flight mode stay with the aircraft.

## Tests

```sh
pio test -e native -f test_nomad_tx_gate
```
