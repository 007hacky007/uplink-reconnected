# Known bugs

Bugs that are still in the game. Most of them are small, and many can only be noticed in the
source. Whoever repairs one can take it off this list. [CHANGES.md](CHANGES.md) has what was repaired.

## What a player can notice

- **Dead ends.** Some entries on personal computers do nothing.

## In the source

- **Leap years.** `Date::DaysThisMonth` and `Date::DaysLastMonth` treat every
  year divisible by 100 as a normal year. 2000 and 2400 are leap years, so
  their February is one day short. Effect in play: none unless the game date
  reaches one of those years.
- **Freed name read when highlights are cleared.** `EclSuperUnHighlightAll`
  passes the names stored in the tree of highlighted buttons to
  `EclSuperUnHighlight`, which erases the entry, and with it the name, and then
  uses the name to find the button to remove. The highlight can stay on screen.
- **Two visibility checks that are never used.** `IRCInterface::IsVisible` and
  `UplinkAgentList::IsInterfaceVisible` differ from their base class in `const`,
  so they do not override it. Code that asks through the base class gets the
  base class's answer.
- **Zero cannot be stored in a list of numbers.** `InsertItem` for a
  `DArray <int>` asserts that the number is not 0.
- **Keys of nested trees leak.** `InsertItem` and `RemoveItem` for a tree of
  trees never free the combined key they build.
- **Locks that protect nothing between files.** `eventmutex` is declared
  `static` in a header, so each of the event files gets its own copy. Saving an
  event and running the scheduler use different locks.
- **Bank logs that hide a transfer.** `BankAccount::HasTransferOccured` asks
  for the original of a changed log with a rating of 1, which is never enough,
  so it reads the changed log. In its second loop it asks the source account
  for logs of the target account.
- **Five gateways are expected.** `Agent::ChangeGatewayStatusMask` changes
  gateways 0 to 4 and uses them without checking that the agent has so many.
- **Lost Darwinians are counted wrong.** When an island of Darwinia is deleted,
  `Darwinia::SetStatus` adds its green Darwinians to the lost souls twice and
  leaves out the red ones.
- **Destroying or infecting Darwinia may not be saved.** `DestroyDarwinia` and
  `TriggerVirus` mark the mission as completed in the plot generator, but do
  not mark the plot generator as changed.
- **A second mail reader is created.** When a saved game has no "Clair
  Patterson", `World::Load` creates that person and loses the placeholder it
  made at the start, which stays the reader of mail loaded until then.
- **The game stops after it deletes an old options file.** `TFileSysDelete`
  returns 0 when it worked, but `Options::Load` takes 0 as a failure. When the
  options cannot be patched, it deletes the file and then stops the game with
  "not patched and can't remove". The next start makes a new file.
- **The lost reason is freed the wrong way.** `GameObituary::Recover` makes the
  text with `strdup`, and the destructor frees it with `delete []`.
- **Temporary places on the world map leave gaps.** Removing one leaves an
  empty slot in the list, but `WorldMapLayout` only looks at as many slots as
  there are places left. The last places can miss the update of their colour,
  and temporary ones can stay on the map.
- **Pictures lose memory or free it twice.** An `Image` made from an SDL surface
  points into the pixels of that surface. Its destructor and `FlipAroundH`
  free those pixels, and SDL frees them again with the surface. `Scale` drops
  the old pixels without freeing them when there is no surface.
- **Garbled button texts are never freed.** `AseCrypt` returns a new copy of
  the text, and nothing that calls it deletes the copy.
- **A button is skipped when another one is removed.**
  `InterfaceScreen::RemoveButton` goes on with the next number after a removal,
  so it never looks at the button that moved into the free place. Only two
  buttons with the same name would show it.
- **The cheat buttons stop the game.** In this build every cheat ends with "Did
  you hack the EXE? Get lost." The screen itself is still there.

- **Old contents of a file are never freed.** `Data::SetDetails` replaces the
  text of a file without deleting the one before. It only costs memory.
