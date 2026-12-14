# Bill of Materials

This build needs **two** WS2812B 8x8 matrices (one per eye) plus an 8-pixel mouth strip — 136 addressable pixels total. See [WIRING.md](WIRING.md) for the power-budget table before sizing the supply and wiring.

## Core electronics

| Item | Quantity | Notes |
| --- | ---: | --- |
| ESP32 DevKit (CH9102X USB bridge) | 1 | Target board |
| WS2812B 8x8, 64-pixel matrix | 2 | One per eye; row-major wiring assumed |
| WS2812B mouth strip/panel | 8 pixels | Confirm exact strip is eight addressable LEDs |
| Tactile mode button | 1 | GPIO 14 to ground |
| KY-037 microphone module | 1 | AO to GPIO 34 for amplitude; DO/GPIO 27 optional fallback. Power from 3.3 V |
| MPU-6500 6-axis IMU | 1 | I2C on GPIO 21/22, address `0x68` (or `0x69` with address jumper), `WHO_AM_I` `0x70` |
| IR receiver module, 38 kHz NEC | 1 | Optional; signal to GPIO 26, 3.3 V power |
| 1000-2200 uF electrolytic capacitor, rated 10 V or 16 V | 1 | Across LED supply near chain input |
| 100 nF ceramic capacitors | 2-3 | Decoupling: IR receiver, level shifter, and GPIO 35 battery divider |
| 10 uF capacitor | 1 | Decoupling near KY-037 sensor (with the 100 nF) |
| 330-470 ohm resistor | 1 | Series on LED data |
| 100 kOhm resistors | 2 | Battery divider to GPIO 35; 1% tolerance preferred |
| Fuse | 1 | In LED supply positive lead; TODO: finalize rating after measuring load |
| Reverse-polarity protection | 1 | Series diode or P-MOSFET on supply input |
| Battery holder, 4xAA | 1 | Use NiMH cells with a suitable regulator |
| On/off switch | 1 | Rate for the supply current |
| Hook-up and jumper wires | As needed | Use suitable current rating for LED power |

## Power and conversion

| Item | Quantity | Notes |
| --- | ---: | --- |
| Regulated 5 V boost/buck converter | 1 | At least 2 A; 3 A+ preferred. Worst case full-white draw is ~8 A (see [WIRING.md](WIRING.md)); the firmware's 70/255 brightness cap brings the realistic peak to ~2.3 A. Size wiring for more than the converter |
| 74AHCT125 or 74HCT245 level shifter | 1 | Translates 3.3 V ESP32 data to 5 V LED logic; see wiring notes for OE/unused-input handling |
| Rechargeable AA NiMH cells or USB supply | 4 / 1 | A USB power bank must support expected output current. Thresholds assume 4-cell NiMH |
| Micro-USB data cable | 1 | Required for first flash and serial diagnostics |

## Enclosure and wearables

| Item | Quantity | Notes |
| --- | ---: | --- |
| Mask shell, diffuser/eye mesh, foam, elastic | As needed | Keep LEDs diffused and clear of direct eye exposure |
| Optional IPEX/u.FL antenna | 1 | Only if the exact ESP32 module/DevKit supports an external antenna and antenna-path modification |

Check component voltage, pinout, polarity, and power ratings against the actual modules before assembly.
