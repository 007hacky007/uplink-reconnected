"""The command key of a satellite is selected by hand on its Key page, and the satellite says why it refuses one."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitekey")]

K = "check satellite select "
PAGE = "click satellite_tab 4\npause 400\n"
FILE = "click satellite_file 0\n"
DONE = "pause 4600\n"  # 2.5 seconds, and the sentence is typed


def state(name):
    return f"{K}state:{name}\n"


def select(kind):
    return f"{K}enter:{kind}\npause 300\n{PAGE}{FILE}{DONE}{state(kind)}{K}controls:{kind}\n"


REFUSED = {
    "nokey": ("NOT A KEY", "This is not a command key. Look for command_SATELLITE.key."),
    "nokey-locked": ("NOT A KEY", "This is not a command key. Look for command_SATELLITE.key."),
    "nothing": ("NOT A KEY", "This is not a command key. Look for command_SATELLITE.key."),
    "foreign": ("WRONG SATELLITE", "This command key belongs to another satellite."),
    "foreign-locked": ("WRONG SATELLITE", "This command key belongs to another satellite."),
    "old": ("OLD KEY", "This command key is no longer valid. NAME keeps the new one on their internal server. It changes every 14 days, and when they notice a visit."),
    "old-locked": ("OLD KEY", "This command key is no longer valid. NAME keeps the new one on their internal server. It changes every 14 days, and when they notice a visit."),
    "damaged-locked": ("DAMAGED", "The command key is damaged. Copy it again."),
    "locked-zipped": ("ENCRYPTED", "The command key is still encrypted. Use the Decrypter on it."),
    "zipped": ("COMPRESSED", "The command key is still compressed. Use the Decompressor on it."),
    "inside-old": ("OLD KEY", "This command key is no longer valid. The new one is kept in the storage of this satellite."),
}
FIRST = list(REFUSED)[:6]
ACCEPTED = {
    "right": ("Camera, orbit and power", "camera orbit power"),
    "relay": ("Orbit and power", "orbit power"),
    "weather": ("Camera, orbit and power", "camera orbit power"),
    "spy": ("Camera and orbit", "camera orbit"),
}
ENDS = ["disconnect", "signal", "link", "hop"]
STRIPS = "".join(f"{K}strip:{i}\npicture strip-{i}\n" for i in range(7))

GAMES = {
    "one": "".join(select(kind) for kind in FIRST),
    "two": "".join(select(kind) for kind in REFUSED if kind not in FIRST),
    "accepted": "".join(select(kind) for kind in ACCEPTED) + f"{K}pass\n",
    "during": f"{K}enter:right\npause 300\n{K}controls:before\n{PAGE}{state('before')}{K}logs:before\n{FILE}{DONE}{K}change:deleted\npause 400\n{state('deleted')}{K}logs:accepted\n{K}controls:deleted\n"
    + f"{K}change:noticed\npause 2000\n{state('noticed')}{K}controls:noticed\n"
    + f"{K}enter:right\npause 300\n{PAGE}{FILE}{DONE}{K}change:days\npause 2000\n{state('days')}"
    + f"{K}enter:foreign\npause 300\n{PAGE}{K}logs:before\n{FILE}{DONE}{K}logs:refused\n",
    "time": f"{K}enter:right\npause 300\n{PAGE}{FILE}pause 900\n{state('early')}{K}controls:early\npause 3700\n{state('late')}"
    # Nothing makes it faster
    + f"{K}enter:right\npause 300\n{PAGE}{FILE}pause 300\nclick satellite_key\nkey return\nkey tab\nkey backspace\npause 800\n{state('clicked')}"
    + f"{K}enter:right\npause 300\n{PAGE}{FILE}pause 1500\nclick satellite_tab 2\npause 300\n{PAGE}{state('back')}pause 2500\n{state('stillback')}{FILE}pause 1500\n{state('restarted')}{DONE}{state('end')}"
    + f"{K}enter:right\npause 300\n{PAGE}{FILE}pause 700\nclick hud_speed 0\npause 4000\n{state('paused')}click msgbox_close\npause 700\n{state('resumed')}{DONE}{state('after')}",
    "cut": f"{K}enter:right\npause 300\n{PAGE}{FILE}pause 900\n{K}change:cut\npause 3500\n{state('cut')}"
    + f"{K}enter:right\npause 300\n{K}change:new\n{PAGE}click satellite_file 0\npause 1200\nclick satellite_file 1\npause 1800\n{state('second')}{DONE}{state('seconddone')}"
    + f"{K}enter:right\npause 300\n{K}change:new\n{PAGE}click satellite_file 1\npause 1200\nclick satellite_file 0\n{DONE}{state('other')}",
    "list": f"{K}enter:locked-zipped\npause 300\n{PAGE}{K}change:program\npause 400\n{K}rows:marks\npicture keypage\n{K}change:decrypted\npause 400\n{K}rows:decrypted\n{K}change:new\npause 400\n{K}rows:new\n"
    + f"{K}stale\n{K}change:many\npause 400\n{K}rows:many\n{K}scroll\npause 400\n{K}rows:scrolled\n{K}enter:empty\npause 300\n{PAGE}{K}rows:empty\n",
    "again": f"{K}place\n" + "".join(f"{K}again:{end}\n{K}place\n" for end in ENDS),
    "strips": STRIPS.replace("\npicture", "\npause 300\npicture"),
    "look": f"{K}enter:right\npause 300\n{PAGE}{FILE}pause 1100\npicture verifying\n{DONE}picture accepted\n{K}enter:old\npause 300\n{PAGE}{FILE}{DONE}picture refused\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("satellitekey")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def shown(report, when):
    """What the field says, whether the controls are open, and the sentence."""
    return said(report, f"check satellite state {when}:")[0].replace("|", " ").split("; ", 2)


def operator(report, kind):
    return said(report, f"check satellite enter {kind}:")[0].split(" of ", 1)[1]


@pytest.mark.parametrize("kind", REFUSED)
def test_answers(run, kind):
    report = run("one" if kind in FIRST else "two")
    word, sentence = REFUSED[kind]
    satellite = said(report, f"check satellite enter {kind}:")[0].split(" of ", 1)[0]
    wanted = sentence.replace("NAME", operator(report, kind)).replace("SATELLITE", satellite)
    assert shown(report, kind) == [word, "closed", wanted]
    place = "It is kept in the storage of this satellite." if kind == "inside-old" else f"{operator(report, kind)} keeps it on their internal server."
    assert said(report, f"check satellite controls {kind}:") == [f"Command key needed. Select it under Key. {place}"]


@pytest.mark.parametrize("kind", ACCEPTED)
def test_accepted_key_opens_the_controls(run, kind):
    """Exactly those this satellite has, and the sentence names them."""
    named, opened = ACCEPTED[kind]
    assert shown(run("accepted"), kind) == ["ACCEPTED", "open", f"Command key accepted. {named} are open until you disconnect."]
    assert said(run("accepted"), f"check satellite controls {kind}:") == [opened]


def test_nothing_is_selected_by_itself(run):
    """The right key lies decrypted in the memory."""
    report = run("during")
    assert said(report, "check satellite controls before:") == [f"Command key needed. Select it under Key. {operator(report, 'right')} keeps it on their internal server."]
    assert shown(report, "before")[:2] == ["no file", "closed"]


def test_file_deleted_after_accepting(run):
    assert shown(run("during"), "deleted")[:2] == ["ACCEPTED", "open"]
    assert said(run("during"), "check satellite controls deleted:") == ["camera orbit power"]


@pytest.mark.parametrize("why", ["noticed", "days"])
def test_key_changed_during_the_line(run, why):
    lock, is_open, sentence = shown(run("during"), why)
    assert (lock, is_open) == ("OLD KEY", "closed") and sentence.startswith("This command key is no longer valid. ")


def test_controls_say_that_the_key_is_old(run):
    assert said(run("during"), "check satellite controls noticed:")[0].startswith("This command key is no longer valid. ")


def test_key_has_no_consequences(run):
    """No trace and no log, neither for a wrong file nor for the right one."""
    assert said(run("during"), "check satellite logs") == ["0 new, no trace", "0 new, no trace"]


@pytest.mark.parametrize("end", ENDS)
def test_selected_again_after(run, end):
    during, before, after = said(run("again"), f"check satellite again {end}:")[0].split(", ")
    assert (during, before, after) == ("closed", "Command key needed.", "camera orbit power")


def test_answer_counts_at_the_end(run):
    """One second after the click nothing is open and no sentence is there."""
    assert shown(run("time"), "early") == ["loading", "closed", ""]
    assert said(run("time"), "check satellite controls early:")[0].startswith("Command key needed.")
    assert shown(run("time"), "late")[:2] == ["ACCEPTED", "open"]


def test_cannot_be_skipped(run):
    """A click on the field and keys change nothing, and leaving the page means from the start."""
    assert shown(run("time"), "clicked")[:2] == ["loading", "closed"]
    assert shown(run("time"), "back")[:2] == ["no file", "closed"] == shown(run("time"), "stillback")[:2]
    assert shown(run("time"), "restarted")[:2] == ["loading", "closed"]
    assert shown(run("time"), "end")[:2] == ["ACCEPTED", "open"]


def test_stands_still_in_a_pause(run):
    assert shown(run("time"), "paused")[:2] == ["loading", "closed"] == shown(run("time"), "resumed")[:2]
    assert shown(run("time"), "after")[:2] == ["ACCEPTED", "open"]


def test_line_cut_during_the_animation(run):
    assert said(run("cut"), "check satellite state cut:") == ["outside"]


def test_second_file_during_the_animation(run):
    """Only the last one that was clicked gets an answer, and it takes its whole time."""
    assert shown(run("cut"), "second")[:2] == ["loading", "closed"]
    assert shown(run("cut"), "seconddone")[:2] == ["NOT A KEY", "closed"]
    assert shown(run("cut"), "other")[:2] == ["ACCEPTED", "open"]


def rows(run, when):
    return said(run("list"), f"check satellite rows {when}:")[0]


def test_list(run):
    """All data files with their marks, no program."""
    assert re.fullmatch(r"command_\S+\.key \(encrypted\)\(zipped\)\| *; *", rows(run, "marks"))
    many = rows(run, "many")
    assert "scrolls" in many and many.count("|") < 15
    assert rows(run, "scrolled").split("|")[0] == many.split("|")[3]
    assert rows(run, "empty").strip(" ;") == "There are no files in your storage."


def test_list_changes_while_open(run):
    assert re.fullmatch(r"command_\S+\.key \(zipped\)\| *; *", rows(run, "decrypted"))
    assert "aa-new|" in rows(run, "new")
    assert said(run("list"), "check satellite stale") == ["nothing handed over"]


def test_key_costs_no_game(run):
    """The shortest pass of a job with the slowest tuner: lock, login, key and the whole picture. A live trace gives the time back."""
    line = said(run("accepted"), "check satellite pass")[0]
    left, trace = numbers(line)
    assert line.startswith("picture there, ") and left > 0 and trace == 63


def test_key_is_not_saved(run, tmp_path):
    again = play_steps(tmp_path, f"{K}enter:right\npause 300\n{K}controls:loaded\n", run("accepted", True), "again")[0]
    assert said(again, "check satellite controls loaded:")[0].startswith("Command key needed.")