- **A missing font file stops the game.** `GciLoadTrueTypeFont` does not check
  that the file was found in the data before it uses its contents.
- **Archives with more than 16384 files.** `UncompressedArchive::AllocNewFile`
  gives nothing for a file above that number, and `ExtractArchive` uses the
  result without a check.
- **The start of a name is enough to retire an agent.** `RetireAgentClick`
  compares only as many letters as were typed, so "Jo" finds "John.db" and
  the question names "Jo".
- **One byte too many.** `NetworkOptionsInterface::Update` tells `strncat` the
  whole free space of its buffer. With a very long list the closing zero lands
  behind the end.
- **Black is not a colour.** The link options read the saved colour again when
  red, green and blue are all 0, so a black preview is gone the next time.
- **Programs that start with h or a digit.** The key mapper takes a text that
  starts with `h` for a button of the HUD and one that starts with a digit for
  an address. Any other program with such a name is looked up in the wrong
  place.
- **The wrong texture is deleted.** `Image::~Image` and `Image::Release` pass the
  address of a variable that was never set to `glDeleteTextures`. Whatever number
  is on the stack is deleted, which can be the texture of another picture, and the
  picture's own texture stays in memory.
- **Nobody is born on 29 February.** `Person::SetVitals` picks a day up to 29 in a
  leap year, and then a day up to 28 replaces it at once.
- **Looking for a provider loses memory.** `WorldGenerator::GetISP` frees its list of
  companies only when it finds no provider.
- **A computer is used before it is checked.** `GeneratePublicNameServerRecord`
  compares the name of the owner first and only then asks whether there is a
  computer at all.
- **The copy on the gateway ends up in the wrong place.** For a mission to destroy
  all files, `Generate_DestroyAllFiles` looks up the gateway of the target, but puts
  the second copy of the files into the target itself.
- **Missions are lost from memory.** `Generate_ChangeData_DNSRecord` makes the mission
  first and forgets it when it finds no record. `GenerateTierMissionType` does not free
  its table of counts when it decides early.
- **Damaged files count as encrypted.** `Generate_StealAllFiles` stores a negative
  encryption level as 7, because it is read as a large number.
- **Two missing or misplaced words.** The text about a stolen personal file has
  "requestedand", and the one about a closed account "closed,It".

## Terra, the library of files and network
- **A file name can be an address.** `TIOGetFile` loads anything that starts
  like `http://` from the network, without encryption and without a check of the
  address or of who answers. In the game only `LanGenerator::LoadLAN` calls it,
  with names of files that `WorldGenerator::LoadDynamics` found on the disk.
- **An answer of the network is trusted.** `THTTPParseMessage` takes the length
  that the server states. A first line without a space stops the program, and
  more data in the first block than the stated length is copied past the end.
- **The text of an IPv6 address is wrong.** `TSocketConnect` reads it at the
  place where an IPv4 address is.
- **Refresh rates get lost.** `TScreensGetInf` moves half of the list when it
  puts a refresh rate into the middle, because it counts entries as bytes.
- **Asking whether a file is read-only writes into it.** `TFileSysIsReadOnly`
  writes the first character again. In an empty file it writes a zero.
- **No screens without a refresh rate.** `TScreensGetInf` gives up and returns
  nothing when the current mode of a screen has no refresh rate, as virtual
  screens do. The game throws the result away, so nothing is seen of it.

## Remote screens

- **Screens that call themselves hidden.** The screens of the name server, the telephone
  database, the gateway shop and the two light puzzles declare `IsVisible` without `const`.
  It does not replace the function of the base class, which always answers no.
- **A screen that does not exist.** Page 9 of InterNIC, "Render 3D", has the kind 43. No
  interface has this number, so the game would stop if somebody opened it. No menu
  leads to it.
- **No smileys in the chat window.** Its pictures are loaded, but the functions that
  should draw them are empty. When the window closes, the list of the pictures is
  emptied before they are deleted, so their memory is lost (`IRCInterface::Remove`).
- **Lost memory in the chat.** The replies JOIN and KICK never free their lower case
  copies of the names.
