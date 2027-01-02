"""Repairs of version 1.5: money, notes, jobs, news and routes."""

import re
import shutil
import sqlite3
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said
from tests.test_play import TREE, USERS

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("repairs15")]
THINGS = {"software": 600, "hardware": 45000, "gateway": 22000, "station": 500, "dish": 2000, "shares": None}
TOO_LITTLE = "You do not have enough credits."
SPREAD = "None of your accounts has enough credits alone. Transfer some first."
OTHER_ACCOUNT = "Your current account does not have enough credits. Choose another account first."


def pay(*money):
    return "".join(f"check comfort pay {thing}:{case}\n" for case in money for thing in THINGS)


STATES = ["untouched", "emptied", "mine", "shrunk", "both", "never", "unseen"]
GAMES = {
    "poor": "check comfort ready now\n" + pay("split", "debt", "none") + "check comfort pay software:parts\n",
    "rich": pay("enough") + "check comfort pay refund:debt\ncheck comfort note write\ncheck comfort note draft\n",
    "late": "check comfort pay newdish:late\ncheck comfort pay exchange:late\n",
    "steps": "check comfort pay newdish:enough\ncheck comfort pay exchange:enough\n",
    "jobs": "check comfort banks now\n" + "".join(f"check comfort answers {field}:{n}\n" for field in ("Loan", "Balance") for n in (0, 500, 12000))
    + "".join(f"check comfort route {target}\n" for target in ("server", "internic", "none")),
    "backup": "".join(f"check comfort backup {state}{job}\n" for state in STATES for job in ("", ":job")) + "check comfort oldbackup write\n",
}
INTERNIC = "208.77.188.101"


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("repairs15")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def told(run, name, start):
    return said(run(name), f"check comfort {start}")


def paid(run, game, thing, money):
    """What is missing on each account, the new fines, and what the game says."""
    (line,) = told(run, game, f"pay {thing} {money}:")
    change, fines, says = re.fullmatch(r"\[([-\d ]*)\], fines (\d+), says ?(.*)", line).groups()
    return [int(n) for n in change.split()], int(fines), says


def test_checks_are_there(run):
    assert "check comfort ready" in run("poor")


@pytest.mark.parametrize("thing", THINGS)
def test_current_account_pays(run, thing):
    assert paid(run, "poor", thing, "split") == ([0, 0], 0, OTHER_ACCOUNT)


def test_credits_on_many_accounts(run):
    assert paid(run, "poor", "software", "parts") == ([0, 0, 0], 0, SPREAD)


@pytest.mark.parametrize("thing", THINGS)
def test_enough_on_the_current_account_buys(run, thing):
    (mine, other), fines, says = paid(run, "rich", thing, "enough")
    assert other == 0 and fines == 0 and "credits" not in says
    assert mine == -THINGS[thing] if THINGS[thing] else mine < 0


@pytest.mark.parametrize("thing", THINGS)
def test_no_account_cannot_buy(run, thing):
    assert paid(run, "poor", thing, "none") == ([], 0, TOO_LITTLE)


@pytest.mark.parametrize("thing", THINGS)
def test_overdrawn_cannot_buy(run, thing):
    assert paid(run, "poor", thing, "debt") == ([0], 0, TOO_LITTLE)


@pytest.mark.parametrize("thing", ["newdish", "exchange"])
def test_account_changed_before_the_second_step(run, thing):
    """Both ask something more after the first click. The account that is current at the end has to have enough."""
    assert paid(run, "late", thing, "late") == ([0, 0], 0, OTHER_ACCOUNT)


@pytest.mark.parametrize("thing", ["newdish", "exchange"])
def test_purchase_in_two_steps(run, thing):
    (mine, other), fines, _ = paid(run, "steps", thing, "enough")
    assert mine < 0 and other == 0 and fines == 0


def test_refund_of_a_gateway_needs_no_money(run):
    (mine,), fines, says = paid(run, "rich", "refund", "debt")
    assert mine > 0 and fines == 0 and says == ""


def test_edited_note_is_saved(run, tmp_path):
    assert told(run, "rich", "note write") == ["new"]
    log, _ = play_steps(tmp_path, "check comfort note read\n", before=run("rich", True), name="again")
    assert said(log, "check comfort note read") == ["new"]


