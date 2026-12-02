# Unreleased

## New

- Capture analog and logic channels from a Hantek DSO-3062L oscilloscope.
- Capture up to 16 logic channels from an ALIENTEK ATK-DL16 logic analyzer.
- Decode 100BASE-FX Ethernet traffic: NRZI, 4B5B, Ethernet, ARP, IPv4 and UDP.
- One PulseView for Windows x86_64, Linux x86_64 and Raspberry Pi 4/5.
- Install on Raspberry Pi OS with a Debian package, or run the AppImage without installing.

## Improved

## Fixed

- PulseView no longer freezes when a math signal, conversion or decoder restarts quickly.
- Math expressions that read two different signals with sample() now get both signals.
- A serial connection string with an option missing its value is rejected instead of crashing.
- Running out of memory during a long capture no longer corrupts memory.
