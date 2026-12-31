# Manual installation and mod controls

[Back to the fork guide](README.md) · [Buttons](#buttons) · [Keyboard shortcuts](#mods-made-for-a-keyboard)

This guide retains the original Beta 0.36 author's test notes. Versions and menu bindings can change between releases. The catalog handles the folder layout for supported downloads.

## Which files to copy

A PC mod comes as a zip made for Windows. **The PS5 does not need all of it.** Do this with every mod:

1. **Extract the zip on your computer.** Do not copy the zip to the console (the only exception is the [Real Vehicles Pack](#real-vehicles-pack)).
2. **Ignore the installers:** `install.bat`, `INSTALL.cmd`, `.exe` and `.ps1` files, and `ViceHook.dll` or `xinput1_4.dll`. They are for PC, and VIModLoader already does that job.
3. **Copy the mod's files to `/data/GTAVI-MODS`**, by FTP or with a USB drive. Below you have exactly which ones.

> [!IMPORTANT]
> **Most mods are a file and a folder with the same name.** Copy both, side by side. With only the `.asi` or `.dll`, the mod may open but without its pictures, texts or data.

Pick your mod: [Kerosene](#kerosene) · [Homestead](#homestead) · [Fight Club VI](#fight-club-vi) · [VISE](#vise) · [SuperGTA](#supergta) · [VI Emotes](#vi-emotes) · [GTAmari](#gtamari) · [VICEHUSTLING](#vicehustling) · [Real Vehicles Pack](#real-vehicles-pack) · [Any other mod](#any-other-mod)

Under each title is the version we tested. Newer ones may work too, but their files can be arranged differently.

#### Kerosene

*Tested: 0.14.5-alpha.* Download `Kerosene-<version>-victory-darner.zip` from [its releases](https://github.com/ACDevkit/Kerosene/releases). There is no separate download for the `.asi`: it is inside the zip, in the `mods` folder.

| Inside the zip | Inside `/data/GTAVI-MODS` |
|---|---|
| `mods/Kerosene.asi` | `Kerosene.asi` |
| `mods/Kerosene/` | `Kerosene/` |
| `install.bat`, `licenses/` … | *not needed* |

If the menu opens but the Kerosene logo at the top is missing, you forgot the `Kerosene` folder.

#### Homestead

*Tested: 0.3.1 and 0.5.3.* Download `Homestead-<version>.zip` from [its releases](https://git.gtahub.st/seven/homestead/releases). Not the one that says `pengvin`, and not the installer.

| Inside the zip | Inside `/data/GTAVI-MODS` |
|---|---|
| `homestead.dll` | `homestead.dll` |
| `Homestead/` | `Homestead/` |

The folder has more than 3,000 small files, so FTP takes a while. Wait until it finishes.

#### Fight Club VI

*Tested: 0.3.13-beta.* Download the zip from [its releases](https://github.com/eyedeuh/Fight-Club-VI/releases).

| Inside the zip | Inside `/data/GTAVI-MODS` |
|---|---|
| `fight_club.dll` | `fight_club.dll` |
| `FightClub/` | `FightClub/` |

On the VIModLoader page, the `FightClub` folder appears separately and says «There is nothing here VIModLoader can use». That is normal: leave it there, the mod needs it.

#### VISE

VISE is bundled in this fork. Startup creates missing files in `VISE/plugins/` and `VISE/scripts/lib/`. Back up any manually installed copies before changing versions.

#### SuperGTA

*Tested: 1.2.11. Needs [VISE](#vise).* Download the zip that says `without-VISE` from [its releases](https://github.com/iDannyMZ/SuperGTA/releases). Create a folder called `SuperGTA` on the console and put the two folders inside, whole:

| Inside the zip | Inside `/data/GTAVI-MODS` |
|---|---|
| `mods/` | `SuperGTA/mods/` |
| `packages/` | `SuperGTA/packages/` |
| `INSTALL.cmd`, `setup/` … | *not needed* |

#### VI Emotes

*Tested: 1.2.1. Needs [VISE](#vise).* Download it from [its releases](https://github.com/skicarver522/VI-Emotes/releases). Create a folder called `VI-Emotes` on the console and put the two folders inside, whole:

| Inside the zip | Inside `/data/GTAVI-MODS` |
|---|---|
| `plugins/` | `VI-Emotes/plugins/` |
| `scripts/` | `VI-Emotes/scripts/` |

#### GTAmari

Catalog installs include `GTAmari/mods/ViceLua.asi`. The table below applies to manual installs.

*Tested: 0.1.2.* Download it from [its releases](https://github.com/StackOwOFlow/GTAmari/releases). It also needs `ViceLua.asi`, from [ViceHook](https://github.com/0x000NULL/vicehook). Create a folder called `GTAmari` on the console:

| What | Inside `/data/GTAVI-MODS` |
|---|---|
| everything in its zip (`asi/`, `scripts/`, `vicemod.json`) | `GTAmari/` |
| `ViceLua.asi`, from ViceHook | `GTAmari/mods/ViceLua.asi` |

#### VICEHUSTLING

*Tested: 1.7.1. Needs [VISE](#vise).* Download it from [its releases](https://github.com/Sylvester404/VICEHUSTLING/releases):

| Inside the zip | Inside `/data/GTAVI-MODS` |
|---|---|
| `bin/plugins/` | `VICEHUSTLING/plugins/` |
| `bin/scripts/` | `VICEHUSTLING/scripts/` |

The bundled VISE library is installed in `VISE/scripts/lib/` at startup.

#### Real Vehicles Pack

*Tested: 1.0.0-wip.* This one is different: **copy the files just as you download them.** Do not join the two parts and do not extract the zip. Download these three from [its releases](https://github.com/Politohh/gta6-real-vehicles-pack/releases) (3.7 GB) and put them in a folder of their own:

| Downloads | Inside `/data/GTAVI-MODS` |
|---|---|
| `levels.o6tail.part1` | `Real Vehicles Pack/levels.o6tail.part1` |
| `levels.o6tail.part2` | `Real Vehicles Pack/levels.o6tail.part2` |
| `pack-extras.zip` | `Real Vehicles Pack/pack-extras.zip` |

With the game closed, the loader converts the vehicles once and shows the progress. Wait for «Mods ready. You can open the game now.»

#### Any other mod

Extract it and look for the `.asi` or `.dll` file with the mod's name:

- **There is a folder with the same name next to it:** copy both to `/data/GTAVI-MODS`, like Kerosene.
- **It has `plugins`, `scripts` or `packages` folders:** create a folder with the mod's name and put them inside, whole, like SuperGTA. It probably needs [VISE](#vise) too.
- **It is a Lua mod for ViceHook** (`.lua` or `.luau` files): copy its `scripts` folder to `/data/GTAVI-MODS`, and `ViceLua.asi`, from [ViceHook](https://github.com/0x000NULL/vicehook), next to it.
- **It only has an installer**, with no `.asi` or `.dll` inside: look for a manual download on the mod's page.

#### How it looks with everything

```
/data/GTAVI-MODS/
  Kerosene.asi
  Kerosene/
  homestead.dll
  Homestead/
  fight_club.dll
  FightClub/
  VISE/
    plugins/
      vise-luau.asi
  SuperGTA/
    mods/
    packages/
  VI-Emotes/
    plugins/
    scripts/
  Real Vehicles Pack/
    levels.o6tail.part1
    levels.o6tail.part2
    pack-extras.zip
```

You do not need them all. **Start with one**, check that it works, and then add the next.

**To check it:** open the VIModLoader page. Each mod you copied should be in the list, and under its name it should say **On**. If it says **Off**, press **Turn on**. If a mod is missing from the list, its files are in the wrong place.

## Supported mods

These are upstream test results for the original mod files. They are not console validation of this fork.

| Mod | What works | Known gaps |
|---|---|---|
| **Kerosene** | menu, vehicles, people, weapons, spooner | not every option has been checked |
| **Homestead** | buying and furnishing houses, travel, garage, workshop | sleeping and gym are off, so the beds in your homes do not work yet; no «For Sale» signs, phone app or own sound |
| **Fight Club VI** | full nights, with crowd and fights | lower frame rate; no cash prizes |
| **SuperGTA** (needs VISE) | flying, laser, punches | |
| **VI Emotes** (needs VISE) | emotes, alone and in a group | |
| **GTAmari** | rolling things up, the counter, the timer and the camera; everything goes back when you turn it off | the very big ball has not been checked; your character moves in small jumps, as the mod does it |
| **VICEHUSTLING** (needs VISE) | its phone app and its pages | the phone's lock screen shows for an instant when you open the app (it comes from the mod); buying, selling and houses only checked on a computer |
| **Real Vehicles Pack** | its 534 models | some models have faults they also have on PC |

VISE is bundled. Other mods may work only in part or crash the game. Keep backups. To report a problem, include the game version, mod version and a reviewed excerpt from the log.

## Buttons

How to open each supported mod with the PS5 controller, once you are in the game and in control of your character. These are the mods' default buttons: if you changed them in a mod's settings, yours apply.

| Mod | How to open it |
|---|---|
| **Kerosene** | **R1 + D-pad left** |
| **Homestead** | On foot, **touchpad + Options** (the H key): press the touchpad in, keep it pressed and press Options. In 0.3.1 you can also hold **L3 + R3**, or use its row in Settings. **Since 0.4.0 that row is gone:** the author removed it |
| **SuperGTA** | **R1 + D-pad up**. The first time, its menu opens by itself |
| **VI Emotes** | Hold **D-pad left**, on foot |
| **GTAmari** | **L1 + D-pad down**, to turn it on and off |
| **VICEHUSTLING** | Its app on the phone, **TRAP** |
| **Fight Club VI** | No button. After 10 PM in the game, go to one of its three places on the map and talk to Abel out front |
| **Real Vehicles Pack** | No button. Its models replace the game's vehicles |

L3 and R3 mean pressing the sticks in.

**Kerosene**

| Action | Buttons |
|---|---|
| Move, select, back | D-pad, ✕, ○ |
| Noclip | touchpad + L2 |
| Spooner | touchpad + ○ |

**Homestead**

| Action | Buttons |
|---|---|
| Move the pointer | slide a finger on the touchpad |
| Click, scroll | press the touchpad, slide two fingers |
| Edit your home | hold L3 + R3 inside a home you own |
| Undo, redo while decorating | L2 + L1, L2 + R1 |

**SuperGTA** (choose **Powers** in its menu first)

| Action | Buttons |
|---|---|
| Take off or land | R1 + L1 |
| Fly up, fly down | R2, L2 |
| Faster | R1 + L3, again for more speed |
| Launch | hold R1 + ✕ |
| Punch or throw | R1 + □ |
| Grab or let go | R1 + △ |
| Heat vision | hold R1 + R2 |

You can change them, and add the ones that have no button, in its menu under **Controller**. The **Keys** section is for a PC keyboard.

**VI Emotes** (while you hold D-pad left)

| Action | Buttons |
|---|---|
| Pick an emote | right stick, then let go of D-pad left |
| Change page | L1, R1 |
| People nearby join in, or stop | △ |
| Close without dancing | ○ |
| Stop everything | □ |

Walking also ends most emotes.

### Mods made for a keyboard

The optional [L1 combinations](README.md#controller) are independent of these original touchpad shortcuts. GTAmari already uses **L1 + ↓**, which also sends Insert when PC Key Mapping is enabled.

If a mod asks for a key that the controller does not have, **press and hold the touchpad, then press the button**:

| Key | Touchpad + | Key | Touchpad + | Key | Touchpad + |
|---|---|---|---|---|---|
| F1 | D-pad up | F6 | ○ | F11 | L2 |
| F2 | D-pad right | F7 | ✕ | F12 | R2 |
| F3 | D-pad down | F8 | □ | Insert | L3 |
| F4 | D-pad left | F9 | L1 | Home | R3 |
| F5 | △ | F10 | R1 | H | Options |

Other keys get a free button by themselves, and a notice tells you which one, for example «K = Touch+R3». Shortcuts with Ctrl, Alt or Shift do not work yet, except undo and redo in menus with a pointer: L2 + L1 and L2 + R1.