def test_note_that_is_thrown_away_is_not_saved(run):
    """The notepad deletes its empty note at once. That ends the game if the note still waits to be saved."""
    assert told(run, "rich", "note draft") == ["belongs to nobody"]


@pytest.mark.parametrize("kind", ["ACADEMIC", "DNS"])
def test_dns_jobs_pay_like_academic_ones(kind):
    text = (TREE / "uplink/src/game/data/data.h").read_text(encoding="latin-1")
    assert re.search(rf"^#define\s+PAYMENT_MISSION_CHANGEDATA_{kind}\s+(\d+)", text, re.MULTILINE).group(1) == "1000"


def test_transfer_between_two_banks(run):
    assert told(run, "jobs", "banks") == ["200 jobs, 0 with the same bank"]


@pytest.mark.parametrize("field", ["Loan", "Balance"])
@pytest.mark.parametrize("actual", [0, 500, 12000])
def test_needs_the_whole_number(run, field, actual):
    """Not in a longer number, in front or behind, and not missing. Alone, with its unit, in a sentence."""
    assert told(run, "jobs", f"answers {field} {actual}:") == ["no no no no yes yes yes"]


SAVED, LOST = 8, 7  # NEWS_TYPE_DELETEDBACKUP, NEWS_TYPE_COMPUTERDESTROYED


@pytest.mark.parametrize("job", ["", " job"])
@pytest.mark.parametrize("state, kind", [("untouched", SAVED), ("emptied", LOST), ("mine", LOST), ("shrunk", LOST), ("both", SAVED), ("never", SAVED), ("unseen", LOST)])
def test_surviving_backup(run, state, kind, job):
    (line,) = told(run, "backup", f"backup {state}{job}:")
    assert line.startswith(f"type {kind}, {'names it' if kind == SAVED else 'no name'}") and line.endswith("new text")
    if job:
        assert ("client refuses" if kind == SAVED else "client pays") in line


def test_mark_is_saved(run, tmp_path):
    assert told(run, "backup", "oldbackup write:") == ["1 files, 1 marked, does not count"]
    log, _ = play_steps(tmp_path, "check comfort oldbackup read\n", before=run("backup", True), name="marked")
    assert said(log, "check comfort oldbackup read:") == ["1 files, 1 marked, does not count"]


def test_old_save_has_byplayer_false(run, tmp_path):
    """A game of 1.4 does not know who has put a file there."""
    home = tmp_path / "old"
    shutil.copytree(run("backup", True), home)
    with sqlite3.connect(home / USERS / "neo.db") as database:
        tables = [t for (t,) in database.execute("SELECT name FROM sqlite_master WHERE type = 'table'")]
        marked = [t for t in tables if "byplayer" in [row[1] for row in database.execute(f'PRAGMA table_info("{t}")')]]
        assert marked
        for table in marked:
            database.execute(f'ALTER TABLE "{table}" DROP COLUMN byplayer')
    log, _ = play_steps(tmp_path, "check comfort oldbackup read\n", before=home, name="unmarked")
    assert said(log, "check comfort oldbackup read:") == ["1 files, 0 marked, counts"]


@pytest.mark.parametrize("target", ["server", "internic", "none"])
def test_random_route_on_the_map(run, target):
    manager, by_map = (told(run, "jobs", f"route {target} {way}:")[0].split() for way in ("manager", "map"))
    known = told(run, "jobs", f"route {target} known:")[0]
    down, wanted = re.match(r"down (\S+), target (\S+),", known).groups()
    assert by_map == manager and len(by_map) > 8
    assert by_map[0] == "127.0.0.1" and down not in by_map and not any("-" in ip for ip in by_map)
    if target == "internic":
        assert by_map[-1] == INTERNIC
    else:
        assert by_map[1] == INTERNIC
    if target == "server":
        assert by_map[-1] == wanted


def test_compressor_5_names_its_need():
    text = (TREE / "uplink/src/game/data/data.cpp").read_text(encoding="latin-1")
    assert "Compressed programs run only with SYS Z+ FileSystem." in text[text.index("COMPRESSOR V5.0"):][:700]
