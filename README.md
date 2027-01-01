JoyMegaAvr3

Sega Mega Drive joypad to MSX adapter based on AVR MCU

## Firmware 1.5 and JMFLASH 1.0.3

Both LEDs flash together 10 times while the application waits two seconds
before polling the pad. MSX outputs stay released through the following
50 ms of receiver scans. X, Y and MODE toggles become available after
about 2.5 seconds and three released samples. See the [1.5 notes and tests](docs/Firmware-1.5.md)
in Polish. Hardware validation is pending.

Version 1.4 filters X, Y and MODE to prevent accidental toggles during startup.
Loss of the six-button ID for 12 scans clears autofire. See the
[1.4 notes and tests](docs/Firmware-1.4.md) in Polish. Hardware validation is pending.

Version 1.3 shortens the pause after the initial mouse step from 120 to 60 ms
and raises the starting speed to 40 steps/s. Hold C for the same precision
mode as before. See the [1.3 notes and simulation results](docs/Firmware-1.3.md)
in Polish. Hardware validation is pending.

The [1.2 build](dist/1.2) introduced single-step mouse movement, acceleration and precision mode
on C. It replaces random jitter with a targeted SymbOS 4 workaround.
See the [1.2 notes and tests](docs/Firmware-1.2.md) in Polish. This version
has been tested in simulation and awaits hardware validation.

The [1.1 build](dist/1.1) introduced independent 12 Hz autofire on X and Y. Tap to toggle or hold
for about 250 ms or longer to fire until release. See the [1.1 notes and test
procedure](docs/Firmware-1.1.md) in Polish. This build has been tested in simulation.

The Philips NMS8245 completed a same-version update through the joystick port,
including COMMIT and RUN. See the [hardware test report](docs/NMS8245.md)
and [installation guide](docs/Firmware-1.0.md) for version 1.0 in Polish.
The [1.0 release](dist/1.0) remains available.

| Task | Files |
|---|---|
| First installation via ISP | [FACTORY.HEX](dist/1.5/ISP/FACTORY.HEX) contains the application, recovery copy and resident bootloader. Follow the fuse and backup instructions before use. |
| Update from Nextor DOS | Copy [JMFLASH.COM](dist/1.5/MSX/JMFLASH.COM), [JOYMEGA.JM3](dist/1.5/MSX/JOYMEGA.JM3) and [UPDATE.BAT](dist/1.5/MSX/UPDATE.BAT) to one directory. |
| Verify the download | [SHA-256 checksums](dist/1.5/SHA256SUMS.txt) |

Hold **A + START + UP** until the red and blue LEDs alternate. Release the
buttons, then use `JMFLASH /P1 /INFO` and `JMFLASH /P1 /CHECK JOYMEGA.JM3`.
Use `/P2` for JOY 2. Run `JMFLASH /P1 /RUN` to leave the loader without writing.
The batch file uses JOY 1 and asks for confirmation.

Run `python tools/build.py` to rebuild both packages in `work/release`.
The original [firmware.hex](Firmware%20-%20HEX/firmware.hex) predates the loader.
Do not flash it over a version with a bootloader.

- Modes:
  
	1. Default mode
		- A or START activates trigger 1, B or C activates trigger 2
		- A cancels autofire 1, B or C cancels autofire 2
		- X and Y control 12 Hz autofire for triggers 1 and 2
		- Z cancels both channels
		- MODE button switches alternate mode (clocked MSX_OUT pin) between Nyyrikki Mouse (RED), MegaDrive passthrough (BLUE) and OFF (purple)

	2. Alternate mode Nyyrikki Mouse (RED/D1)
		- Tap for one step per axis, hold to accelerate up to 480 steps/s
		- Mouse buttons A, B, X, Start, Mode
		- Mouse scroll buttons Y, Z
		- Hold C or the 8BitDo M30 right bumper for precision movement at 20 steps/s
	
	3. Alternate mode Mega Drive passthrough mode (BLUE/D2)
		- Buttons passed 1:1 to MSX
	
- Bill Of Materials:
	- PCB - use file from "Gerber" folder when ordering pcb
	- 3D printed case - print case with included STL file - translucent PETG prefferred
	- MCU Atmega328PB-M
	- D1 - LED SMD RED 0805 ex. IN-S85CS5R
	- D2 - LED SMD BLUE 0805 ex. IN-S85CS5B
	- Capacitors 100nF 0805 - 3 pcs.
	- Resistors 1 KOhm 0805 - 2 pcs.
	- Resistor 10 KOhm 0805 - 1 pc.
	- Resistor 470 Ohm 0805 - 2 pcs.
	- Male and female 9 pin DE9 connectors
 
 - !IMPORTANT! Please remember to solder 3rd 100nF capacitor between V and G pads of ISP connector as it's decoupling main MCU power.
