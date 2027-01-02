"""The right button on a file or log offers the programs for it, and does the same as the hand."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("contextmenu")]

FILES = ["Copy", "Delete", "Decrypt", "Encrypt", "Decompress", "Compress"]
ENTRIES = [f"server/{e}" for e in FILES] + [f"memory/{e}" for e in ("View", *FILES[1:])] + ["log/Delete", "log/Undelete", "log/Modify"]
FINISHED = [e for e in ENTRIES if e != "memory/View"]  # the File Viewer stays open to be read
REFUSED = ["firewall", "proxy", "encryption", "sentry", "memory", "line"]
CHANGES = ["log", "gone", "screen", "line"]
STATE = "check comfort state now\n"
RIGHT = "press right\npause 50\nrelease right\npause 200\n"
FILE = "at fileserverscreen_file 2\n"

GAMES = {
    "same": "check comfort same all\n",
    "rules": "check comfort entries all\ncheck comfort copier one\n" + "".join(f"check comfort refused {r}\n" for r in REFUSED) + "".join(f"check comfort change {c}\n" for c in CHANGES),
    # With the mouse
    "mouse": "check comfort show server\npause 500\n"
    + FILE + RIGHT + STATE + "picture server\nclick contextmenu_entry 1\npause 300\n" + STATE + "pause 9000\n" + STATE  # Delete
    + "check comfort show server\npause 300\n" + FILE + RIGHT + "key escape\npause 200\n" + STATE
    + FILE + RIGHT + RIGHT + STATE
    + FILE + RIGHT + "at 600 400\npress left\nrelease left\npause 200\n" + STATE
    + "check run File_Deleter 1\npause 300\n" + STATE + FILE + RIGHT + STATE  # puts it down
    + "check comfort show memory\npause 500\nat memory_block 5\n" + RIGHT + STATE + "picture memory\nkey escape\n"
    + "at memory_block 50\n" + RIGHT + STATE  # back, as before
    + "check comfort show log\npause 500\nat logscreen_log 1\n" + RIGHT + STATE + "picture log\nkey escape\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("contextmenu")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}
    return lambda name: played[name].result()[0]


def of(report, kind, entry):
    """What was told about this entry, by hand and by the menu."""
    return [said(report, f"check comfort {kind} {entry} {how}:")[0] for how in ("hand", "menu")]


@pytest.mark.parametrize("entry", ENTRIES)
def test_same_as_by_hand(run, entry):
    hand, menu = of(run("same"), "same", entry)
    assert hand == menu
    version, ticks, ram = (int(n) for n in re.match(r"v(\d+), (\d+) ticks, (-?\d+) ram", menu).groups())
    assert version >= 1 and ticks > 1 and ram > 0


def test_every_program_has_done_its_work(run):
    """Otherwise nothing would be the same twice."""
    results = {entry: of(run("same"), "same", entry)[1].split("logs, ", 1)[1] for entry in ENTRIES}
    assert "own Middle 4/0/0" in results["server/Copy"] and "server Middle 4/0/0" in results["server/Copy"]
    assert "server Middle" not in results["server/Delete"]
    assert "server Middle 4/0/0" in results["server/Decrypt"] and "server Middle 4/2/0" in results["server/Encrypt"]
    assert results["memory/View"].startswith("Middle")
    assert "own Middle" not in results["memory/Delete"]
    assert "own Middle 4/0/0" in results["memory/Decrypt"] and "own Middle 4/2/0" in results["memory/Encrypt"]
    assert "Two" not in results["log/Delete"] and "Changed" not in results["log/Undelete"] and "Nothing" in results["log/Modify"]


@pytest.mark.parametrize("entry", ENTRIES)
def test_opening_writes_no_log_and_choosing_writes_one(run, entry):
    assert "opening 0 logs" in of(run("same"), "after", entry)[1]
    for line in of(run("same"), "same", entry):
        assert f"{int(entry.startswith('server'))} logs, " in line


@pytest.mark.parametrize("entry", FINISHED)
def test_closes_when_done(run, entry):
    assert of(run("same"), "after", entry)[1] == "opening 0 logs, closed, hand empty, 0 ram"


@pytest.mark.parametrize("entry", [e for e in FINISHED if e != "log/Modify"])  # that one always closes itself
def test_started_by_hand_goes_back_into_the_hand(run, entry):
    assert ", open, in the hand, " in of(run("same"), "after", entry)[0]


def test_entries_follow_the_programs(run):
    report = run("rules")
    assert set(said(report, "check comfort entries server 0 0:")) == {"Copy, Delete, Encrypt, Compress"}
    assert said(report, "check comfort entries server 2 0:") == ["Copy, Delete, Decrypt, Compress"]
    assert said(report, "check comfort entries server 0 2:") == ["Copy, Delete, Encrypt, Decompress"]
    assert set(said(report, "check comfort entries memory 0 0:")) == {"View, Delete, Encrypt, Compress"}
    assert said(report, "check comfort entries memory 2 0:") == ["View, Delete, Decrypt, Compress"]
    assert set(said(report, "check comfort entries log 0 0:")) == {"Delete, Undelete, Modify"}
    assert said(report, "check comfort entries free space:") == said(report, "check comfort entries no row:") == ["nothing"]
    assert said(report, "check comfort entries without programs:") == ["nothing, nothing"]
    assert said(report, "check comfort entries with one:") == ["Delete"]
    assert said(report, "check comfort entries versions:") == ["1 0 0"]


def test_copier_1_asks_for_a_place(run):
    assert said(run("rules"), "check comfort copier") == ["asks, closed, copied"]


@pytest.mark.parametrize("why", REFUSED)
def test_refused_then_closed(run, why):
    box, program, ram, hand, file = said(run("rules"), f"check comfort refused {why}:")[0].rsplit(", ", 4)
    assert (program, ram, hand, file) == ("closed", "0 ram", "hand empty", "file there")
    words = {"firewall": "Denied access by Firewall", "proxy": "Denied access by Proxy", "memory": "Not enough RAM"}
    assert words.get(why, "no box") in box


def test_list_changes_while_open(run):
    changed = {change: said(run("rules"), f"check comfort change {change}:")[0] for change in CHANGES}
    assert changed["log"].startswith("open, runs, ")
    assert "Two" not in changed["log"] and all(word in changed["log"] for word in ("One", "Three", "Four"))
    for change in CHANGES[1:]:
        assert changed[change] == "closed, nothing, "


def test_with_the_mouse(run):
    states = said(run("mouse"), "check comfort state")
    assert states == [
        "menu, hand empty, panel closed, files all",
        "no menu, hand empty, panel closed, files all",  # it works
        "no menu, hand empty, panel closed, files one less",
        "no menu, hand empty, panel closed, files all",  # Escape
        "no menu, hand empty, panel closed, files all",  # the right button again
        "no menu, hand empty, panel closed, files all",  # a click elsewhere
        "no menu, File_Deleter, panel closed, files all",
        "no menu, hand empty, panel closed, files all",  # put down, as before
        "menu, hand empty, panel open, files one less",
        "no menu, hand empty, panel closed, files one less",  # back from the panel, as before
        "menu, hand empty, panel closed, files all",
    ]
