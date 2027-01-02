"""A player registers, leaves and comes back. The steps are clicked by a test build."""

import re
import shutil
import sqlite3
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

import pytest

from modtools import drive
from modtools.inputs import public_root, workspace
from modtools.link import link_tree
from modtools.run import FOLDER, MARKER, run_program

TREE = workspace() / "private/uplink"

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("play"),  # the later tests need the agent of the first one
]
NO_SCREEN = "SDL: Couldn't open X11 display"  # half of the time with an old image, see container/run/start.sh
USERS = ".uplink-reconnected/users"

FORM = """
wait messagescreen_click *
pause 2000
click messagescreen_click *
wait menuscreentext 1 *
pause 500
click menuscreentext 1 *
pause 1500
click continue *
pause 1500
"""
SEND = "pause 500\nclick continue *\npause 2500\n"
REFUSED = SEND + "text msgbox_text\nclick msgbox_close\ngone msgbox_text\n"
DESKTOP = """
click nearestgateway_location*
pause 1500
click continue *
wait hud_mainmenu
wait okbutton *
click okbutton *
pause 1000
"""
LOOK = """
click hud_memory
pause 1200
text memory_capacity
click hud_finance
pause 1500
text finance_balance
text finance_account 0
click hud_hardware
pause 1200
text hw_cpu
text hw_ram
text hw_memory
click hud_inbox
pause 1200
click inbox_message 0
pause 2500
text email_from
text email_subject
click hud_note 0
pause 2500
text notepad_name
text notepad_body box
"""
NOTE = """
click hud_notepad
pause 800
click notepad_name
type Shopping
click notepad_body box
type Buy a faster modem
pause 400
click notepad_send
pause 1200
"""
LEAVE = "click hud_mainmenu\nwait userid_proceed\npause 1000\nbuttons\nquit\n"


def fill(name="", real="", first="", second=""):
    fields = zip(("nametext", "realtext", "passwordtext", "passwordtext2"), (name, real, first, second))
    return "".join(f"click {field} *\ntype {text}\n" for field, text in fields if text)


# The name server screen of these is not recovered yet, by the last part of their name
# No computer has the screen of Faith, the other two are not finished
# The pages of a satellite need a link to it, test_satellitecontrols.py opens them
NOT_SHOWN = ("FaithScreen", "NameServerScreen", "PhoneScreen", "SatelliteScreen")
NOT_YET = ("InterNIC", "International Telephone Database", "Name Server")
ENTER = """
wait userid_proceed
click username 0
pause 500
click userid_code
type trinity
click userid_proceed
wait hud_mainmenu
wait okbutton *
click okbutton *
pause 1000
"""


MENU = "wait menuscreentext 3 *\npause 2500\n"
SIGN_IN = """
click useridscreen_code 0
pause 800
click useridscreen_proceed
"""


SHELF = 37  # rows of the shop that fit on the screen


def offset(name):
    """How far the shop has to be scrolled until the program stands in the last row."""
    text = (TREE / "uplink/src/game/data/data.cpp").read_text(encoding="latin-1")
    listed = text[text.index("SOFTWARE_UPGRADES [] = {") : text.index("int const NUM_STARTINGSOFTWAREUPGRADES")]
    names = list(dict.fromkeys(re.findall(r'^\t{7}"([^"\n]+)",', listed, re.MULTILINE)))
    return max(0, names.index(name) - SHELF + 1), names.index(name)


def buy(name, details="", after=None):
    """The program that was bought before in the same visit says how far the list is scrolled already."""
    scrolled = offset(after)[0] if after else 0
    needed, place = max(offset(name)[0], scrolled), offset(name)[1]
    return (
        "click scrolldown swsales_scroll\n" * (needed - scrolled)
        + f"click SWsale {place - needed}\npause 800\n{details}text swsales_details\nclick swsales_accept\npause 1000\n"
    )


def day(mission):
    """The shop, the bank, the news and the missions. A mission adds an address to the list."""
    return f"""
{ENTER}
click linksscreen_link 2
{SIGN_IN}{MENU}
click menuscreentext 2 *
pause 3500
{buy("Password_Breaker")}pause 1500
click swsales_exit
{MENU}
click worldmap_connect
click disconnectedscreen_click*
pause 2500
click linksscreen_link 3
{MENU}
click menuscreentext 2 *
pause 2500
{SIGN_IN}{MENU}
text menuscreentext 0 *
click menuscreentext 0 *
pause 3500
text accountscreen_accountname
text accountscreen_balance
click worldmap_connect
click disconnectedscreen_click*
pause 2500
click linksscreen_link 2
{SIGN_IN}{MENU}
click menuscreentext 0 *
pause 3500
click news_story 0
pause 1500
text news_details box
click news_exit
{MENU}
click menuscreentext 1 *
pause 3500
click BBmessage {mission}
pause 1000
text bbs_details
click bbs_accept
pause 3000
click worldmap_connect
click disconnectedscreen_click*
pause 2500
{LEAVE}"""


