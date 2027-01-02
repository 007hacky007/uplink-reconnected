# All changes, compared with Uplink 1.55

Prices are in credits (c). The size of a program is the storage it takes, and a running one needs
half of that as RAM. The [README](README.md) has the short version.

Version 1.5 is about comfort and repairs: drag and zoom the maps, a menu for the right mouse button, programs that start from the
Connection Analyser, and a page where you select the command key of a satellite. See "Interface", "Satellites" and "Repaired bugs of Uplink".
Version 1.4 brought satellites: they cross the map, some places can only be reached over them, and there are six
kinds of jobs for them. See "Satellites". Your gateway also has an address of its own now, which changes when you lose it, see "Your address".
Version 1.3 made you the target: others frame you, break into your gateway
and set traps, and you can find out who it was. See "You are the target". Version 1.2 added companies that remember you, a rival,
prototypes and texts in files. Saved games of older versions may load, but start a new agent to be sure
of everything here.

## Software

Uplink's shop has 195 entries instead of 73 (an entry is one version of one program). Every software company sells 5 more, and Uplink Laboratories 15. No program of 1.55 costs more or less than before.

### Sold by Uplink

| Program | Versions and prices | Size | What it does |
|---|---|---|---|
| Encryption Bypass | v1-5: 6000, 8000, 10000, 12000, 14000 | 1 | gets past active server encryption while you are connected |
| Encryption Disable | v1-5: 3000, 4500, 6000, 8000, 10000 | 1, 1, 1, 2, 3 | switches that encryption off |
| Sentry Bypass | v1-5: 5000, 6500, 8000, 13000, 15000 | 1 | gets past a sentry |
| Sentry Disable | v1-5: 2500, 4000, 6000, 8000, 10000 | 1, 1, 1, 2, 3 | switches a sentry off |
| B.Monitor Bypass | v1-5: 8000, 11000, 14000, 17000, 22000 | 1 | gets past a bandwidth monitor |
| Token Cloner | v1-3: 4000, 9000, 16000 | 2, 2, 3 | listens to a Token Lock and opens it, see "Security systems" |
| Retina Printer | v1-3: 12000, 20000, 32000 | 4, 4, 5 | draws a copied eye on a Retina Scanner. v2 is 1.6 and v3 2.4 times as fast, and both keep a print for a week |
| Packet Sniffer | v1-3: 9000, 19000, 38000 | 3, 3, 4 | stays on a company's server and collects its traffic, 1 GB a day. Newer ones are found later |
| DNS Poisoner | v1-3: 11000, 22000, 40000 | 3, 3, 4 | on the name server of a company it leads their customers to a page of yours, and collects what they type, see "Missions". Newer ones are found later |
| ARP Poisoner | v1-3: 18000, 28000, 42000 | 3, 3, 4 | takes over the line between two systems of a local network for 40, 60 or 90 seconds. v2 and v3 work against higher levels |
| Ping | v1: 1000 | 1 | shows the time of every link of your route |
| Latency Masker | v1-3: 7000, 14000, 26000 | 2, 3, 3 | hides 100, 200 or 300 ms of your route from a Route Limiter while it runs |
| B.Monitor Disable | v1-5: 4000, 5000, 6000, 7000, 8500 | 1, 1, 1, 2, 3 | switches a bandwidth monitor off |
| VDPIN Cracker | v1-3: 20000, 30000, 50000 | 3, 4, 6 | opens VDPIN locks. Harder locks need v2 or v3 |
| VSEC Cracker | v1: 20000 | 3 | opens VSEC locks |
| SYS VDPINView | v1: 7500 | 5 | shows VDPIN and VSEC locks. Both crackers need it |
| Password Breaker | v2: 9000, v3: 22000 | 3, 4 | 1.5 times and twice as fast as v1 |
| Trace Jammer | v1-3: 8000, 18000, 35000 | 2, 3, 4 | holds up a trace for 15, 25 or 40 seconds, once per connection |
| Backdoor | v1-3: 9000, 20000, 45000 | 2, 3, 4 | leaves an account of your own on a computer, until somebody finds it |
| Encrypter | v1-7: 1000, 1500, 2000, 4000, 7500, 10000, 20000 | 2, 2, 2, 2, 3, 4, 5 | encrypts a file |
| Compressor | v1-4: 600, 900, 1200, 1600 | 2, 2, 2, 3 | makes a file smaller |
| Decompressor | v1-4: 400, 600, 800, 1100 | 2, 2, 2, 3 | the way back |
| File Copier | v2: 1000 | 1 | finds the place for a download itself |
| LAN Agent | v1: 25000 | 3 | shows the session key to a local network that asks for one |
| File Viewer | v1: 500 | 1 | shows the text of a file in your storage, see "Files with texts" |
| HUD PcForce | v1: 20000 | 5 | panel for breaking into personal computers, with their login screen. See "Interface" |
| PC MainMenuInject | v1: 5000 | 1 | lets PC Force open the main menu |
| PC AdminMenuInject | v1: 15000 | 2 | lets PC Force open the administration menu, also of lifting and access control servers |
| PC ConsoleEnable | v1: 20000 | 4 | lets PC Force open the console |
| PC md2Crack | v1: 5000 | 2 | cracks the "read" password for PC Force |
| PC md4Crack | v1: 7500 | 2 | cracks the "write" password |
| PC md5Crack | v1: 10000 | 2 | cracks the "admin" password. Starts a trace |
| PC SHA-512Crack | v1: 17000 | 2 | cracks the "root" password |
| HUD AdministrationPanel | v1: 7500 | 2 | manages RAM and several gateways, see "Interface" |
| PATCH SystemProcessor | v1: 7500, v2: 12500 | 3, 5 | lets the gateway use Nano (v1) and Hyper (v2) processors |
| SYS AnalyserLink | v1: 10000 | 1 | with HUD ConnectionAnalysis: a click on a security system starts the program against it, see "Interface" |
| HUD PcSecure | v1: 15000 | 4 | panel that protects your own gateway, with a first lock. See "You are the target" |
| PC Firewall | v1-3: 8000, 18000, 35000 | 2, 3, 3 | holds a thief up for 20, 40 or 60 seconds more |
| PC Vault | v1-2: 12000, 26000 | 2, 3 | keeps 4 or 8 files and programs from thieves |
| PC TraceBack | v1-3: 10000, 22000, 40000 | 2, 3, 4 | finds out who is in your gateway, in 90, 60 or 40 seconds and more for good agents |
| Decoy Maker | v1: 6000 | 1 | makes a file that a thief takes first. Six hours later it reports their address |
| Record Monitor | v1: 12000 | 2 | watches your criminal record for 90 days and tells you when it changes |
| Traceroute | v1: 3500 | 1 | shows place, delay and owner of a server without connecting to it. What does not fit is red |
| Task Scheduler | v1-2: 5000, 15000 | 1, 2 | gives 90% of the CPU to the program that you started last. When that one ends, v1 shares equally and v2 goes on with the next one at work. See "Interface" |
| HUD TerminalServer | v1: 25000 | 3 | panel with all your gateways. Moves files between them, and when a line is cut, the next gateway takes over |
| SDR Tuner | v1-3: 9000, 19000, 36000 | 2, 3, 3 | shows the satellites in reach of a rented station or of your own dish as lines in a waterfall, and locks one with a click. See "Satellites" |
| Downlink Recorder | v1-2: 7000, 16000 | 2, 3 | writes down what a locked satellite sends, in 4 or 2 minutes. No login, no log and no trace |
| Link Booster | v1-3: 8000, 17000, 32000 | 2, 2, 3 | makes the line over a satellite 25, 50 or 80% faster while it runs |
| Orbit Planner | v1: 6000 | 1 | lists the next ten passes for a place and the best station for each, and shows what every city reaches where a dish can stand |
| Bearing Scrambler | v1-2: 16000, 34000 | 2, 3 | a live trace to your own dish needs 40 or 80 seconds more, once for each connection |
| Dependency Check | v1: 800 | 1 | tells what a source file still needs |
| C++ Compiler | v1: 6000 | 3 | makes an object file from source code |
| C++ Linker | v1: 4000 | 2 | makes a program from an object file |
| C++ PatchUtil | v1: 5000 | 2 | raises one of your programs by one version with a patch |

