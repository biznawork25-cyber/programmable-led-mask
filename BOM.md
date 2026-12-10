# Bill of Materials

## Quoted electronics

| Item | Quantity | Notes |
| --- | ---: | --- |
| ESP32 DevKit (CH9102X USB bridge) | 1 | Target board |
| WS2812B 8x8, 64-pixel matrix | 2 | Quote listed one; two required |
| WS2812B mouth strip/panel | 8 pixels | Confirm exact strip is eight addressable LEDs |
| Tactile mode button | 1 | GPIO 14 to ground |
| KY-037 microphone module | 1 | AO to GPIO 34 for amplitude; DO/GPIO 27 optional fallback |
| MPU-6500 6-axis IMU | 1 | I2C on GPIO 21/22 |
| 1000 uF electrolytic capacitor, >=6.3 V | 1 | Across LED supply near chain input |
| 330-470 ohm resistor | 1 | Series on LED data |
| 100 kOhm resistors | 2 | Battery divider to GPIO 35 |
| Battery holder, 4xAA | 1 | Use NiMH cells with a suitable regulator |
| On/off switch | 1 | Rate for the supply current |
| Hook-up and jumper wires | As needed | Use suitable current rating for LED power |

## Additional parts to source

| Item | Quantity | Notes |
| --- | ---: | --- |
| Regulated 5 V boost converter | 1 | At least 2 A; 3 A+ preferred after measuring load |
| 74AHCT125 or 74HCT245 level shifter | 1 | Translates 3.3 V ESP32 data to 5 V LED logic |
| Rechargeable AA NiMH cells or USB supply | 4 / 1 | A USB power bank must support expected output current |
| Micro-USB data cable | 1 | Required for first flash and serial diagnostics |
| Mask shell, diffuser/eye mesh, foam, elastic | As needed | Keep LEDs diffused and clear of direct eye exposure |
| Optional IPEX/u.FL antenna | 1 | Only if the exact ESP32 module/DevKit supports an external antenna and antenna-path modification |

Check component voltage, pinout, polarity, and power ratings against the actual modules before assembly.