def login(code):
    return f"""
wait userid_proceed
click username 0
pause 500
text userid_name
click userid_code
type {code}
click userid_proceed
wait hud_mainmenu
wait okbutton *
click okbutton *
pause 1000
{LOOK}{LEAVE}"""


LONG_NAME = "n" * 70
LONG_REAL = "Trinity " + "r" * 140
LONG_CODE = "c" * 40
SCRIPTS = {
    "registers": FORM + fill("neo", "Thomas Anderson", "trinity", "trinity")
    + SEND + DESKTOP + NOTE + LOOK + LEAVE,
    "refused": FORM
    + "click nametext *\nkey escape\n" + REFUSED
    + fill("neo") + "click realtext *\nkey escape\n" + REFUSED
    + fill(real="Thomas Anderson") + "click passwordtext *\nkey escape\n" + REFUSED
    + fill(first="one", second="two") + REFUSED
    + "click passwordtext2 *\nkey escape\n" + fill(second="one")
    + "click nametext *\nkey escape\ntype a.b\n" + REFUSED
    + "buttons\nquit\n",
    "long": FORM + fill(LONG_NAME, LONG_REAL, LONG_CODE, LONG_CODE) + SEND + DESKTOP + LEAVE,
    "networks": FORM + "networks 50\nquit\n",
}


def play(folder, name, script, before=None):
    """What the driver reports, and the home directory after it."""
    program = folder / f"{name}-game"
    link_tree(workspace(), workspace() / "private/uplink", program, steps=drive.read(script))
    for attempt in range(6):
        out, home = folder / f"{name}-out{attempt}", folder / f"{name}-home{attempt}"
        if before:
            shutil.copytree(before, home)
        # The data file for tests has other pictures, or none
        shutil.copytree(public_root() / "port/data/graphics", home / FOLDER / "graphics", ignore=shutil.ignore_patterns("*.change"), dirs_exist_ok=True)
        (home / MARKER).touch()
        result = run_program(workspace(), program, out, home, seconds=1500)  # a tour takes 200, the tutorial 230, the longest 630 and in a busy suite more than 900
        if NO_SCREEN not in result.log:
            break
    else:
        pytest.fail("the virtual screen did not open six times in a row")
    log = result.log.replace("\r", "\n")
    assert "Not recovered yet" not in log and "Assertion failed" not in log
    assert "ERROR Screen" not in log  # from the check of the networks
    assert "has encountered an issue" not in log and "Driver: stuck" not in log
    assert "Driver: shows 127.0.0.1" not in log
    assert "Driver: done" in log and result.exit_code == 0
    return [line[8:] for line in log.splitlines() if line.startswith("Driver: ")], home


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("play")
    with ThreadPoolExecutor(3) as pool:
        started = {name: pool.submit(play, folder, name, script) for name, script in SCRIPTS.items()}
    return started, folder


def texts(report, button):
    start = f"text {button} = "
    return [line[len(start) :] for line in report if line.startswith(start)]


def windows(report):
    """What the memory, money, hardware, mail and note windows showed."""
    shown = [line for line in report if line.startswith("text ") and " = " in line]
    return [line for line in shown if not line.startswith("text userid_name")]


def rows(home, name, query):
    with sqlite3.connect(home / USERS / f"{name}.db") as database:
        return database.execute(query).fetchall()


def headlines_of(home):
    """What the news says. A new world has none in rare cases, and then no table for them."""
    tables = rows(home, "neo", "SELECT name FROM sqlite_master WHERE name = 'news'")
    return set(rows(home, "neo", "SELECT headline FROM news")) if tables else set()


def test_agent_registers(games):
    report, home = games[0]["registers"].result()
    assert [path.name for path in (home / USERS).iterdir()] == ["neo.db"]
    assert rows(home, "neo", "SELECT handle, realname FROM player") == [("neo", "Thomas Anderson")]
    account = "SELECT name, password, balance FROM bankaccount WHERE name = 'neo'"
    assert rows(home, "neo", account) == [("neo", "trinity", 3000)]
    assert rows(home, "neo", "SELECT count(*) FROM gateway WHERE companyname = 'PLAYER'") == [(1,)]
    shown = windows(report)
    assert len(shown) == 10
    assert texts(report, "email_subject") == ["Subject : Welcome to Uplink"]
    assert texts(report, "notepad_name") == ["Shopping"]
    assert texts(report, "notepad_body box") == ["Buy a faster modem"]
    assert "[username 0]" in report[-3]  # the agent can be chosen after leaving


@pytest.mark.parametrize("code", ["trinity", "wrong"])
def test_agent_logs_in_again(games, code):
    """The game never looks at the access code, see LoginInterface::ProceedClick."""
    before, home = games[0]["registers"].result()
    report, _ = play(games[1], f"again-{code}", login(code), home)
    assert texts(report, "userid_name") == ["neo"]
    # The windows show what the game has loaded, not what stands in the file.
    assert windows(report) == windows(before)