- **Difficulty of a trace.** `Connection::connectionTraceDifficulty` looks for computers
  by their address in the list that is sorted by name, so it would stop the game with an
  assertion. Nothing calls it.
- **A LAN file without XPOS.** `LanGenerator::LoadLAN` marks the entry YPOS with the
  number 10 where 16 was meant. So a file that leaves out the place of the company is
  called invalid, although the code after it would choose one.
- **Log servers of a LAN.** `LanGenerator::GenerateLogServer` passes on 0 and not its
  own level of security, so their password is always a hard one until the game is loaded
  again.
- **Any access code is accepted.** `LoginInterface::ProceedClick` never looks at the
  code that the player typed, only at the name.
- **Three rules for the rank never apply.** When the player is not among the ten best
  agents, `RankingScreenInterface::Create` makes the shown rank worse, so that the world
  looks bigger. Only the rule for ratings 1 and 2 works. The other three ask for a
  rating below 4 and above 5, below 8 and above 9, and below 12 and above 12.
- **A short news story is read past its end.** `NewsScreenInterface::DrawNewsButton`
  copies 255 characters when the story has no line break, even when it is shorter than
  that.
- **The account screen stops the game if the login is not an account.** An assert asks
  for the account, the lines below it that write "Unknown" are never used.
  (`AccountScreenInterface::Create`)
- **One conviction does not stop a release from prison.** The convictions are counted by
  the ends of lines between them, so a person with exactly one counts as clean and can
  be released. A conviction for hacking ends with a line end itself and does count. (`CriminalScreenInterface::ArrestClick`)
- **The list of mails can jump.** The rows are drawn from 110 downwards, rows added
  later from 95, and the two places compute a different number of rows.
  (`MailScreenInterface::Create`, `Update`)
- **The hash of a file is not the hash of its content.** The functions that take a file
  hash the first nine bytes of the structure in memory. (`getMd2Hash`, `getMd5Hash` with
  `FILE *`)
- **The console repeats itself when a computer without a lifting server has lost its
  system.** A shutdown says "ERROR: Could not reach host." twice, for two lifting
  servers it does not have. (`ConsoleScreenInterface::RunCommand_SHUTDOWN`)
- **In the console of the own gateway, `run` looks in the wrong place.** `dir` and
  `delete` in the directory `usr` use the files of the gateway in use, but `run` looks
  for the program among the files of the computer with the address 127.0.0.1. In the
  same way `validate` checks the files of the gateway and then repairs those of the
  other computer. (`RunCommand_RUN`, `RunCommand_VALIDATE`)
- **`run` in the console repairs a broken program.** A program that is beyond repair
  only needs to be started to be whole again. (`ConsoleScreenInterface::RunCommand_RUN`)
- **The network map answers to the mouse where it shows nothing.** A system the player
  does not know yet is not drawn, but its tooltip "Access this system" appears when the
  mouse moves over its place, which gives the system away. (`LanInterface::LanSystemMouseMove`)
- **Network game: the hardware text is sent again every second.** The status window of a
  second computer should get the hardware text only after a change. The number that is
  stored leaves out the size of the RAM, the number it is compared with does not. The
  two are equal only by chance, so the text is sent on each update.
- **The first step of the tutorial about mails depends on one mail.**
  `Tutorial::RunTutorial1` looks only at the first mail. If the player has any other
  mail in front of the welcome message, the last part about mails is left out.
- **The Dictionary Hacker goes on after a bandwidth monitor has cut the line.** Its
  `Tick` ends the connection but tries the other words of the same turn, about 200, and
  builds the screen again for each of them.
- **The Darwin Monitor can name the wrong island.** The chosen island is remembered when
  the tool is closed, but the button always starts with "Garden" (`CreateInterface`).
  Squad and Engineer then go to the island that was chosen before.
- **The Voice Analyser goes on listening elsewhere.** While it records it takes every screen
  for the one of the phone, also after the player has gone to another one. (`VoiceAnalyser`)
- **The Voice Analyser loses memory.** `VoiceAnalyser::SetTarget` makes the new file
  first and forgets it when it does not fit into the gateway.
