JoyMegaAvr3

Sega Mega Drive joypad to MSX adapter based on AVR MCU

## Firmware 1.0 and JMFLASH 1.0.3

The Philips NMS8245 completed a same-version update through the joystick port,
including COMMIT and RUN. See the [hardware test report](docs/NMS8245.md)
and [installation guide](docs/Firmware-1.0.md) in Polish.

| Task | Files |
|---|---|
| First installation via ISP | [FACTORY.HEX](dist/1.0/ISP/FACTORY.HEX) contains the application, recovery copy and resident bootloader. Follow the fuse and backup instructions before use. |
| Update from Nextor DOS | Copy [JMFLASH.COM](dist/1.0/MSX/JMFLASH.COM), [JOYMEGA.JM3](dist/1.0/MSX/JOYMEGA.JM3) and [UPDATE.BAT](dist/1.0/MSX/UPDATE.BAT) to one directory. |
| Verify the download | [SHA-256 checksums](dist/1.0/SHA256SUMS.txt) |

Hold **A + START + UP** until the red and blue LEDs alternate. Release the
buttons, then use `JMFLASH /P1 /INFO` and `JMFLASH /P1 /CHECK JOYMEGA.JM3`.
Use `/P2` for JOY 2. Run `JMFLASH /P1 /RUN` to leave the loader without writing.
The batch file uses JOY 1 and asks for confirmation.

Run `python tools/build.py` to rebuild both packages in `work/release`.
The original [firmware.hex](Firmware%20-%20HEX/firmware.hex) predates the loader.
Do not flash it over version 1.0.

- Modes:
  
	1. Default mode
		- A or START activates trigger 1, B or C activates trigger 2
		- A cancels autofire 1, B or C cancels autofire 2
		- X and Y buttons switch autofire for trigger 1 and 2
		- Z button reset both autofires
		- MODE button switches alternate mode (clocked MSX_OUT pin) between Nyyrikki Mouse (RED), MegaDrive passthrough (BLUE) and OFF (purple)

	2. Alternate mode Nyyrikki Mouse (RED/D1)
		- Direction buttons move mouse cursor
		- Mouse buttons A, B, X, Start, Mode
		- Mouse scroll buttons Y, Z
		- Mouse slow motion - hold C button or 8bitdo M30 right bumper
	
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