def test_wrong_entries_are_refused(games):
    report, home = games[0]["refused"].result()
    messages = texts(report, "msgbox_text")
    assert messages[:4] == [
        "Please enter your user name.",
        "Please enter your full name.",
        "Please enter a password.",
        "The two passwords must be identical",
    ]
    assert messages[4].startswith("Usernames cannot contain")
    assert not (home / USERS / "neo.db").exists()


def test_long_entries_are_cut(games):
    """A name has room for 63 characters, a real name for 127 and a password for 32."""
    _, home = games[0]["long"].result()
    name = LONG_NAME[:63]
    assert rows(home, name, "SELECT handle, realname FROM player") == [(name, LONG_REAL[:127])]
    account = f"SELECT password FROM bankaccount WHERE name = '{name}'"
    assert rows(home, name, account) == [(LONG_CODE[:32],)]


MISSIONS = "SELECT acceptrating, payment, description FROM mission WHERE sup_ref LIKE '%({})' ORDER BY id"
OFFERED, TAKEN = MISSIONS.format("company-uplink"), MISSIONS.format("player")
PROGRAMS = """
SELECT title FROM data JOIN gateway ON data.sup_ref = gateway.databank || '(databank)'
WHERE gateway.companyname = 'PLAYER'"""


# The event that gives a mission to another agent. The rows of the board below it would move up while a test clicks
NOBODY_ELSE = "DELETE FROM notification WHERE type = 6"


def test_player_uses_the_servers(games):
    """A program is paid and arrives, and a mission changes its owner."""
    home = shutil.copytree(games[0]["registers"].result()[1], games[1] / "day-before")
    with sqlite3.connect(home / USERS / "neo.db") as database:
        database.execute(NOBODY_ELSE)
    offered = rows(home, "neo", OFFERED)
    on_board = range(min(30, len(offered)))  # what is in sight without the scroll bar
    easiest = min(on_board, key=lambda row: offered[row][0])
    assert rows(home, "neo", TAKEN) == []
    assert ("Password_Breaker",) not in rows(home, "neo", PROGRAMS)

    report, after = play(games[1], "day", day(easiest), home)
    assert texts(report, "swsales_details")[0].startswith("PASSWORD BREAKER V1.0")
    assert ("Password_Breaker",) in rows(after, "neo", PROGRAMS)
    assert texts(report, "bbs_details")[0].startswith(f"Payment for this job is {offered[easiest][1]} credits. / ")
    assert rows(after, "neo", TAKEN) == [offered[easiest]]
    assert len(rows(after, "neo", OFFERED)) == len(offered) - 1
    assert len(texts(report, "news_details box")[0]) > 40 or not headlines_of(home)
    assert texts(report, "accountscreen_accountname") == ["neo"]
    assert "1500" in texts(report, "accountscreen_balance")[0]
    balance = "SELECT balance FROM bankaccount WHERE name = 'neo'"
    assert rows(after, "neo", balance) == [(1500,)]


def link(row):
    return f"click linksscreen_link {row}\n"


def choose(name):
    return f"wait menuscreentext * = {name}*\npause 1500\nclick menuscreentext * = {name}*\npause 1500\n"


def run(menu, name):
    """Start a program from the menu, the menu of its kind is opened first."""
    return (
        f"click hud_software\npause 800\nclick hud_swmenu * = {menu}*\npause 800\n"
        f"click hud_software * = {name}*\npause 500\n"
    )


CODE = "click useridscreen_code 0\npause 800\nclick useridscreen_proceed\n"
OFF = "click worldmap_connect\nclick disconnectedscreen_click*\npause 1500\n"
NEXT = "click tutorial_next *\n"


def told(*beginnings):
    """The texts of the tutorial that only want a click on Next."""
    return "".join(at(text) + NEXT for text in beginnings)


def at(text):
    return f"wait tutorial_text * = {text}*\n"


def spot(address):
    return f"click worldmap {address}*\npause 600\n"