- **Three messages are misspelled.** "Unkown Status" when IP Lookup, IP Probe or Denial
  fail.
- **The Compressor says "Finished." when it did nothing.** That happens with a file of
  another computer that has a running Sentry.
- **Bouncing slows a mainframe's trace 32 times.** `Player::TimeToTrace` multiplies by
  the number of the kind of computer (32) and not by the factor 1.3 that is meant for it.
  It happens with every account on the way. Uplink 1.55 does the same, and players know
  it as the use of InterNIC, so it stays.

## More in the program itself

- **A file listed twice.** `ListDirectory` skips one entry after it removes a
  double name, so a name that is there three times can be listed twice.
- **Dialling restarts.** The destructor of `ConnectionInterface` starts to dial again
  when the number was still being dialled.
- **The wrong texture is prepared.** `opengl_setuptextures` makes a new
  texture and then binds texture 1 instead of the new one.
- **A key taken for Shift.** With Control and Alt held down, key 15 (O)
  sets the flag for Shift instead of running a shortcut.
- **Two password checks.** `ScriptLibrary::Script33` asks for a password twice.
  The second message can never appear.
- **The file catalogue loses memory.** `FileCatalogue::Reset` clears the list
  without freeing the names, and `Tick` frees only the list of a loaded
  catalogue, not its text.
- **Half of an index is not set.** `FileCatalogue::DrawItem` and `RemoveClick`
  read a number with `%d` into a 64 bit variable that was never set. It works
  as long as the upper half happens to be 0.
- **The folder of a screenshot is lost.** The name of the file is written with
  `snprintf` into the same buffer it is read from. What comes out depends on
  the C library.
- **A button that does not exist.** `EclSelectButton` looks a button up and
  uses it without checking that it was found.
- **A list is not freed.** `EclSuperUnHighlightAll` makes a list of the
  highlighted buttons each time and never deletes it.
- **The kill button counts places, not programs.** `SvbRemoveTask` takes the
  place in the list when it is told to spare Revelation, and the number of the
  program otherwise. It does not check that the place exists before it reads
  the name.
- **The drop down menu loses memory.** `DropDownMenu` frees its items but not
  their texts, both when an item is removed and when the menu is.
- **Names with a space in a drop down menu.** The menu finds itself again with
  `%s` from the name of a button. A name with a space, or one of 64 characters
  and more, does not work.
- **Two kinds of servers with a wrong name.** `NameGenerator` calls a session key
  server "LAN Dial Up access" and a log server "Isolation Bridge", the names of a
  modem and of a bridge.
- **The names of internet providers can run out.** Every provider removes its name
  from the list, and `GenerateISPName` does not load the list again. An empty list
  gives a name made of a null pointer.

## Time and events

- **The session key is looked up by the wrong number.**
  `Computer::CheckForSecurityBreaches` passes the kind "session key" (8) to
  `Security::GetSystem`, which expects a place in the list. A computer has to have
  a ninth system before its level changes, whatever kind that system is.
- **Two agents are taken for granted.** The second scene of the plot takes the two
  best agents without checking that there are two. With fewer it reads a name
  through a null pointer.
- **Spam loses memory.** The address and every line of the mails are never freed.
- **The first tile is forgotten.** The solver of the light puzzle keeps the tiles to
  look at in a list that ends with a 0, and 0 is also the number of the first tile.
  It still finds a solution, only not always the way it wanted to.
- **Lost memory.** `Person::Update` never frees
  the two lists of access codes it makes for a finished mission.
- **A mission is skipped.** After a finished mission is taken off the player's list,
  `Person::Update` goes on with the next number and misses the one that moved up.
- **The chaos button of the world map loses memory.** `WorldMapInterface::RandomClick`
  makes its own list of the known computers for each click and never frees it.
- **Scrolling the mailbox redraws the wrong rows.** `InboxInterface::ScrollChange` marks
  the rows of the mission list as changed instead of those of the mailbox. The mailbox
  shows the new place only at its next regular update.
