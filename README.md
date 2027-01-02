<div align="center">

<img src="docs/pictures/menu.png" alt="The main menu of Uplink: Reconnected" width="820">

# Uplink: Reconnected

**An unofficial mod for the hacking game Uplink: more missions, stories, tools and hardware.**

Windows, Linux and macOS

[![build](../../actions/workflows/build.yml/badge.svg)](../../actions/workflows/build.yml)
[![mac](../../actions/workflows/mac.yml/badge.svg)](../../actions/workflows/mac.yml)

[Play](#play) &nbsp;|&nbsp;
[What is new](#what-is-new) &nbsp;|&nbsp;
[All changes](CHANGES.md) &nbsp;|&nbsp;
[Join in](#join-in) &nbsp;|&nbsp;
[For developers](#for-developers) &nbsp;|&nbsp;
[Where it comes from](#where-it-comes-from)

</div>

You are a hacker for hire. Take a job, bounce your connection around the world, break in, and
be gone before the trace reaches you. This mod keeps Uplink as you know it and gives you more to
do, more to buy and more ways to get caught.

> **You need your own copy of Uplink**, from
> [Steam](https://store.steampowered.com/app/1510/) or
> [GOG](https://www.gog.com/en/game/uplink_hacker_elite). Both work. The mod reads most of its
> pictures, sounds and music out of that copy and does not change it. The free demo is not enough.

<table>
<tr>
<td width="50%"><img src="docs/pictures/tools.png" alt="VSEC Cracker and Trace Jammer at work"><br>
<b>New tools.</b> The Trace Jammer holds up the trace while the VSEC Cracker opens the lock.</td>
<td width="50%"><img src="docs/pictures/administrator.png" alt="A warning that the administrator has logged in"><br>
<b>Surprises.</b> Sometimes the administrator logs in while you are there.</td>
</tr>
<tr>
<td><img src="docs/pictures/contract.png" alt="A mail with the first step of a contract"><br>
<b>Contracts.</b> Several jobs against one rival, with a bonus at the end.</td>
<td><img src="docs/pictures/medical.png" alt="A record in the Global Medical Database"><br>
<b>Global Medical Database.</b> A new computer, and missions that change its records.</td>
</tr>
<tr>
<td><img src="docs/pictures/compiler.png" alt="The C++ Compiler at work on stolen source code"><br>
<b>Working compilers.</b> Steal source code and build better tools than the shop sells.</td>
<td valign="top"><br><b>And more</b> that the pictures would spoil: two stories, each with two
ends, and mail from people you should not trust.</td>
</tr>
</table>

## Play

**1. Get Uplink,** if you do not have it yet:
[**buy it on Steam**](https://store.steampowered.com/app/1510/) or
[**buy it on GOG**](https://www.gog.com/en/game/uplink_hacker_elite). Install it.

**2. Download the mod** from the [latest release](../../releases/latest) and unpack it:

| | Download | Start |
|---|---|---|
| **Windows** | [uplink-reconnected-windows.zip](../../releases/latest/download/uplink-reconnected-windows.zip) | `uplink-reconnected.exe` |
| **macOS**, native on Apple Silicon and Intel | [uplink-reconnected-mac.zip](../../releases/latest/download/uplink-reconnected-mac.zip) | `Uplink Reconnected` |
| **Linux** | [uplink-reconnected-linux.tar.gz](../../releases/latest/download/uplink-reconnected-linux.tar.gz) | `uplink-reconnected` |

**3. Start it.** The mod looks for Uplink in the usual places. If it does not find it, it asks
for the folder and remembers it. It leaves your Uplink as it is.

### Questions

<details>
<summary><b>macOS does not open the program</b></summary>

The program is not signed by Apple, so your Mac stops it once. Open it, close the message, then go
to System Settings, "Privacy & Security", and choose "Open Anyway" further down.

You can also build it yourself, then there is no such message: get this repository with
`git clone https://github.com/007hacky007/uplink-reconnected.git`, and run `./dev install` in its folder.
</details>

<details>
<summary><b>Windows shows a blue warning</b></summary>

The program is not signed. Choose "More info", then "Run anyway".
</details>

<details>
<summary><b>What does my computer need?</b></summary>

Windows 10 from May 2019 or newer, macOS 11 or newer on a Mac with Apple Silicon or Intel (the program runs natively on both), or a 64-bit Linux with OpenGL.
</details>

<details>
<summary><b>Can I still play Uplink without the mod?</b></summary>

Yes. The mod saves its agents in a folder of its own and leaves Uplink as it is.
</details>

<details>
<summary><b>Can I go on with my agent?</b></summary>

An agent from the first days of this mod, when it had another name, is there by itself: the first
start copies it and leaves the old folder as it is. An agent of the original Uplink cannot be used, because the mod saves
in another format.
</details>

<details>
<summary><b>How do I see which version is running?</b></summary>

The main menu says "Reconnected" with its version under the logo of Uplink.
</details>

## What is new

This is the short version. **[CHANGES.md](CHANGES.md) lists every change** compared with Uplink 1.55,
with versions and prices.

| | |
|---|---|
| **Software** | 195 entries in the shop instead of 73. Packet Sniffer, DNS Poisoner, Token Cloner, Retina Printer, ARP Poisoner, VSEC Cracker, Trace Jammer, Backdoor, faster password breakers, compressors, and tools against each new kind of security. |
| **Compilers** | Steal source code and turn it into better tools than the shop sells. |
| **Hardware** | Processors up to 500 GHz, microwave and qBit modems, RAM, liquid nitrogen cooling. Uplink Laboratories sells the rarest things. |
| **Gateways** | Up to five for one agent. Each has an address of its own, and a new one after you had to blow it up. |
| **Security** | Sentries, bandwidth monitors, active server encryption, VDPIN and VSEC locks, session keys, token locks, retina scanners, route limiters. No lock has to be solved by hand. |
| **Computers** | A Global Medical Database, an International Freight Database, an International News Database, name servers, personal computers of people, backup and lifting servers. |
| **Missions** | Listen to a satellite, redirect a consignment, change what is in the news, collect the traffic of a company for some days or the passwords of its customers, plant a file, change a medical record or a DNS record, find or close a bank account, free an agent. |
| **Contracts** | A client writes to you with several jobs against one rival, and pays a bonus at the end. |
| **Companies that remember** | Every company has an opinion of you, and partners and rivals of its own. Friends pay more and tell you secrets. Enemies warn others about you, or pay somebody to be faster. Your reputation decides who hires you. |
| **A rival** | Another agent takes jobs from the list, bets that they are faster, and leaves notes on servers. Make them an ally or an enemy. |
| **You are the target** | Enemies write lies into your criminal record, break into your gateway and offer jobs that are traps. You always get a warning, and you can find out who it was. Can be made rarer or switched off. |
| **Satellites** | Ten of them cross the map. Rent a ground station or buy a dish, catch one while it passes, and use it to reach platforms, ships and polar stations, to take pictures, or to bring it down. |
| **Prototypes** | Six programs that no shop sells. Somebody has to tell you where one is. |
| **Texts in files** | The File Viewer shows what you have stolen. Some of it is useful. |
| **Surprises** | The administrator logs in, the file has moved, or the client did not tell you everything. |
| **Stories** | Two new ones beside the one you know: a dead agent of Uplink, and a dangerous medicine. Each has two ends, and you decide. |
| **Desktop** | A list of songs, of your backdoors and of your copied eyes and voices, notes, a mission list, a mail archive, a connection manager and your own keyboard shortcuts. |
| **Comfort** | Drag and zoom the maps with the mouse, right-click a file or a log for a menu, and start programs with a click in the Connection Analyser. |
| **Music** | Eight new songs beside those of Uplink, and your own: put OGG, XM, IT, S3M or MOD files into the folder `music` beside your saved agents. |
| **World** | 120 companies instead of 30, thousands of names, 110 faces instead of 50, spam in your mail, and only addresses that a server could really have. |
| **Saved games** | A damaged one can still be played, a crash while saving does not destroy the last one, and a busy year stays under 6 MB. |

[KNOWN_BUGS.md](KNOWN_BUGS.md) lists the bugs that still wait for somebody.

## Join in

This project wants to keep Uplink alive, and more people can do that better than one.
You do not have to be a programmer.

| | |
|---|---|
| **You found a bug** | [Tell us](../../issues/new?template=bug.md). Say what you did and what happened, that is enough. |
| **You have an idea** | [Write it down](../../issues/new?template=idea.md), also when it is half finished. |
| **You like to write** | Post a mission, a mail, a news story or names. Somebody else can build them in. |
| **You can program** | Send a pull request. The next part shows how to start. |

One rule keeps it Uplink: hacking is a race against the trace, with tools that you buy. It does not
have to be realistic, and no puzzle has to be solved by hand.

## For developers

You need a Mac or Linux, or [WSL](https://learn.microsoft.com/windows/wsl/install) on Windows. Then:

```sh
git clone https://github.com/007hacky007/uplink-reconnected.git
cd uplink-reconnected
./dev setup
```

This fetches the source of Uplink 1.55 from
[vb6mmorpg/uplink-source-code](https://github.com/vb6mmorpg/uplink-source-code) and all the
libraries, about 45 MB, and applies the patches of this project. Afterwards the whole source of the
game is in `game/`. Should that address be gone one day, `./dev setup ADDRESS` takes any other copy
and checks that it is the same.

| Command | What it does |
|---|---|
| `./dev play` | builds what changed and starts the game |
| `./dev install` | builds the Mac version and puts it into the applications |
| `./dev build` | builds the version for your system, into `work/play/` |
| `./dev build windows` | the same for Windows, on a Mac or Linux |
| `./dev save` | turns your changes in `game/` into patches |
| `./dev update` | brings `game/` up to date after `git pull` |
| `./dev test` | runs the tests that need nothing but this repository |

### Your first change

1. Edit something in `game/uplink/src/`.
2. Try it with `./dev play`.
3. Run `./dev save` and commit:

   ```sh
   git add patches src
   git commit -m "Say what changed"
   ```

4. Fork this repository on GitHub, push your change there and open a pull request against `master`.

| Where to look | What is there |
|---|---|
| `world/generator/missiongenerator.cpp` | the missions of Uplink and most others |
| `world/generator/extramissions.cpp` | planted files and medical records |
| `world/generator/contracts.cpp`, `surprises.cpp` | contracts, and what can go wrong |
| `game/data/data.cpp` | the shop, prices and ratings |
| `interface/taskmanager/` | one file for each tool |
| `interface/remoteinterface/` | the screens of the computers you hack |

The source of Uplink belongs to Introversion, so it is not in this repository. `patches/` has only
the lines that change, and `src/` the files that are new. `./dev save` writes both, and stops when a
text of Uplink would slip in. The mod's own pictures, texts and music are in `port/data/`, and
[its list](modtools/moddata.py) says where every other file comes from.

### What a build needs

| Version for | Besides `git` |
|---|---|
| macOS | Apple's developer tools: `xcode-select --install` |
| Linux | Docker. The game is compiled in a container with an old compiler, so that it runs on most systems. The first build takes some minutes. |
| Windows | MinGW-w64: `sudo apt install mingw-w64` or `brew install mingw-w64` |

The tests need `sudo apt install clang llvm mingw-w64` on Linux.

### Without a copy of Uplink

Everything compiles without one, on every system. The finished game does not start without one,
because the licence of the source demands it, and there is no switch for that. If you want to play
or test, please buy Uplink. It supports the people who made it.

## Where it comes from

Introversion Software made Uplink in 2001.

Many of the changes here come from **Onlink**, the mod on which the Ferrous Moon team with Miah and
Mc2m worked for years. It is the inspiration for this mod and also its base: a good part of the
code and texts was taken over from it, and its missing source was recovered from
the last program. The pictures and the music are new since version 1.4. Without that work there would be nothing
here. Thank you!

Onlink itself has gone stale. Its newest build, 0.2.6-b2, is from January 2020, almost seven years
ago, and brought mostly fixes. The last one with larger new features is older still, from April 2019.
Uplink: Reconnected goes on from there. It repairs what was broken, finishes what was started and
adds new things. The people behind Onlink are not involved in it.

## Licences

This is a mod by fans. It does not belong to Introversion Software and is not supported by them.

The tools in this repository have the [MIT licence](modtools/LICENSE). The code of the game does not:
[NOTICE](NOTICE) says what is known about the rights to it. [docs/patches.md](docs/patches.md) explains
the patch format and how a pull request is taken in.

Six of the songs are free music, thanks to **Andreas Viklund** (Outbreak), **OverCoat** (Genertater,
Laboratorious), **Prop** (AmbiPur, Swimmer Nation) and **Toni Keskitalo** (Tira). NOTICE has the
licences and where the songs come from. Night Mail and Listening Post were made for this mod.