SCREEN = (
    told("Welcome to the Uplink Tutorial", "First things first")
    + at("We're going to start by looking") + "click hud_keypad\n"
    + told("This screen shows the manual dialer", "Typically, you will rarely")
    + at("We will discuss how") + "click hud_notepad\n" + told("Using this interface")
    + at("Click on the flashing HARDWARE") + "click hud_hardware\n"
    + told("This screen shows the status", "In reality, the gateway", "At the moment your Gateway")
    + at("Click on the flashing STORAGE") + "click hud_memory\n"
    + told("This screen shows all of the files")
    + at("Click on the flashing PERSONAL") + "click hud_status\n"
    + told("This screen shows your official", "As your rating increases")
    + at("Click on the flashing FINANCE") + "click hud_finance\n" + told("Here you can see how much")
    + at("Click on the flashing MISSIONS") + "click hud_todo\n" + told("All the missions will be")
    + at("We will see more about") + "click hud_inbox\n"
    + told("All the emails you get", "To see the full content")
    + at("You can delete one anytime") + "click hud_keymap\n"
    + at("This interface allows you") + "click keymapper_key_title 5\n"
    + at("Now pick the interface") + "click hud_finance\n"
    + told("Now by pressing the key", "You can delete any hotkeys", "The big button to the left")
    + told("These boxes show", "These buttons can be used", "This column shows")
    + at("Bring up the Global") + "click worldmap_smallmap\n" + told("This screen allows you to set")
    + at("We'll come back here") + "click worldmap_close\n"
    + at("Open the email list again") + "click hud_inbox\npause 800\nclick inbox_message 0\n"
    + told("This is an email from Uplink", "That is the end of Tutorial One")
)
TEST_MACHINE, UPLINK = 0, 3  # their places in the list of links
FIRST_HACK = (
    "click tutorial_part2button *\n" + told("Welcome to Part 2")
    + at("Your first hack") + "click hud_todo\npause 800\nclick todo_message *\n"
    + told("You should read the description")
    + at("We're going to start") + link(TEST_MACHINE) + told("We're now dialed in")
    + at("Click on the 'Start") + "click messagescreen_click 1*\n"
    + told("This is a User ID", "In reality, you will") + at("In order to hack") + OFF
    + at("The best place to buy") + link(UPLINK) + told("Unlike most sites")
    + at("You can either type") + CODE + told("We're in.", "This computer system provides")
    + told("You can access Uplink") + at("We want to upgrade") + choose("Software")
    + told("This screen lists", "The first tool you") + at("Scroll down the list") + buy("Password_Breaker")
    + told("That software tool") + at("Disconnect from here") + OFF
    + link(TEST_MACHINE) + "click messagescreen_click 1*\n" + told("We want to run our")
    + at("Click on the software Run") + "click hud_software\npause 800\n"
    + at("Start your new Password") + "click hud_swmenu * = Crackers*\npause 800\n"
    + "click hud_software * = Password_Breaker*\n" + told("The Password Breaker is now")
    # Without a detour the trace always ends first, faster when the game runs faster
    + at("Click on the one of the text") + "click useridscreen_code\nclick hud_speed 2\n"
    + "wait disconnectedscreen_click*\nclick hud_speed 1\nclick disconnectedscreen_click*\n"
)
SECOND_HACK = (
    told("Oh dear.", "They noticed", "Because this is", "This tutorial will now")
    + told("The first thing we need") + at("Connect to the Uplink Internal") + link(UPLINK) + CODE
    + choose("Software") + told("Scroll down the list and click", "There are several Versions")
    + at("You can afford") + buy("Trace_Tracker", "click swsales_nextver\npause 500\n")
    + at("You've now bought") + run("Security", "Trace_Tracker")
    + told("The Trace Tracker is", "Having a warning", "We do this by")
    + at("First, disconnect") + OFF
    + at("Bring up the Global") + "click worldmap_smallmap\npause 1500\n"
    + told("We need to establish")
    + at("We build this connection") + spot("208.77.188.101")
    + at("Click on the location") + spot("128.185.0.1") + "pause 3500\n" + spot("128.185.0.8")
    + at("Finally, click on the") + spot("128.185.0.4") + told("We've now set up a long")
    + at("It will take the opponent") + "click worldmap_connect\n"
    + at("Bypass the opening") + "click messagescreen_click 1*\n"
    + at("Start the password breaker") + run("Crackers", "Password_Breaker")
    + at("Target the password box") + "click useridscreen_code\nwait useridscreen_code = rosebud\n"
    + "pause 200\nclick useridscreen_proceed\n" + told("The password has been broken")
    + at("If you recall") + choose("Access fileserver") + told("The file we have to steal")
    + at("Start the File Copier") + run("File Utilities", "File_Copier")
    + at("Target the file in question") + "click fileserverscreen_file 0\n"
    # The copier picks itself up when it is ready
    + at("The file is now being") + at("We've finished copying") + "click hud_memory\n"
    + at("Now click on a clear") + "click memory_block 5\n" + at("We've now got the file") + OFF
    + told("In a real-world hack", "Every time you log on", "These logs can be used")
    + at("Back to the mission") + "click hud_todo\n"
    # The file is already attached to the answer
    + at("Click on 'reply'") + "pause 1000\nclick mission_reply\npause 2000\n"
    + at("Now click on send") + "click sendmail_send\n"
    + told("The mission has now been", "It is congratulating you", "For real missions")
    + told("This one will inform", "You should now go to", "This is the end of Part2")
)
AGENT = (
    "click tutorial_part3button *\n" + told("Welcome to Part 3")
    + at("The Uplink Internal Services") + link(UPLINK) + at("Log in with your") + CODE
    + at("Uplink maintains a list") + choose("Mission")
    + told("You should see a few", "You can use these buttons", "Each time you")
    + told("As your rating goes", "In addition", "You may find", "Each mission as", "The time limit")
    + at("Exit out from the Mission") + "click bbs_exit\n" + told("Uplink Corporation maintains")
    + at("Select 'Help'") + choose("Help") + told("As you attempt more", "All of the information")
    + told("You may learn", "This is not the only") + at("Exit out from the Help")
    + choose("Main Menu") + told("Once you are working", "You may need faster")
    + at("Select 'Gateway Upgrades'") + choose("Gateway") + "wait changegateway_buy\n"
    + told("This screen shows all", "After a few missions", "Uplink Corporation does not")
    + told("If you are traced", "This means you'll", "Later gateways have", "If you destroy your")
    + told("This is the end of Tutorial 3") + "wait tutorial_part1button *\n"
)


