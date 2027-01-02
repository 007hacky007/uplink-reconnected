"""What somebody can do inside a satellite, and what its operator does about it."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitecontrols")]
CHECK = "check satellite control "
LOOK = ("transponder", "camera", "orbit", "power")


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "use": steps("tabs", "key", "picture", "full", "viewer", "detail", "power", "signal"),
    "orbit": steps("shift", "twice", "burn", "secret", "noticed", "lostkey", "crowd", "forgotten", "names"),
    "look": "".join(f"{steps('show:' + what)}pause 1500\npicture control-{what}\n" for what in LOOK)
    + steps("show:viewer")
    + "pause 1500\npicture control-viewer\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("controls")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_tabs_by_kind(run):
    """A control that a satellite does not have is not there."""
    assert said(run("use"), "check satellite tabs") == [
        "relay: Transponder Orbit Power Key Storage Log",
        "weather: Camera Orbit Power Key Storage Log",
        "communication: Transponder Camera Orbit Power Key Storage Log",
        "spy: Camera Orbit Key Storage Log",
        "lantern: Storage Log",
    ]


def test_command_key_opens_three_controls(run):
    """1 GB, encrypted, on the internal server of the operator, and only the one of these 14 days."""
    where, size, level, without, locked, with_key, old = said(run("use"), "check satellite key")[0].split(";")
    assert where == "on the internal server" and size == "1 GB" and level in ("level 3", "level 5")
    assert without.startswith("Command key needed. ") and without.endswith(" keeps it on their internal server.")
    assert locked == without  # still encrypted, so it was refused
    assert "Select it under Key." in without
    assert with_key == "camera orbit power"
    assert old == without  # handed over again, but it is not the right one any more


def test_picture_comes_line_by_line(run):
    """2 GB at 100 MB/s are 20 seconds at best. A cut one goes on where it was."""
    first, half, later, seconds, size, place = said(run("use"), "check satellite picture")[0].split(";")
    assert first == "0 lines" and half == "part stays" and later == "goes on"
    assert 20 <= int(seconds) <= 62
    assert size == "2 GB" and place == "shows the place"


def test_picture_with_full_memory(run):
    assert said(run("use"), "check satellite full") == ["Your storage is full. The picture waits here.;part stays;then it is there"]


def test_file_viewer_shows_it(run):
    """A picture, not a text. Encrypted there is nothing to see, and another file is a text again."""
    assert said(run("use"), "check satellite viewer") == ["picture, nothing, picture, text"]


def test_spy_satellite_sees_more(run):
    few, many, different = numbers(said(run("use"), "check satellite detail")[0])
    assert many == 4 * few and different > 200


def test_power(run):
    """Link: half as fast again, no camera. Camera: pictures in half the time, the link half as fast. Over with the pass."""
    link, camera_off, slow, pictures, after = said(run("use"), "check satellite power")[0].split(";")
    assert link == "x1.50" and camera_off == "The camera has no power." and slow == "x0.50"
    assert pictures == "x2.00" and after == "normal"


def test_signal_without_a_name(run):
    """A secret place has no name in the transponder until somebody has opened the link to it."""
    assert said(run("use"), "check satellite signal") == ["signal without a name, then its name, on the map"]


def test_orbit_moves_later_passes(run):
    """20 minutes later for 3 days, and a pass that was rented moves along."""
    two, five, rent = numbers(said(run("orbit"), "check satellite shift")[0])
    assert abs(two - 1200) <= 2 and abs(five) <= 2 and abs(rent - 1200) <= 2


def test_changed_orbit_has_to_be_corrected_first(run):
    assert said(run("orbit"), "check satellite twice")[0].startswith("The orbit has been changed already.")


def test_burn_and_the_next_one(run):
    """It cuts the line. 45 days later there is another one, and 10 days later when only two relays are left."""
    assert said(run("orbit"), "check satellite burn") == [
        "first: line cut;45 days;in the news;share falls;gone from the map",
        "second: line cut;10 days;in the news;share falls;gone from the map",
        "new one: another name;another address;same kind;not before its day",
    ]


def test_next_one_never_has_the_old_name(run):
    assert said(run("orbit"), "check satellite names") == ["0 of 300 the same"]


def test_secret_ones_cannot_burn(run):
    assert said(run("orbit"), "check satellite secret") == ["lantern no, numbers no"]


def test_noticed_hack_turns_everything_back(run):
    assert said(run("orbit"), "check satellite noticed") == ["orbit back in an hour;camera back;power back;old key is worth nothing;new key on the server"]


def test_deleted_key_comes_back(run):
    assert said(run("orbit"), "check satellite lostkey") == ["another one is there a day later"]


def test_server_with_other_files_has_a_key_at_once(run):
    """After 40 days without a visit a company gets other files. The key was gone for up to six hours."""
    keys, new, missing = numbers(said(run("orbit"), "check satellite forgotten")[0])
    assert keys >= 5 and new >= 1 and missing == 0


def test_key_finds_room_on_a_full_server(run):
    assert said(run("orbit"), "check satellite crowd") == ["key is there, no file is lost"]


@pytest.mark.parametrize("what", [*LOOK, "viewer"])
def test_pages_can_be_seen(run, what):
    assert said(run("look"), f"check satellite show {what}") == ["visible"]