### Sold only by Uplink Laboratories

| Program | Price | What it does |
|---|---|---|
| Proxy Killer | 7500 | works against every version of a proxy, but slowly: it takes twice as long as Proxy Disable |
| Firewall Killer | 5000 | the same for a firewall |
| Encryption Killer | 7000 | the same for active encryption |
| Sentry Killer | 7500 | the same for a sentry |
| B.Monitor Killer | 6500 | the same for a bandwidth monitor |
| Denial | 6500 | takes a computer down with other computers that you infected before |
| Compressor v5 | 6000 | compresses programs too. They run only with SYS Z+ FileSystem |
| SYS Z+ FileSystem | 3000 | compressed programs can run, for more RAM |
| SYS ChaosLib | 12000 | makes a random route for your connection |
| PATCH ConnectionAnalysis | 7500 | the connection analyser shows how strong each security system is |
| LAN Spike | 30000 | on the main server of a local network: the administrator cannot throw you out |
| File Catalogue | 100 | copies a list of files in one go. Each takes as long as with File Copier v1 |

The laboratories also sell the VDPIN Cracker for the same price as Uplink.

### Not for sale

- C++ source code of File Copier v3, Password Breaker v4, Decypher v4, Trace Jammer v4 and VSEC Cracker v2 lies on the internal servers of the software companies. Steal it, decrypt it (level 6), then compile and link it.
- Patches for Decrypter v8 and Decompressor v5 lie there too (encrypted, level 4). They need the version before.
- What these versions do: File Copier v3 copies in half the time, VSEC Cracker v2 is twice as fast, Trace Jammer v4 holds the trace for 60 seconds.
- Six prototypes, see "Prototypes".
- Library Compiler: comes only with the second act of the Nagi story.
- Darwin Monitor 2.0: free, on the project server of Darwin Research Associates.

### Changed

- HUD MapShowTrace is now a system upgrade, SYS MapShowTrace. Same price (5000).
- File Copier v1, File Deleter, Defrag, IP Lookup and HUD IRC-Client are also sold on the public servers of 10 software companies.
- A newer version of a program gives back 75% of the price of your old one.
- The Dictionary Hacker tries words 40 times faster.
- The Log Modifier can also write deposit and withdrawal logs.
- Programs need RAM now. The shop shows how much.
- The Killers are slow since 1.5: twice the time of a Disable of the same kind, for any number of systems. In return they work against every version.
- Everything you buy is paid by your current account, in every shop and for shares too. When another account has enough, the message says so. Nobody is overdrawn by buying.