def test_tutorial_can_be_finished(games):
    """All three parts, with the first hack. The player is caught once and does it better then."""
    _, home = games[0]["registers"].result()
    assert rows(home, "neo", TAKEN) == []
    apart = games[1] / "apart-home"
    shutil.copytree(home, apart)
    with sqlite3.connect(apart / USERS / "neo.db") as database:
        # Places lie on top of each other in some worlds, then nobody can click them on the map
        for ip, x in ("208.77.188.101", 60), ("128.185.0.1", 120), ("128.185.0.8", 450), ("128.185.0.4", 520):
            moved = database.execute("UPDATE vlocation SET x = ?, y = 300 WHERE ip = ?", [x, ip])
            assert moved.rowcount == 1
    script = ENTER + run("Other", "Tutorial") + SCREEN + FIRST_HACK + SECOND_HACK + AGENT + OFF + LEAVE
    report, after = play(games[1], "tutorial", script, apart)
    bought = [text.split(" / ")[0] for text in texts(report, "swsales_details")]
    assert bought == ["PASSWORD BREAKER V1.0", "TRACE TRACKER V2.0"]
    assert {("Password_Breaker",), ("Trace_Tracker",), ("Uplink test data",)} <= set(rows(after, "neo", PROGRAMS))
    assert rows(after, "neo", TAKEN) == []
    assert rows(after, "neo", "SELECT count(*) FROM message WHERE subject = 'Mission completed'") == [(1,)]


STEAL = """
SELECT mission.id, payment, completionA, completionB, pass, computer.security, logbank
FROM mission JOIN computer ON ip = completionA
JOIN loginrecord ON loginrecord.sup_ref = recordbank || '(recordbank)' AND loginrecord.name = 'admin'
WHERE mission.sup_ref LIKE '%(company-uplink)' AND completionC = '' AND mission.type = 1
ORDER BY acceptrating, mission.id"""


FILES = "SELECT title FROM data WHERE sup_ref = (SELECT sup_ref FROM data WHERE title = '{}') ORDER BY pos"
BOARD = "SELECT id FROM mission WHERE sup_ref LIKE '%(company-uplink)' ORDER BY id LIMIT 30"


def detour(home, address):
    """The way to an address through many others, so that a trace takes long."""
    relays = "SELECT ip FROM computer WHERE isexternallyopen = 1 AND isrunning = 1 AND type = 1 LIMIT 12"
    return " ".join([ip for ip, in rows(home, "neo", relays) if ip != address] + [address])


@pytest.fixture(scope="module")
def easy(games):
    """The game with the mission for a beginner. The files of its computer have their places."""
    home, *mission = easy_mission(games[0]["registers"].result()[1], games[1])
    address = mission[-1][1]
    # The files get their final places when somebody looks at them for the first time
    _, home = play(games[1], "visit", ENTER + f"tour {address}\n" + LEAVE, home)
    return home, *mission


def easy_mission(home, folder):
    """A copy of the game with a mission for a beginner, and what is known about this mission.

    It wants one file from a computer that only watches and traces. About one world in
    seventy has no such mission among the first, then another player has to register."""
    copy = folder / "easy-home"
    for _ in range(4):
        shutil.copytree(home, copy, dirs_exist_ok=True)
        wanted = f"SELECT count(*) FROM ({STEAL}) AS found WHERE found.id IN ({BOARD})"
        if rows(copy, "neo", wanted) != [(0,)]:
            break
        _, home = play(folder, "another", SCRIPTS["registers"])
    with sqlite3.connect(copy / USERS / "neo.db") as database:
        board = [number for number, in database.execute(BOARD)]
        number, *known, security, log = next(
            found for found in database.execute(STEAL).fetchall() if found[0] in board
        )
        database.execute("UPDATE mission SET acceptrating = 1, minuplinkrating = 0, surprise = 1 WHERE id = ?", [number])
        database.execute(NOBODY_ELSE)
        guards = "DELETE FROM secsystem WHERE type != 4 AND sup_ref = ?"
        database.execute(guards, [f"{security}(security)"])
        # Encrypted files have to be decrypted first, or the employer does not want them
        plain = "UPDATE data SET encrypted = 0, compressed = 0 WHERE title = ?"
        database.execute(plain, [known[2]])
        # A busy machine draws the game slowly, and the trace does not wait for it
        database.execute("UPDATE computer SET tracespeed = 200 WHERE ip = ?", [known[1]])
    return copy, board.index(number), log, known


