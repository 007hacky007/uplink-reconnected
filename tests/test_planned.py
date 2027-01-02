"""What the game always showed and never finished: PC Force in steps, Music List, Biometrics, PC Control."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from modtools.inputs import workspace
from tests.jobs import LEAVE, NEW_GAME, numbers, play_steps, said, with_music
from tests.test_play import play, texts

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("planned"),
]
DATA = workspace() / "private/uplink/uplink/src/game/data/data.cpp"
PRICES = {
    "HUD_PcForce": 20000,
    "PC_MainMenuInject": 5000,
    "PC_AdminMenuInject": 15000,
    "PC_ConsoleEnable": 20000,
}
MENUS = {"main": "PC_MainMenuInject", "admin": "PC_AdminMenuInject", "console": "PC_ConsoleEnable"}


def inject(menu):
    return f"click pcforce_inject_{menu}\npause 500\ncheck world pcforce state\n"


def refused(menu):
    return f"click pcforce_inject_{menu}\npause 3500\ntext msgbox_text\nclick msgbox_close\ngone msgbox_text\ncheck world pcforce state\n"


PANEL = "pause 1500\nclick hud_pcforce\nclick pcforce_nextpage\nwait pcforce_inject_login\npause 1500\n"
GAMES = {
    # A personal computer, first without passwords, then without programs, then with everything
    "pcforce": "check world pcforce connect\n" + PANEL
    + "".join(f"check give {program} 1\n" for program in MENUS.values())
    + "".join(refused(menu) for menu in MENUS)
    + "check world pcforce crack\ncheck world pcforce forget\n"
    + inject("login")
    + "".join(refused(menu) for menu in MENUS)
    + "picture pcforce\n"
    + "".join(f"check give {program} 1\n{inject(menu)}" for menu, program in MENUS.items()),
    "lifter": "check world pcforce lifter\n" + PANEL
    + "check world pcforce crack\n" + inject("login") + refused("admin")
    + "check give PC_AdminMenuInject 1\n" + inject("admin"),
}

MUSIC = "click hud_music\nwait music_title\npause 1500\n"
STATE = "pause 300\ncheck world music state\n"
GAMES["music"] = (
    MUSIC + STATE + "text music_song 2\npicture music\nbuttons\n"
    + "click music_song 2\n" + STATE + "click music_previous\n" + STATE + "click music_next\n" + STATE
    + "click music_stop\n" + STATE + "click music_volume 70\n" + STATE + "click music_song 1\n" + STATE
    + "click hud_music\ngone music_title\n"
)
GAMES["biometrics"] = (
    "gone hud_bio\ncheck give Retina_Printer 1\n"
    "click hud_bio\nwait biometrics_title\npause 1500\ntext biometrics_nothing\nclick hud_bio\ngone biometrics_title\n"
    + "check world biometrics fill\ncheck give Voice_Analyser 2\n"
    + "click hud_bio\nwait biometrics_title\npause 1500\n"
    + "".join(f"text biometrics_row {n}\n" for n in range(6)) + "picture biometrics\n"
    + "click biometrics_row 0\npause 1500\ncheck world biometrics tools\ntext retinaprinter_sample *\n"
    + "click biometrics_row 3\nwait msgbox_text\npause 2500\ntext msgbox_text\nclick msgbox_close\n"
    + "click biometrics_row 4\npause 4000\ncheck world biometrics tools\ntext analyser_text *\npicture tools\n"
)
GAMES["pccontrol"] = (
    "gone hud_pc\ncheck give Packet_Sniffer 1\nwait hud_pc\npause 1500\n"
    "click hud_pc\nwait pccontrol_title\npause 1500\npicture nothing\ncheck world scrollbar pccontrol_scroll\ntext pccontrol_nothing\nclick hud_pc\ngone pccontrol_title\n"
    + "check world pccontrol fill\ndate 2\nclick hud_pc\nwait pccontrol_title\npause 1500\n"
    + "".join(f"text pccontrol_row {n}\n" for n in range(3)) + "picture pccontrol\n"
    + "check world pccontrol route\nclick pccontrol_row 1\npause 1000\ncheck world pccontrol where\n"
    + "check world pccontrol gone\npause 2500\ntext pccontrol_row 0\ntext pccontrol_row 1\n"
)


MAP_KEY = "click keymapper_key_title 0\nwait keymapper_cancel\nclick {}\ngone keymapper_cancel\n"
GAMES["shortcuts"] = (
    "gone hud_bio\ngone hud_pc\ncheck give Voice_Analyser 1\nwait hud_bio\ngone hud_pc\n"
    + "check give Backdoor 1\nwait hud_pc\npause 1500\n"  # they slide over the others to their place
    + "click hud_keymap\nwait keymapper_title\nclick keymapper_page 1\nwait keymapper_mod 2\n"
    + MAP_KEY.format("hud_finance")
    + "click keymapper_mod 2\npause 500\n" + MAP_KEY.format("hud_pc")  # and Shift
    + "click keymapper_mod 1\npause 500\nclick keymapper_mod 2\npause 500\n" + MAP_KEY.format("hud_bio")  # Ctrl and Alt
    + "click keymapper_mod 0\npause 500\n" + MAP_KEY.format("hud_status")  # Alt
    + "click hud_keymap\ngone keymapper_title\n"
    + "shortcut ctrl+a\nwait finance_title\nshortcut ctrl+shift+a\nwait pccontrol_title\n"
    + "shortcut ctrl+alt+a\nwait biometrics_title\nshortcut alt+a\nwait status_title\npause 500\npicture bar\n"
)


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    """The report of a game. All of them are played at once, three at a time."""
    folder = tmp_path_factory.mktemp("planned")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items() if name != "music"}
        played["music"] = pool.submit(play, folder, "music", NEW_GAME + GAMES["music"] + LEAVE, with_music(folder))
    return lambda name, home=False: played[name].result()[home]


def shop():
    """Type, price, size and version of every program that is sold."""
    row = r'^\s*"([\w-]+)",\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),'
    found = re.findall(row, DATA.read_text("latin-1"), re.MULTILINE)
    return {(name, int(version)): (int(kind), int(price), int(size)) for name, kind, price, size, version in found}


def test_shop_has_the_steps_and_no_login_enable():
    sold = shop()
    assert {name: sold[name, 1][1] for name in PRICES} == PRICES and sum(PRICES.values()) == 60000
    assert not [name for name, _ in sold if name == "PC_LoginEnable"]
    assert all(sold[name, 1][0] == 10 for name in MENUS.values())  # SOFTWARETYPE_PCTOOL


def test_login_needs_only_the_panel(run):
    assert said(run("pcforce"), "check pcforce")[3] == "open login"


@pytest.mark.parametrize("menu", MENUS)
def test_menu_needs_its_program(run, menu):
    program, number = MENUS[menu], list(MENUS).index(menu)
    states, messages = said(run("pcforce"), "check pcforce"), texts(run("pcforce"), "msgbox_text")
    assert messages[3 + number] == f"You do not have {program} in your storage."
    assert states[4 + number] == "open login"
    assert menu not in states[6 + number].split() and menu in states[7 + number].split()


def test_admin_menu_of_a_lifting_server_needs_it_too(run):
    states = said(run("lifter"), "check pcforce")
    assert texts(run("lifter"), "msgbox_text") == ["You do not have PC_AdminMenuInject in your storage."]
    assert states == ["open login"] * 2 + ["open login admin"]


def test_program_is_not_enough_without_the_password(run):
    messages = texts(run("pcforce"), "msgbox_text")[:3]
    assert all(re.match("You need .*Access", message) for message in messages), messages
    assert said(run("pcforce"), "check pcforce")[:3] == ["open"] * 3


def test_button_opens_the_list(run):
    report = run("music")
    songs = {name for name in re.findall(r"\[(music_song \d+)\]", next(r for r in report if r.startswith("buttons")))}
    assert len(songs) == numbers(said(report, "check music")[0])[0] == 14
    assert texts(report, "music_song 2") == ["Outbreak - Andreas Viklund"]


def test_click_plays_that_song(run):
    states = said(run("music"), "check music")
    assert states[1].endswith("music/outbreak.ogg") and states[6].endswith("music/bluevalley.uni")


def test_previous_next_and_stop(run):
    states = [state.split()[-1] for state in said(run("music"), "check music")]
    assert states[2] == "music/bluevalley.uni" and states[3] != states[2] and states[3].startswith("music/")
    assert states[4] == "None"


def test_volume_is_the_one_of_the_options(run, tmp_path):
    assert [numbers(state)[1] for state in said(run("music"), "check music")][3:] == [20, 20, 70, 70]
    again = play_steps(tmp_path, "check world music state\n", run("music", home=True), "music-again")[0]
    assert numbers(said(again, "check music")[0])[1] == 70


def test_biometrics_lists_samples_prints_and_recordings(run):
    first, second, third, speaker = said(run("biometrics"), "check biometrics")[0].split(";")
    rows = [texts(run("biometrics"), f"biometrics_row {n}")[0].split(" / ") for n in range(6)]
    assert rows[0] == [first, "Retina sample, no time limit"] and rows[1][0] == second
    assert sorted(row[0] for row in rows[2:4]) == sorted([second, third])
    assert all(re.fullmatch(r"Printed eye, \d+ days? left", row[1]) for row in rows[2:4])
    assert rows[4] == [speaker, "Voice recording, no time limit"] and rows[5] == [""]


def test_sample_goes_to_the_printer(run):
    first = said(run("biometrics"), "check biometrics")[0].split(";")[0]
    assert "Retina_Printer" in said(run("biometrics"), "check biometrics runs")[0]
    assert texts(run("biometrics"), "retinaprinter_sample *") == [first]


def test_recording_goes_to_the_analyser(run):
    assert "Voice_Analyser" in said(run("biometrics"), "check biometrics runs")[1]
    assert texts(run("biometrics"), "analyser_text *")[0].startswith("Downloading")


def test_print_without_its_sample_says_so(run):
    assert "print is still good" in texts(run("biometrics"), "msgbox_text")[0]


def test_empty_panels_say_where_things_come_from(run):
    assert "medical records" in " ".join(texts(run("biometrics"), "biometrics_nothing")[0].split()).replace(" / ", " ")
    assert "Packet Sniffer" in " ".join(texts(run("pccontrol"), "pccontrol_nothing")[0].split()).replace(" / ", " ")


def test_pc_control_lists_backdoors_and_sniffers(run):
    mainframe, server = said(run("pccontrol"), "check pccontrol")[0].split(";")
    rows = [texts(run("pccontrol"), f"pccontrol_row {n}")[0].split(" / ") for n in range(3)]
    assert rows[0] == [mainframe, "Backdoor, 2 days"] and rows[2] == [""]
    assert rows[1][0] == server and re.fullmatch(r"Sniffer, 2 days, [12] GB, suspicion \d+%", rows[1][1])


def test_scroll_bar_of_an_empty_list_stays_in_its_place(run):
    # It reached from the top of the window over the map
    assert said(run("pccontrol"), "check scrollbar") == ["inside"]


def test_shortcuts_with_letters_open_what_they_are_set_to(run):
    assert "wait status_title" in run("shortcuts")  # the last of four


def test_click_connects_by_the_saved_route(run):
    report = said(run("pccontrol"), "check pccontrol")
    assert report[1] == "connected, 5 computers, " + report[0].split(";")[1]


def test_computer_that_is_gone_is_not_listed(run):
    server = said(run("pccontrol"), "check pccontrol")[0].split(";")[1]
    assert texts(run("pccontrol"), "pccontrol_row 0")[1].startswith(server)
    assert texts(run("pccontrol"), "pccontrol_row 1")[1] == ""