## Hardware and gateways

Sizes are given in GB and MB, modems in Gbit/s and processors in GHz. No number has changed. Lines to satellites are given in MB/s.

Uplink sells 44 pieces instead of 19, and Uplink Laboratories 17 more.

### Sold by Uplink

- Processors: Nano 240, 320 and 400 GHz for 50000, 100000 and 150000. They need PATCH SystemProcessor v1.
- Processor: Hyper 500 GHz for 250000. It needs the patch v2.
- Modems: Microwave 12 and 16 Gbit/s (12000, 16000), Dual Channel Microwave 20 Gbit/s (20000). They were called satellite modems until 1.3, and have nothing to do with the satellites of 1.4.
- The 10 Gbit/s modem is now called Dual Channel Fibre Modem. Same price.
- Microwave Receiver, 45000, until 1.3 Satellite Receiver: doubles the bandwidth that the gateway allows for microwave modems.
- RAM, a new kind of hardware: 1, 2, 4, 6, 8, 16, 24, 32, 64, 96, 128 GB for 300, 600, 1200, 1600, 2400, 4800, 7200, 9600, 19000, 25000, 35000. A new agent has 16 GB.
- What was called memory is called storage now, because files lie in it and programs run in the RAM. Saved games get the new names, also the gateway ALPHA /STORAGE, which was ALPHA /MEMORY.
- Bigger storage: 48, 64, 96 and 128 GB for 15000, 20000, 27500 and 35000.
- Tracking Dish, 55000: your own dish for satellites. It needs a PCIe slot and stands in a city of your choice.
- Wireless Router, 60000: when a trace has found you, only the router is taken and you keep the gateway. It works once and does not help against an unpaid fine. It has an address of its own, and it is one more hop for a trace.

### Sold only by Uplink Laboratories

- Async processors: Nano 240, 320, 400 for 60000, 120000, 175000 and Hyper 500 for 300000. They work like 288, 384, 475 and 600 GHz.
- qBit modems: 16, 24, 32 Gbit/s for 16000, 24000, 32000, and Z-12 with 40 Gbit/s for 50000.
- q-Bit Receiver, 80000: allows four times the bandwidth of the gateway for qBit modems.
- Phased Array, 140000: a better dish, for two satellites at once.
- Cooling, which makes the processors faster: CPU Fan 3000 (+5%), Water Cooling 12000 (+15%), Processor Immersion 30000 (+30%).
- Liquid Nitrogen Cooling, 110000 (+60%). It needs a Liquid Nitrogen Manager, 50000.
- "Frozen Hell" Cooling, 250000 (+95%). It needs an Ice Kami, 190000.

### Gateways

- 11 models instead of 10. The new one is ALPHA /RAM.
- Every model has slots for RAM, and most of the bigger ones have PCIe slots for receivers, dishes and cooling managers. They were called SATA II until 1.4.
- Most models cost more:

| Model | Uplink 1.55 | Now | CPU | RAM | Storage | PCIe | Security | Bandwidth |
|---|---|---|---|---|---|---|---|---|
| ALPHA | 15000 | 17000 | 1 | 1 | 4 | 0 | 0 | 1 |
| ALPHA /CPU | 20000 | 22000 | 2 | 1 | 4 | 0 | 0 | 1 |
| ALPHA /STORAGE | 20000 | 24000 | 1 | 1 | 8 | 0 | 0 | 2 |
| ALPHA /RAM | not there | 29000 | 1 | 2 | 8 | 0 | 0 | 2 |
| VIRTUANET R-Access | 27000 | 27000 | 2 | 1 | 6 | 0 | 0 | 2 |
| KRONOS 80-860 | 38000 | 63000 | 2 | 1 | 8 | 1 | 1 | 4 |
| ZION-780 | 50000 | 92000 | 3 | 2 | 12 | 1 | 2 | 6 |
| UNITY | 80000 | 132000 | 4 | 2 | 8 | 2 | 4 | 6 |
| AM-CORE | 100000 | 175000 | 3 | 4 | 32 | 3 | 2 | 10 |
| OMEGA | 100000 | 155500 | 16 | 2 | 6 | 2 | 1 | 4 |
| TRINITY | 125000 | 161000 | 8 | 3 | 16 | 2 | 3 | 8 |