def strangers(home, log):
    """How many deleted entries in this log were not the player's."""
    return rows(home, "neo", f"""
        SELECT count(*) FROM accesslog AS mark JOIN accesslog AS old ON old.id = mark.original
        WHERE mark.sup_ref = '{log}(logbank)' AND mark.type = -1 AND old.fromname != 'PLAYER'""")


def test_first_mission(games, easy):
    """A file is copied from a company, the last entry in its log deleted and the job is paid."""
    home, mission, log, (payment, address, title, code) = easy
    way = detour(home, address)
    row = rows(home, "neo", FILES.format(title)).index((title,))
    script = (
        ENTER + link(2) + CODE + choose("Software") + buy("Log_Deleter") + buy("Password_Breaker", after="Log_Deleter") + "click swsales_exit\n"
        + choose("Mission") + f"click BBmessage {mission}\npause 1000\nclick bbs_accept\npause 3000\n"
        + OFF + f"connect {way}\npause 1000\n" + run("Crackers", "Password_Breaker")
        + f"click useridscreen_code\nwait useridscreen_code = {code}\npause 200\n"
        + "click useridscreen_proceed\n" + choose("File Server") + run("File Utilities", "File_Copier")
        + f"click fileserverscreen_file {row}\nwait filecopier_progress * = Select storage*\n"
        + "click hud_memory\npause 800\nclick memory_block 5\npause 1000\n"
        + "click filecopier_close *\nclick fileserverscreen_click*\n" + choose("Admin")
        + choose("View logs") + run("Security", "Log_Deleter") + "click logscreen_log 0\npause 500\n"
        + "pause 500\nwait logdeleter_progress * = Finished*\nclick logdeleter_close *\n" + OFF
        + "click hud_todo\npause 1000\nclick todo_message 0\npause 1000\nclick mission_reply\npause 2000\ntext sendmail_file\n"
        + "click sendmail_send\npause 3000\n" + LEAVE
    )
    entries = f"SELECT count(*) FROM accesslog WHERE sup_ref = '{log}(logbank)' AND data1 = "
    for attempt in range(3):
        report, after = play(games[1], f"mission{attempt or ''}", script, home)
        # The game invents visits of strangers to every server. One that ends just then is above the player's entry
        if rows(after, "neo", f"{entries}'Accessed file {title}'") == [(0,)] or strangers(after, log) == strangers(home, log):
            break
    assert texts(report, "sendmail_file") == [f"File: {title}"]
    assert (title,) in rows(after, "neo", PROGRAMS)
    assert rows(after, "neo", TAKEN) == []
    assert rows(after, "neo", "SELECT count(*) FROM message WHERE subject = 'Mission completed'") == [(1,)]
    balance = "SELECT balance FROM bankaccount WHERE name = 'neo'"
    assert rows(after, "neo", balance) == [(3000 - 1500 - 500 + payment,)]
    assert rows(after, "neo", f"{entries}'User [admin] logged on (level 1)'") == [(1,)]
    assert rows(after, "neo", f"{entries}'Accessed file {title}'") == [(0,)]


def test_save_with_a_running_tool(games):
    """The tools stop when the agent leaves. They can be started again, and no program is lost."""
    _, home = games[0]["registers"].result()
    before = rows(home, "neo", PROGRAMS)
    script = ENTER + run("File Utilities", "File_Copier") + run("File Utilities", "File_Deleter")
    script += "wait filecopier_title 1\nwait filedeleter_title 2\n" + LEAVE  # one lies on the other
    _, home = play(games[1], "running", script, home)
    assert sorted(rows(home, "neo", PROGRAMS)) == sorted(before)
    again = ENTER + "gone filecopier_title 1\ngone filedeleter_title 2\n" + run("File Utilities", "File_Copier")
    again += "wait filecopier_title 1\n" + LEAVE
    _, home = play(games[1], "started-again", again, home)
    assert sorted(rows(home, "neo", PROGRAMS)) == sorted(before)


MEMORY = """
SELECT data.pos, data.size FROM data JOIN gateway ON data.sup_ref = gateway.databank || '(databank)'
WHERE gateway.companyname = 'PLAYER'"""


CONNECTED = """
SELECT content FROM connections JOIN player ON connections.sup_ref = player.connection || '(connection)'"""


