# Unreleased

## New

- Capture analog and logic channels from a Hantek DSO-3062L oscilloscope.
- Capture up to 16 logic channels from an ALIENTEK ATK-DL16 logic analyzer.
- Decode 100BASE-FX Ethernet traffic: NRZI, 4B5B, Ethernet, ARP, IPv4 and UDP.
- One PulseView for Windows x86_64, Linux x86_64 and Raspberry Pi 4/5.
- Install on Raspberry Pi OS with a Debian package, or run the AppImage without installing.

## Improved

## Fixed

- PulseView no longer freezes or crashes on decoder restarts, low memory or the log-to-stdout option.
- Saving keeps every frame, each channel's real unit and the exact selection, and reports failures.
- Typed 1 ms and 1.5k values, trigger markers, math signals and signal-average conversion work right.
- Exports to WAV, VCD, bits, hex, OLS and CSV, and raw analog imports, no longer crash or add commas.
- Ethernet, ARP, IPv4 and UDP decoders decode every frame, flag and odd-length datagram correctly.
- I2C, SPI, 1-Wire, CAN, JTAG, SWD, Modbus and LM75 decoders show correct values and errors.
- EEPROM, SPI flash, SD card, EDID and USB request decoders no longer stop, freeze or misdecode.
- Decoders report a missing sample rate or an error instead of stopping, and finish their output.
- The DL16 sets exact PWM and thresholds, returns data with channels disabled and stops on unplug.
- The DSO-3062L, SCPI and serial instruments use exact rates and parity and refuse bad replies.