- The owner of a VIRTUANET R-Access cannot be found by a trace: you are only disconnected.
- One agent can own up to five gateways ("Auxiliary Gateways" at Uplink's Internal Services). An extra one is ready at once.
- When the software runs on an extra gateway, the trace passes it before it finds you, one more hop. But if the police take it, the game is over, as with any gateway. Changing the gateway for the software cuts an open line.

### Your address

- Your gateway has an address on the net like every other computer. The number 127.0.0.1 is gone from the whole game.
- The top of the screen shows two addresses: the server you are connected to, and the one that this server writes into its logs.
- When a trace has found you, Uplink writes at once, says how many hours are left, and the clock goes back to normal.
- If you destroy the gateway in time, the new one gets a new address. Nobody can connect old logs with you any more.
- Whoever knows your address can have it in a log or in a trail, as before. Typing it into the browser only shows a page that says it is you.

## Security systems

Bigger companies have more of these. The number is the size of the company from which on it appears (the average is 50).

- Proxies and firewalls: from 20 and 28 instead of 8 and 10.
- Sentry (from 36): what you change in files and logs is not kept. Beat it with Sentry Disable, Bypass or Killer.
- Active server encryption (from 50): texts are garbled, and the file and log tools fail. Beat it with Encryption Disable, Bypass or Killer.
- Bandwidth monitor (from 60): cuts your line when the Password Breaker or Dictionary Hacker runs too long. Beat it with B.Monitor Disable, Bypass or Killer.
- VDPIN lock, on the Global Criminal Database, bank administration, gateway servers, lifting servers, access control servers and in the Nagi story: use a VDPIN Cracker with SYS VDPINView. The hard ones in the story need v3. It starts a trace when a monitor runs.
- VSEC lock, on gateway servers and access control servers: use the VSEC Cracker with SYS VDPINView, or click it open, which takes at most five clicks in a new world. After too many wrong clicks it is sealed for ten minutes. 
- Session key (from 59) on local networks: download it with the key server menu of the company's mainframe, then use the LAN Agent.
- Access control server (from 72): only programs that it knows run on the company's computers. Copy your program there, or shut that server down.
- Lifting servers (from 65, two from 82): a computer that you shut down comes back after some minutes. Take down the lifting servers first.
- Company gateway server (from 55): stands before the mainframe. Shutting it down opens the way.
- Bosses and administrators of big companies get mails "Security Update" with the VDPIN and VSEC codes. Read them on their personal computers. New codes follow after an attack.
- Token Lock, on the freight database: six digits that change every 5 seconds. The Token Cloner has to hear 5 codes (v1), 4 (v2) or 3 (v3) and then knows the next one. Codes stay good for a day, so two short visits work too. "Use now" tries it with one code less, and fits half of the time.
- Retina Scanner, on the news database: names the editor on duty and wants to see that person's eye. Copy the sample from the medical or social security record into your storage and use the Retina Printer. Another editor is on duty every week, and after a noticed hack.
- Route Limiter, on the news database (600 ms), and in new worlds on two banks (600 ms) and a third of the mainframes of companies between size 60 and 71 (400 ms): refuses a connection that takes too long. Nothing is logged and no trace starts. Every link of a route takes 12 ms and more for a long way, so choose servers that are close to each other. The sum stands beside "Connect" on the world map. IP Probe and the client name the limit.
- Intrusion Detector, on internal servers, local networks and mainframes: finds a Packet Sniffer after some days. The suspicion grows faster on level 2 and 3, and by 25% with every hack that is noticed there. The visit that installs the sniffer does not count, and neither does one whose logs you have deleted there before you leave. Shortly before that, the administrator may log in while you are there.
- ARP Guard, on local networks of companies from size 65: the ARP Poisoner has only half of the time.
- A backdoor account is a login of your own with full rights. They do not help against proxies, firewalls, monitors or locks. They are found after 3 to 7 days (v1), 6 to 14 (v2) or 12 to 28 (v3), sooner when a hack is noticed.

## Computers and what you can do there

- Global Medical Database: search for people and change their psychology, medical history and medication. Behind a user ID, a cypher, a proxy and a monitor. Only in new worlds.
- International Freight Database: search for a consignment by its number, and as an administrator change receiver, contents and status until it departs. Behind a password, a Token Lock, a proxy and a monitor.
- International News Database: everybody can read the news of the last month. Editors change, withdraw and submit stories. Behind a password, a Retina Scanner, a proxy, a firewall, a monitor and a Route Limiter.
- Both are added to older worlds too.
- A name server for each company: logs, links, and the DNS records of its computers with owner and contacts.
- InterNIC: its administrators can search DNS records now.
- International Telephone Database: a list of phone numbers. Its administrators can search DNS records.
- Personal computers of people: log in with password and voice, then read files, mails, logs, records and security, or use the console.
- Backup file servers, company gateway servers, lifting servers and access control servers of bigger companies.
- 10 software companies with shops on their public servers, and 3 internet providers.
- Uplink Laboratories (216.215.44.130): the shop for the rarest things, and pages that explain VDPIN, VSEC, gateways, processors and modems.
- Iron Meridian: a company of the greatest size with every kind of server, a local network and 12 access terminals.
- Darwin Research Associates: a project server with the Darwinia islands, see "Stories".
- Banks: an account can be closed.
- Banks no longer compare accounts with their statements. Until 1.3 they did it four times a month, took money back that no statement explained, and had the owner arrested for more than 10000 credits. What counts now is what counted in Uplink: both entries of the transfer have to be gone within two minutes.
- Consoles: new commands `ls` and, on access control servers, `validate`. `run denial` infects a computer for later attacks.
- Denial attacks: the target goes down when enough infected computers take part. You need more than five, and more against stronger security. Each attack loses about one in ten.
- A second credits machine and a page "Hints" on the Protovision server.

## Missions

- Missions come in ten tiers. Each always offers something, so easy and hard work does not run out. The old way can be chosen in the options.
- New: change a DNS record.
- New: find the address of somebody's personal computer.
- New: find a bank account.
- New: close a bank account.
- New: free an arrested agent, after an experienced one was caught.
- New: plant a file on somebody else's file server. The file comes by mail.
- New: change a medical record. Only in new worlds.
- New: shipping. Send a consignment to somebody else, change its papers or hold it at the customs before it departs. One in eight clients offers a piece of hardware instead of the credits, if you change the number of units as well.
- New: harvest. Leave a Packet Sniffer on a company's server or in its local network, come back after some days and send what it has collected. Up to 3 GB more than ordered are paid with 15% each, but the longer it stays, the sooner it is found. You can collect it in parts: the traffic of one place becomes one file in your storage, and a sniffer that you remove and install again starts at 0%.
- New: passwords. Collect 4 or 5 logins of a rival's customers with a DNS Poisoner. Change the address of their public server on their name server and delete the log. Every 20 to 40 minutes somebody falls for it. Take the list from home whenever you like: up to 4 logins more than ordered are paid with 10% each, but every visitor makes the administrator more suspicious. You can have three pages at a time.
- A list with at least 4 logins sometimes holds one for you, when somebody of that company uses the same code at work.
- New: news. Withdraw a story, let it accuse somebody else, or plant one that never happened. Some days later the news have a second story about it.
- The client's long answers are shown in full.
- The page of a job says how the client stands to you, but not who it is. You learn the name when you accept.
- Contracts: from rating Confident on, a content client may write and offer 3 to 5 linked jobs against one rival, with a bonus at the end. You accept by answering the mail. 14 days per job. One contract at a time.
- Surprise: the administrator logs in 30 to 90 seconds after you, and 20 seconds later a trace starts.
- Surprise: the file has moved to another computer of the company. The client writes and pays a fifth more.
- Surprise: the client lied, and the security is one level higher. You get half of the payment on top.
- Surprise, from rating Skilled on: the address in the job belongs to a fake server. See "Fake servers".
- Surprises come in about one of six missions to steal, destroy or plant a file or to remove a computer, from rating Novice on.
- Six kinds with satellites, see "Satellites".
- Hunts for a hacker appear only when there is a trail to follow, and only once for each hacker and computer.
- Tracing a money transfer now deals with about 100000 instead of about 1000000 credits, unless you change the option.

## Satellites

Ten satellites cross the map, each in about 40 minutes of game time. Every one is a computer with an owner, a login, a
log and controls, but it only answers while it is above you. From rating Intermediate on there is always work for
somebody who can reach them, and Uplink explains it in a mail. None of it is ever needed for other jobs.

### How to reach one

- You need an SDR Tuner and a receiver: one of the six stations of Meridian Ground Stations, or a dish of your own.
- A station has a timetable, and everybody can rent a pass of one satellite for 500.
- Speed the clock up, it goes back to normal a minute before the satellite rises. Then lock the signal in the SDR Tuner.
- The route is hops, station, satellite. With your own dish it is only the satellite. The world map shows satellites and what they reach, as soon as you own an SDR Tuner.
- A pass takes 4 to 8 minutes. A minute before the end you are warned, and then the line is cut. When another satellite that you can use covers the same place, one click changes to it.

### Inside

- Transponder: opens a line to a place below.
- Camera: takes a picture of what is below, line by line. The File Viewer shows it.
- Orbit: a small change moves the next passes for 3 days, a big one brings the satellite down. A new one comes weeks later.
- Power: more for the line or more for the camera, for this pass.
- Storage and log, as on other servers.
- Camera, orbit and power need the command key: a file on the internal server of the owner. It changes every 14 days, and when they notice a visit.
- Key: here you select that file in the storage of your gateway. The satellite takes a moment to check it, and says what is wrong if it refuses. An accepted key counts until you disconnect, after that it has to be selected again. Until 1.4 a key in your storage was used by itself.

### Places without a cable

- Seven platforms, polar stations, ships and a data bunker have no ordinary connection. InterNIC knows five of them.
- Copying over a satellite depends on the line only, not on your modem: about 90 seconds for 6 GB. What has arrived is kept for 7 days, and the next pass goes on from there.

### Your own dish

- No rent, no station, and twice the speed, or three times with the Phased Array. Moving it to another city costs 2000 and takes a day.
- The logs name no address of yours. But a live trace needs only 63 seconds from a satellite and 90 from a place below it, whatever your route is.

### Jobs

| Job | From rating | Pays about | What to do |
|---|---|---|---|
| Listen in | Intermediate | 6500 | record what a satellite sends |
| Picture from above | Skilled | 14100 | photograph a place |
| Fetch a file | Skilled | 8400 | copy a file from a place without a cable |
| Falsify measurements | Skilled | 8800 | put another file in the place of the real one |
| Look away | Experienced | 18200 | one pass of a satellite must not see a place |
| Bring it down | Knowledgeable | 27000 | let a satellite burn up |

- There is always one in the list, and three at most. They take no place from other jobs.
- Each has enough passes before it is due, also over the stations and with SDR Tuner v1. You have 7 days.
- The client of your first job of each kind explains in three sentences how it is done.
- No surprises, races or traps in these jobs.

Not every satellite is on a list, and not every picture shows only the sea.

## Companies that remember

- Every ordinary company has an opinion of you, from -100 to 100. Banks, the government, Uplink, internet providers and the companies of the stories have none.
- Each has two partners and two rivals. In half of the jobs where one fits, the target is a rival of the client.
- A job done is +10, and +3 with the client's partners. A part of a contract is +5, the whole contract +10 more, and +5 with the partners. A job that failed or was given up is -15.
- A company that finds out that you broke in thinks 25 less of you, its partners 10 less, and its rivals 5 more. It can only know by a trace that reached you, or, if it is a company that takes legal action, by a suspicious log from which a trail still leads to you. Delete the logs, and it never knows.
- Opinions go back to 0 by 1 every 5 days.
- From 20 a company is friendly and pays 5% more. From 50 it trusts you, pays 10% more and offers more contracts. From -20 it distrusts you and pays nothing in advance. From -50 it is hostile and does not hire you.
- As soon as three companies like you, 4 of 10 new jobs come from such companies.
- A hostile company may strike back, from rating Confident on, at most once in 14 days. It writes to you first, a day before.
- Blacklist: for 10 days its partners and their partners do not hire you and think 15 less of you. Delete the file `blacklist_` with your handle on its internal server, and that is over at once.
- Bounty: it pays your rival to be faster. Your next job that allows it is a race.
- The button "Relations" on your status page shows who is not neutral, and the partners and rivals that you know of. The page of a company names its partners.

### Reputation

- The Neuromancer rating counts now. One company in five is honourable and one in five is ruthless, its page says which.
- From Indiscriminate down ruthless companies pay 10% more, from Single minded up honourable ones do.
- From Sociopathic down honourable companies do not hire you, from Activist up ruthless ones do not.
- Private offers: from rating Confident on, a company that likes your reputation writes about every 10 days. The job pays 25% more. Answer within 5 days to accept.
- All bonuses together are never more than 25%.

## The rival

- At rating Confident another agent writes to you. Their rating stays close to yours, and the ranking of Uplink has them too.
- They take jobs that have been in the list for a week. The list shows who has taken a job.
- Races: for one job in ten they bet that they are faster. Ignore it, and nothing happens. Answer, and you have 48 to 72 hours. If you win, they pay you 20% more. If you lose, the job is theirs and your rating stays as it is.
- Notes: on some servers they were there before you and left a file for the File Viewer.
- They can become an enemy or an ally. An enemy talks about you or takes a job from you, at most every 20 days. An ally does not race, and has a tip every 10 days.
- Sometimes they need help, and remember who gave it.
- They can go to jail like any other agent, and they will know if it was you. After the second time they are gone, and somebody else may turn up 60 days later.

## You are the target

From rating Skilled on, whoever does not like you can do more than talk. Uplink explains it in a mail, and nothing of it
begins in the 10 days after that.

- Only one thing at a time. You always get a warning, 2 to 6 days before (a day before a blacklist or a bounty), and at least 12 quiet days follow. Nothing begins during a story, a race, or shortly before one of your jobs has to be done.
- It is more likely when companies are hostile to you or the rival is your enemy. Without enemies it happens about every 50 days, with several about every 30.
- None of it ends a career: no gateway is lost, nobody is arrested, and no program that you need for a job is taken.
- Option "How often companies and their agents act against you": normal, rare or off. "Off" stops framing, break-ins and traps. Blacklists, bounties and the rival stay.

### Framing

- Somebody writes a false line into your criminal record. You have six days to remove it. The Record Monitor tells you at once, a friend after two days. Later you pay a tenth of your credits, at most 5000.
- Or your address is in the logs of a company that likes you. Its administrator writes to you. Delete or change the log within four days, or the company thinks 25 less of you and its partners 10 less.
- It only happens to somebody who owns the tools to repair it.

### Break-ins

- From rating Experienced on. A mail names the day, give or take one.
- A thief comes while your line is free, and a window shows what they do. "Cut the line" always works, and then nothing is taken, but you cannot connect for 12 hours.
- They copy up to two files that you have stolen, and the owners think 10 less of you. If there are none, they delete one small program that you can buy again, for example Defrag or Ping.
- PC Secure shows more: who is there, a lock, and switches for PC Firewall, PC Vault and PC TraceBack. When PC TraceBack is done, you know name and address of the thief and can cut the line.

### Traps

- A job in the list can come from an enemy with a made-up name. It pays 30 to 50% more than usual, InterNIC does not know the client, Traceroute shows red lines, and Long Ear names who is behind it.
- Giving it back costs nothing. Whoever does the work is never paid.
- Whoever is caught on that server gets a line in the criminal record, and the enemy thinks 25 less of them. There is no fine and no police.
- The order for the trap lies on the same server. Get it and get out, and you have a proof.

### Fake servers

- Their names are almost right, and InterNIC does not know them. They trace you from the first second, but Trace Tracker and map show it only from the half on.
- If the address in a job belongs to one and it catches you, only your line is cut. The client writes the right address and pays 20% more, also if you find the right server yourself.

### Who was it?

- Every framing, and every break-in that you do not cut off, leaves a trail for 12 days: from log to log over 2 to 4 servers to the computer of an agent. One log on the way may have to be restored.
- The order lies there, encrypted. Read it with the File Viewer and it names the company. Then you can publish it (they leave you alone for 120 days), sell it to a rival of theirs for one and a half jobs, or make peace.
- An order is worth something for 30 days, and only once.

### Companies on alert

- From rating Skilled on, a company that notices three hacks of yours within 30 days is on alert for 21 days: every security system is one level higher (up to 5), and in one of three visits the administrator logs in.
- The page of a job says "The target is on alert.", and new jobs against it pay 10% more.
- At most three companies at once, and none that is the target of a job you already have. Delete your logs, and it never happens.

## Files with texts

- The File Viewer also shows pictures and recordings from satellites.
- It shows what is in a file: mails, memos, lists and accounts of the company. The file of a job is about that job. So are a file you plant for a client, the files on a server that a client wants as a whole, and those of places without a cable.
- Encrypted and compressed files show only signs.
- One file in eight says something useful, for example a login. "Copy to notes" writes it into the Notepad.

## Prototypes

Six programs that nobody sells. Two of them at most are somewhere in the world at the same time, encrypted, on a
server of a technology company or, once you own an SDR Tuner, in a place without a cable. Friends, allies, notes and files tell you which company. If you lose one with your
gateway, it can be found again after 60 days.

| Program | Size | From rating | What it does |
|---|---|---|---|
| Night Shift | 2 | Confident | no administrator logs in while it runs |
| Magpie | 3 | Intermediate | copies all files of a server, one after the other, until your storage is full |
| Long Ear | 2 | Intermediate | names the client and the target of a job before you accept it, and what both think of you |
| Mimic | 3 | Skilled | writes the name of another company into the log of a connection. The victim blames them, it is in the news, and the two are rivals for 60 days |
| Deep Freeze | 4 | Experienced | stops a trace for 20 seconds, once per connection |
| Skeleton Key | 5 | Knowledgeable | opens the lock on the screen at once, whatever kind it is. It breaks after three uses. At the login of a bank, type the number of an account first |

## Stories

The plot of ARC and Arunmor from 1.55 is still there.

- The Nagi story, first act: a former Uplink agent is dead. From rating Uber-Skilled on, Uplink asks you to find three files. Advance 35000, then 40000, 75000 and 100000. A mistake can cost the gateway.
- The Nagi story, second act: you build the library and it moves into your gateway. In the end you decide whether Uplink (150000) or Marie Gunsolus (40000) learns the truth. Afterwards traces can be a fifth slower.
- The medicine story: from rating Skilled on, a doctor and a drug company both want your help. You work for one of them. Two ends, only in new worlds.
- Darwinia: watch the islands with the Darwin Monitor and send squads and engineers. They can also be infected or destroyed, with awards and serious results.
- New special awards: "Where Angels Dare", "Digital Genocide????" and "The Great War????".

## Interface

- New buttons in the bar below: Connection Manager, Notepad, Mission List, Mail Archive, Keymapper.
- Notepad: notes with a title. They can be posted as an icon or detached as a small window.
- Mission List: sort by arrival, computer or due date.
- Mail Archive: a list of all mails, with a scroll bar.
- Connection Manager: all links on one side, the route on the other, a filter for each, save and load, and a phone keypad.
- Saved route: a switch above your list of links. When it is on, one click on a link connects you over the route that you have saved on the world map or in the Connection Manager. It shows how many computers of that route are running.
- Links can be marked in a colour of your choice. Links from missions and mails are marked in green.
- PC Force: for a personal computer or a company's gateway, lifting or access control server it shows the owner, the addresses and four coded passwords. Each cracked password lets you put in the next screen: login, main menu, admin menu, console. All but the first need their own program in your storage. The admin one also shows the owner's bank account.
- PC Secure and Terminal Server: the last two grey buttons of the bar work, see "You are the target".
- PC Control: lists the computers with a backdoor, a Packet Sniffer, a false page or a Record Monitor of yours, how long they have been there, what has been collected and how high the suspicion is. A click connects you by the route you have saved. The button comes with your first Backdoor, Packet Sniffer, DNS Poisoner or Record Monitor.
- Biometrics: lists your copied eyes, printed eyes and recorded voices, with name, face and the days they are still good for. A click gives them to the Retina Printer or the Voice Analyser. The button comes with the first of these two programs.
- Music List: the songs, previous, next, stop and volume.
- Administration Panel: shows what uses RAM, switches system and HUD upgrades off and on, chooses the task of each gateway, and opens your own logs and console. "Counter Measures" lists what protects each gateway.
- Task manager: buttons for the lowest and highest priority and for stopping a program.
- The software menu and the shops have more groups, for example disablers and PC tools.
- Options for each screen size that your system has. 1.55 had a fixed list.
- Options for vsync, sound effects, volume, random music, mission kinds and more missions at the start.
- World map: hold the left button on a free place and move the map with the mouse. The wheel zooms to the place under the pointer. The edges and buttons work as before.
- Local networks: move the map the same way. The wheel moves it up and down, with Shift left and right.
- Right mouse button on a file or a log: a menu with what your programs can do with it, for example Copy, Delete, Decrypt or View. It starts the newest version you have. A program from this menu closes when it is done, only the File Viewer stays open.
- SYS AnalyserLink: with an empty hand, a click on a system in the Connection Analyser starts your best Bypass for it, or your best Disable if you have no Bypass. You still start the Disable yourself. It does not tell you the level of the system.
- The random route on the world map goes over InterNIC first and keeps your target at the end, like the one in the Connection Manager.
- Three world maps instead of two. The new one is finer and is the standard.
- Eight more pieces of music and a playlist. Your own music comes from the folder `music` beside your saved agents, as OGG, XM, IT, S3M, MOD or UNI files. The music list names the musician, and the tip of a song its licence.
- IRC: server, port, channel and names are saved. More commands, for example /nick and /msg.
- Task Scheduler: a small window beside the CPU usage shows the processor as a field of cells, every program has as many as it gets of the time. A wave runs over it when a program starts or closes. What you set by hand stays until you start the next program, and programs that only have to be there, like the Trace Tracker and the bypassers, are never chosen.

### Keyboard

- Keymapper: put a program, a screen, the world map, a computer's address, a screenshot or the end of the game on F1 to F12, or on Ctrl or Alt with a letter, also with Shift.
- F10 opens the Notepad while a diary is written (see "Saved games and systems").
- F9 (screenshot) and F12 (end the game) can be changed. The key left of 1 no longer makes a screenshot.
- Tab and Shift+Tab go to the next and the last text field.
- Digits, dot and minus dial in the Connection Manager.

## World

- The game starts on 24 March 2020 instead of 2010.
- 120 companies instead of 30, and 13 more with software or internet.
- 100 men and 100 women instead of 50 men, and 50 rival agents instead of 30.
- 60 more faces of adults, 32 men and 28 women. The same face now belongs to two or three people of a new world instead of four to six, and fits the age.
- All other faces that are not Uplink's are new too, and so are the icons, locks, logos, fingerprints, eyes and world maps. Computers stand where the real cities are.
- Companies are bigger: size 50 on average instead of 20.
- 16 cities for your gateway instead of 8. New: Buenos Aires, Brasilia, Cape Town, Cairo, Kuala Lumpur, Geneva, Lima, Beijing.
- First names: 1218 for men and 3944 for women, instead of 27 for men.
- About 980 surnames instead of 235, about 210 names of agents instead of 56, and about 100 more parts of company names.
- Every address is one that a public server could really have. 1.55 had addresses such as 234.773.0.666.
- People have mail addresses, and phone numbers are places of their own.
- Computers look through their logs about every four hours and not every eight, so a log that you forget is found sooner.
- You cannot route through a phone, a gateway of an agent or a computer that is down.
- New agents start with the rating Novice instead of Registered.
- Bigger companies than before are content with a warning or a fine: up to size 10 and 24 instead of 5 and 12.
- Spam: from rating Novice on about every ten days. One in four has a file that looks like a tool. Uplink warns you before the first.
- Three kinds of virus hide in such files. One fills your storage, one deletes files, one only shows a message.

## Saved games and systems

- A saved game stays small. After a busy year it has less than 6 MB: old logs, news and files that nobody needs are removed.
- Diary: make a folder `diary` beside the folder `users` with the saved agents, and the game writes there what happens: jobs, money, visits, mails, opinions. Notes that you post in the Notepad get in too. Once a week a copy of the saved agent joins them. Everything stays on your computer. Without the folder nothing is written.
- Agents are saved as databases. Agents of Uplink 1.55 cannot be continued.
- The company Iron Meridian had another name until 1.3. A saved game gets the new one when you load it. From then on older versions of the mod cannot load it, so a copy stays beside it, with `.bak` at the end.
- A damaged saved game loses only what is damaged.
- A game that stops while it saves keeps the last save.
- Systems: Windows 10 from May 2019 on, macOS 11 or newer on Apple and Intel processors, 64-bit Linux with OpenGL.
- You need your own copy of Uplink from Steam or GOG. The mod has its own folder for saved games and leaves Uplink as it is.

## Repaired bugs of Uplink

- The Log Modifier 2.0 can write a new log into an empty line, as the shop says. In 1.55 it refuses.
- The mission "Take me to your leader" is only done when Arunmor was really infected. In 1.55 it always counts as done.
- You also win with Arunmor when everything was cured before ARC is raided.
- The test mission "Maiden flight" counts even if the computer runs again before you report.
- A smaller gateway takes away only the security items that do not fit. In 1.55 it can take nearly all.
- The news about a destroyed computer no longer says that the data was saved and is lost for good.
- The mail with a file to plant tells you about the firewall, which is what stops you. It used to name the proxy.
- The window of a mission shows the name of the job on Linux too.
- The game no longer ends when the computer of one of your jobs is gone, or when you quit while the phone is dialling.
- A record that you have on the screen stays the same person. When somebody new came into that database meanwhile, a change or a copy could hit the next one in the list.
- Other agents who cover their tracks no longer leave a damaged log behind.
- Changes in a note are saved.
- A transfer job never names the same bank twice.
- A job that asks for a number only counts when the number stands alone in your mail. A 0 in any other number was enough.
- Files that you put on a backup server yourself no longer count as a backup of the company.
- The news about a saved computer names the backup it came from.
- When the game ends because of an unpaid fine, it says so.
- Two logs that point at each other no longer stop the game.
- The contact page refuses a job to trace yourself, as the list of jobs does.
- Trace Tracker and Voice Analyser stand still while the game is paused.
- A file that you deleted while a sentry was running comes back when you disconnect, also when you switch the sentry off in between. It could stay invisible, and the job could not be finished.
- On the zoomed world map the names stay beside their computers.