def free_place(home, size):
    """The first place in the memory of the player's gateway where a file of this size fits."""
    taken = {place for start, length in rows(home, "neo", MEMORY) for place in range(start, start + length)}
    return next(start for start in range(24 - size) if not taken & set(range(start, start + size)))


def test_agent_leaves_during_a_copy(games, easy):
    """The connection and the tool are gone afterwards, and the same copy can be made again."""
    home, _, _, (_, address, title, code) = easy
    leaving = games[1] / "leaving-home"
    shutil.copytree(home, leaving)
    with sqlite3.connect(leaving / USERS / "neo.db") as database:
        # Time enough to leave. The file is alone, because the game moves one that does not fit between two others
        bank = "sup_ref = (SELECT sup_ref FROM data WHERE title = ?)"
        database.execute(f"DELETE FROM data WHERE {bank} AND title != ?", [title, title])
        database.execute("UPDATE data SET size = 6, pos = 0 WHERE title = ?", [title])
    before = rows(home, "neo", PROGRAMS)
    copy = (
        f"connect {detour(home, address)}\npause 1000\nclick useridscreen_name\ntype admin\n"
        + f"click useridscreen_code\ntype {code}\nclick useridscreen_proceed\n"
        + choose("File Server") + run("File Utilities", "File_Copier")
        + "click fileserverscreen_file 0\nwait filecopier_progress * = Downloading*\n"
    )
    _, home = play(games[1], "leaves", ENTER + copy + LEAVE, leaving)
    assert sorted(rows(home, "neo", PROGRAMS)) == sorted(before)
    assert len(rows(home, "neo", CONNECTED)) == 1  # Only the gateway
    after = "gone filecopier_title *\n" + copy + "wait filecopier_progress * = Select storage*\nclick hud_memory\npause 800\n"
    after += f"click memory_block {free_place(home, 6)}\nwait filecopier_progress * = Select source*\n" + OFF + LEAVE
    _, home = play(games[1], "copies-again", ENTER + after, home)
    assert sorted(rows(home, "neo", PROGRAMS)) == sorted([*before, (title,)])
    assert rows(home, "neo", f"SELECT count(*) FROM data WHERE title = '{title}'") == [(2,)]


PLOT = "uplink/src/world/generator/plotgenerator.cpp"


def scenes():
    """Every scene of the plot in the source, with the news and mails that it names itself."""
    source = (workspace() / "private/uplink" / PLOT).read_bytes().decode("latin-1").replace("\r", "")
    found = {}
    for name, body in re.findall(r"^void PlotGenerator::Run_(\w+) \(\)\n\{(.*?)^\}", source, re.M | re.S):
        numbers = tuple(map(int, re.findall(r"\d+", name)))
        texts = re.findall(r'(SetHeadline|SetSubject)\s*\( "((?:\\.|[^"\\])*)" \)', body)
        found[numbers] = {(kind, text.replace('\\"', '"')) for kind, text in texts}
    return found


FAILS = (1, 1, 6)  # The side story stops there
IN_ORDER = {(1, 1, 8), (1, 1, 11)}  # Say nothing before the step they belong to, see test_fixes.py
OVER = {(5, 6): "revelationlost", (5, 7): "revelationwon"}  # The game is over for a friend of ARC


def run_scenes(numbers):
    return "".join(f"scene {' '.join(map(str, number))}\npause 300\n" for number in numbers)


def test_planned_scene_comes_on_its_day(games):
    """The second scene of the plot is planned when a new game starts."""
    _, home = games[0]["registers"].result()
    planned = "SELECT act, scene FROM plot"
    headlines = {(text,) for _, text in scenes()[1, 2]}
    assert (1, 2) in rows(home, "neo", planned)
    assert not headlines & headlines_of(home)
    _, home = play(games[1], "days", ENTER + "date 30\npause 5000\n" + LEAVE, home)
    assert headlines and headlines <= headlines_of(home)
    assert (1, 2) not in rows(home, "neo", planned)


