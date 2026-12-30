<!--- DM32 --->
# DBxxxx settings

The `DBxxxx` menu, in the `Modes` menu, holds the settings of the machine. Its content depends on the machine: STM32 boards (u585, u5g7, u5g9), fx-CG50 / Graph 90+E, or simulator.

The settings are saved with the state. To change one, type the value, then press its menu key.


## PoffTime

Time without a key press before the calculator switches itself off, in seconds, from 120 to 7200.

`600 PoffTime`

The default is 600 (10 minutes), or 300 on the fx-CG50.

*Machines*: fx-CG50, u585, u5g7. No effect on the u5g9, which does not switch off yet, and in the simulators.


## BLlevel

Brightness of the backlight, from 1 (low) to 5 (high). The default is 3.

`4 BLlevel`

On the fx-CG50, these are the five levels of the Casio system. See also [BLTime](#bltime).

*Machines*: fx-CG50, u5g7, u5g9. No effect on the u585, which has no backlight, and in the simulators.


## BLTime

Time during which the backlight stays on after a key press, in seconds, from 0 to 60.

`15 BLTime`

* fx-CG50: after this time, the backlight goes down to level 1. With `0`, it stays at level 1. The default is 15.
* u5g7: after this time, the calculator sleeps and the backlight goes off. With `0`, the backlight is always off. The default is 10.
* u5g9: with `0`, the backlight is always off. With any other value, it stays on.

No effect on the u585, which has no backlight, and in the simulators.


## TMzone

Time zone, given as the number of a city, from 0 to 28. The menu label shows the name of the city. Daylight saving time is automatic.

`3 TMzone`

* 0 London, 1 Lisbon, 2 Dublin
* 3 Paris, 4 Berlin, 5 Warsaw, 6 Rome, 7 Madrid, 8 Vienna, 9 Brussels
* 10 Amsterdam, 11 Prague, 12 Budapest, 13 Zagreb
* 14 Sofia, 15 Bucharest, 16 Athens, 17 Helsinki, 18 Vilnius, 19 Riga
* 20 Tallinn, 21 Kiev, 22 Moscow
* 23 Tokyo, 24 Dubai, 25 Rio de Janeiro
* 26 New York, 27 Chicago, 28 Los Angeles

The default is 3 (Paris) on the fx-CG50, 5 (Warsaw, same time as Paris) elsewhere.

*Machines*: fx-CG50, u585, u5g7, u5g9. No effect in the simulators, which use the time of the computer.


## CpuFreq

CPU clock of the STM32 boards, in MHz, from 60 to 240.

`160 CpuFreq`

The new clock is used after the next sleep of the calculator. It returns to 160 MHz at each start. The u5g7 is limited to 200 MHz.

*Machines*: u585, u5g7. No effect on the u5g9, which does not sleep yet, and in the simulators. On the fx-CG50, use [FCPU](#fcpu).


## HardReset

Restart the board, after a confirmation: _ENTER_ to restart, _EXIT_ to cancel.

The current state is **not** saved: the calculator starts again from the last saved state. Use [SaveState](#savestate) first to keep your work.

*Machines*: u585, u5g7, u5g9. On the fx-CG50, use the RESET button of the calculator.


## Temp

Temperature measured by the clock chip of the board, in °C.

▶ `24.5_°C`

*Machines*: u585, u5g7. The u5g9 has no sensor yet: its result has no meaning. Not available on the fx-CG50 and in the simulators.


## NiMHBatteries

Select the levels of the battery gauge for four NiMH cells. The menu label is `NiMH`. The opposite setting is `AlkalineBatteries`, which is the default.

* Alkaline: full 6.4 V, low 4.2 V, empty 4.0 V
* NiMH: full 5.6 V, low 4.4 V, empty 4.2 V

Below the *low* level, the battery icon warns and [LowBattery](#lowbattery) returns `True`. Below the *empty* level, the calculator switches off.

*Machines*: fx-CG50, u5g7. No effect on the u585, the u5g9 and in the simulators.


## AlkalineBatteries

Select the levels of the battery gauge for four alkaline cells. This is the default. See [NiMHBatteries](#nimhbatteries).


## FCPU

CPU clock of the fx-CG50, from 1 to 5: the Ptune levels F1 to F5. The menu label shows the frequency.

`5 FCPU`

* 1: 116 MHz, bus 58 MHz, clock of the Casio system (default)
* 2: 58 MHz, bus 29 MHz
* 3: 94 MHz, bus 47 MHz
* 4: 232 MHz, bus 58 MHz
* 5: 189 MHz, bus 94 MHz, the fastest for DB48X

The Casio clock is restored before the Casio menu and at power off. Levels 4 and 5 use more battery.

*Machines*: fx-CG50 only. On the STM32 boards, use [CpuFreq](#cpufreq).


## SwEXE

Swap the _EXE_ and _AC/ON_ keys: _EXE_ becomes _ENTER_, and _AC/ON_ becomes _EXE_. With Shift or Shift2, both keys keep their printed functions. The opposite setting is `NormalEXE`, which is the default.

*Machines*: fx-CG50 only.


## NormalEXE

The _EXE_ and _AC/ON_ keys keep their normal functions. This is the default. See [SwEXE](#swexe).


# File commands

The `I/O` menu manages your own files, in the `/data` directory of the calculator and its subdirectories. The current data directory is the one used by `"name" STO`, `"name" RCL` and `"name" Purge`, see [Flash storage](#flash-storage). It is `/data` at each start.

Do not confuse it with the directories of variables, which are in memory: [CreateDirectory](#createdirectory), [UpDirectory](#updirectory).

For example, to read a file: `Ls` gives the list of the files, a number and `Get` pick a name in this list, then `Recall` reads the file.


## Pwd

Return the path of the current data directory.

▶ `"/data/prog"`

*Machines*: all.


## Cd

Change the current data directory.

`"prog" Cd`

* `"prog"`: subdirectory of the current directory
* `"../tests"`: from the parent directory
* `"/data/prog"`: full path, which must start with `/data`

It is not possible to leave `/data`. If the directory does not exist, the name stays on the stack.

*Machines*: all.


## CdUp

Go to the parent of the current data directory. The menu label is `Cd..`. In `/data`, it does nothing.

*Machines*: all.


## Ls

Return the sorted list of the files and directories in the current data directory. The names of directories end with a slash.

▶ `{ "a.txt" "b.48s" "prog/" }`

*Machines*: all.


## FMkDir

Create a directory in the current data directory. The menu label is **MkDir**.

`"prog" FMkDir`

The command does not enter the new directory: use [Cd](#cd). It is not the HP command **MKDIR**, which creates a directory of variables.

*Machines*: all.


## FRmDir

Remove an **empty** directory. The menu label is **RmDir**.

`"prog" FRmDir`

The current data directory and its parents cannot be removed. To delete a file, use [Purge](#purge). It is not the HP command **RMDIR**, which removes a directory of variables, with its contents.

*Machines*: all.


## DiskFree

Return the free space of the storage memory, in KiB.

▶ `12000_KiB`

*Machines*: u585, u5g7, u5g9, simulators (disk of the computer). Not implemented on the fx-CG50, where the result is 0.


## DiskSize

Return the total size of the storage memory, in KiB.

▶ `16000_KiB`

*Machines*: u585, u5g7, u5g9, simulators (disk of the computer). Not implemented on the fx-CG50, where the result is 0.


## FlashId

Return the name and the size of the flash memory chip of the board. If the name is not known, its JEDEC code is given.

▶ `"MT25QL128 128 Mbit"`

*Machines*: u585, u5g7, u5g9. Not implemented on the fx-CG50 (error) and in the simulators.


## FFormat

Format the storage memory of the board. The menu label is `Format`.

**All the files are lost**: states, data, help, fonts, libraries. _ENTER_ confirms, _EXIT_ cancels. The board then restarts without saving the state.

Copy your files to a computer first. Afterwards, copy the directories *config*, *fonts*, *help* and *library* to the board again.

*Machines*: u585, u5g7, u5g9. Not implemented on the fx-CG50 (error) and in the simulators.


# State commands

The `State` menu, in the `Modes` menu, manages the state files: `.48S` files in the `/state` directory. They hold the variables, the stack and the settings.

The commands take the name without its directory and its extension: `"St3"` is the file `/state/St3.48S`. [SaveState](#savestate) (menu label `StSave`) saves the state under the current name, which is also used at power off.


## SetStateName

Set the name used by the next saves. The menu label is `StSetName`.

`"St3" SetStateName`

Nothing is saved at once, and the former file is kept. If `St3` already exists, the next save replaces it.

*Machines*: all.


## SaveUpV

Save the state under its current name, then again under the next version. The menu label is `StSaveUpV`. The new name becomes the current name.

* `Work1` is followed by `Work2`, and `Work9` by `Work10`
* `Work1a` is followed by `Work1b`, and `Work1z` by `Work1aa`
* `Work`, without a number, is only saved

If the next version already exists, it is replaced.

*Machines*: all.


## StList

Return the sorted list of the state files, without extension.

▶ `{ "Demo" "St1" "St3" }`

To load a state of the list: its number, `Get`, then [LoadState](#loadstate).

*Machines*: all.


## LoadState

Replace the current state with a state file. The menu label is `StLoad`.

`"St3" LoadState`

The current state is lost: use [SaveState](#savestate) first to keep it. The loaded name becomes the current name.

The boards and the fx-CG50 ask for a confirmation: _ENTER_ to load, _EXIT_ to cancel. The simulators do not.

If the file does not exist, the message `File not found` is shown and the current state does not change.

*Machines*: all.


## MergeState

Add the contents of a state file to the current state. The menu label is `StMerge`.

`"St3" MergeState`

The variables of the file are added to yours. A variable with the same name takes the value of the file, and the settings of the file are applied. The current state name does not change.

*Machines*: all.


## CleanState

Start again from an empty state, with the default settings. The menu label is `StClean`. _ENTER_ confirms, _EXIT_ cancels.

The current state is lost, but the state files are not deleted. The boards restart. The fx-CG50 returns to the Casio menu: start DB48X again. The next save uses the name `State1`.

*Machines*: all.


## DeleteState

Delete a state file. The menu label is `StDelete`.

`"St3" DeleteState`

There is no confirmation. The current state, in memory, does not change.

*Machines*: all.
<!--- !DM32 --->
