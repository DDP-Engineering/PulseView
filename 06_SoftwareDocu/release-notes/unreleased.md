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
- The IPv4 decoder shows the Don't Fragment and More Fragments flags correctly.
- The UDP decoder checks odd-length datagrams and shows non-text bytes in ASCII mode as hex.
- The Ethernet decoder decodes every frame in a stream and writes valid Wireshark capture data.
- The ARP decoder ignores frames that carry no ARP packet instead of stopping with an error.
- The 1-Wire decoder no longer drops a time slot that starts right as the previous one ends.
- Decoders stacked on I2C work when I2C addresses are shown unshifted.
- The LM75 decoder shows the temperatures read back, including those below zero.
- The Modbus decoder numbers coils and registers the way device manuals do.
- Eight decoders say that they need a sample rate instead of stopping with an internal error.
- The S/PDIF decoder works on captures without a sample rate.
- Changing a paused decoder's options or capturing again no longer freezes PulseView.
- The DSO-3062L refuses a sample rate it cannot capture exactly instead of using a nearby one.
- A logic threshold that matches no preset is refused instead of moving to the nearest preset.
- The DL16 refuses thresholds above 12.7 V instead of sending the device a wrong value.
- The DL16 generates PWM with the exact frequency and duty cycle entered.
- Unplugging a DL16 during a capture stops the capture with an error.
- Serial meters that use even or odd parity get the parity they need again.
- Exporting to WAV twice, or importing raw analog data twice, no longer crashes.
- Exporting very short logic data as bits, hex or OLS no longer crashes.
- Exporting to VCD without a sample rate no longer crashes.
- A value such as 1.5k for a sample rate or limit means 1500, not 1.
- SCPI instruments keep responding after a failed channel selection.
- SCPI oscilloscopes no longer crash on an empty or malformed waveform from the instrument.
- Brymen BM85x and ES519xx meters refuse malformed readings instead of misreading them.
- DL16 captures with some channels disabled return their data.
- The DSO-3062L reads back exactly the captured record at any trigger position.
- Decoder output at the end of a capture is complete and in order.
- A decoder error on sample rate, flush or restart is reported and no longer breaks the next step.
- The CAN decoder reports frames with a wrong CRC and shows the correct CAN FD CRC value.
- The SPI decoder warns when chip select ends in the middle of a data word.
- The I2C demultiplexer no longer stops on a stop condition that follows no address.
- The JTAG and cJTAG decoders no longer add a bit when a scan pauses.
- The EJTAG decoder shows the register of the scan that just ended, not the previous one.
- The SWD decoder no longer stops at the first line reset when told to wait for one.
- The 24xx EEPROM decoder handles parts with two address bytes and sequential reads.
- The SPI flash decoder decodes ID commands of Atmel parts and status-register writes correctly.
- The SD card decoder shows R1 error flags correctly and decodes repeated block reads.
- The SD card decoder no longer stops on an application command it does not know.
- The USB request decoder reports short setup data instead of stopping with an error.
- The EDID decoder no longer freezes on a 31-byte CEA data block.
- The parallel decoder handles buses wider than 8 bits.
- Starting PulseView with the log-to-stdout option no longer crashes it.
- Captures of several frames save every frame and show each frame's trigger at the right time.
- Signal-average conversion uses the signal's real range; a typed 1 ms or 1e-3 means 1 ms, not 1 s.
- Saved analog channels keep what they measure, such as current, instead of always showing volts.
- Saving to a file that cannot be written now shows an error instead of reporting success.
- Decoder logic outputs with more than eight channels show every channel correctly.
- Exporting the decoder annotation table as CSV no longer adds a comma to the end of each line.
- Saving selected binary decoder data no longer adds one extra byte.