def test_every_scene_of_the_plot_runs(games):
    """No scene stops the game, and the news and mails that the scenes name arrive.

    For somebody on nobody's side, for a friend of Arunmor and for one of ARC. A scene
    without a fixed headline or subject only shows here that it does not stop the game.
    """
    _, home = games[0]["registers"].result()
    _, home = play(games[1], "story", ENTER + run_scenes([(1, 2)]) + LEAVE, home)
    named = scenes()

    def story(loyalty):
        side = games[1] / f"side{loyalty}"
        shutil.copytree(home, side)
        with sqlite3.connect(side / USERS / "neo.db") as database:
            # Without a visit of the places of the plot nobody sends the first offer
            database.execute("UPDATE plotgenerator SET playervisitsplotsites = 1, playerloyalty = ?", [loyalty])
        left_out = {(1, 1), (1, 2), (5, 7)} | ({FAILS} if loyalty != -1 else {(5, 6)})
        order = [number for number in sorted(named) if number not in left_out]
        _, after = play(games[1], f"plot{loyalty}", ENTER + run_scenes(order) + LEAVE, side)
        news, mails = rows(after, "neo", "SELECT headline FROM news"), rows(after, "neo", "SELECT subject FROM message")
        if loyalty != -1:  # Some scenes of the side story have the same subject
            side_story = Counter(x for n in order if len(n) == 3 and n not in IN_ORDER for x in named[n] if x[0] == "SetSubject")
            assert not side_story - Counter(("SetSubject", text) for text, in mails)
        return after, {("SetHeadline", text) for text, in news} | {("SetSubject", text) for text, in mails}

    with ThreadPoolExecutor(3) as pool:
        ends = list(pool.map(story, (0, 1, -1)))
        shown = set().union(*(texts for _, texts in ends))
        assert {number for number, texts in named.items() if texts - shown} <= IN_ORDER
        # Both stories with ARC end with the game
        for number, screen in OVER.items():
            script = f"{run_scenes([number])}click {screen}_mainmenu\nwait userid_proceed\nquit\n"
            play(games[1], f"over{number[1]}", ENTER + script, ends[2][0])


KEYED = "SELECT sup_ref FROM secsystem WHERE type = 8"
OPEN = f"isrunning = 1 AND security || '(security)' NOT IN ({KEYED})"


def one_of_each_kind(home, name):
    """The way to every kind of computer. The kind is its type and its name without the company.

    Some let only computers of their own company in, the way leads through one of those.
    Those that ask for a session key are left out."""
    query = " UNION ALL ".join(
        f"SELECT type, name, companyname, ip, isexternallyopen FROM {table} WHERE {OPEN}"
        for table in ("computer", "bank", "lan")
    )
    found = rows(home, name, query)
    doors = {company: address for _, _, company, address, is_open in found if is_open}
    kinds = {}
    for number, title, company, address, is_open in found:
        kind = re.sub(r"\b[A-Z]{2}-[\w-]+", "", title.replace(company or "", "")).strip()
        way = [address] if is_open else [address, doors[company]]
        kinds.setdefault((number, kind), way)
    return kinds


def test_every_kind_of_server_opens(games):
    """All screens of one computer of each kind are shown for a moment, with a player logged in."""
    _, home = games[0]["registers"].result()
    kinds = one_of_each_kind(home, "neo")
    ways = [way for (_, kind), way in kinds.items() if not kind.endswith(NOT_YET)]
    ways = sorted(way for way in ways if way[0] != "127.0.0.1")
    banks = dict(rows(home, "neo", "SELECT id || '(bank)', ip FROM bank"))
    accounts = "SELECT sup_ref, accountnumber FROM bankaccount WHERE name = 'neo'"
    login = {banks[place]: ["as", str(number)] for place, number in rows(home, "neo", accounts)}
    # They are made when somebody connects, and only some have a radio transmitter
    networks = rows(home, "neo", f"SELECT ip FROM lan WHERE isexternallyopen = 1 AND {OPEN} LIMIT 16")
    ways += [[address] for address, in networks if [address] not in ways]
    assert len(ways) > 45
    parts = [ways[start::3] for start in range(3)]
    scripts = [ENTER + "".join(f"tour {' '.join(way + login.get(way[0], []))}\n" for way in part)
               + "quit\n" for part in parts]
    with ThreadPoolExecutor(3) as pool:
        jobs = [pool.submit(play, games[1], f"tour{n}", s, home) for n, s in enumerate(scripts)]
    report = [line for job in jobs for line in job.result()[0]]

    ends = [re.fullmatch(r"tour (\S+) showed (\d+) of (\d+) screens", line) for line in report]
    ends = [end.groups() for end in ends if end]
    assert sorted(end[0] for end in ends) == sorted(way[0] for way in ways)
    assert [end for end in ends if end[1] != end[2] or end[1] == "0"] == []

    shown = [re.match(r"at (\S+) \d+ (\w+) (.*)", line) for line in report]
    shown = [(line[2], set(re.findall(r"\[(.*?)\]", line[3]))) for line in shown if line]
    always = set.intersection(*(buttons for _, buttons in shown))
    assert [screen for screen, buttons in shown if not buttons - always] == []
    source = (TREE / "uplink/src/interface/remoteinterface/remoteinterface.cpp").read_text("latin-1")
    all_screens = set(re.findall(r"new (\w+)Interface \(", source))
    assert all_screens - {screen for screen, _ in shown} == set(NOT_SHOWN)


def test_local_networks_are_sound(games):
    """50 of each size. The game has a check for them, but never uses it."""
    report, _ = games[0]["networks"].result()
    sizes = [line.split() for line in report if line.startswith("networks size ")]
    assert [words[2] for words in sizes] == ["0", "1", "2", "3", "4"]
    for *_, least, most in sizes:
        assert 3 <= int(least) <= int(most) < 100
