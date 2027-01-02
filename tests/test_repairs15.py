"""Repairs of version 1.5: money, notes, jobs, news and routes."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said
from tests.test_play import TREE

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("repairs15")]
THINGS = {"software": 600, "hardware": 45000, "gateway": 22000, "station": 500, "dish": 2000, "shares": None}
TOO_LITTLE = "You do not have enough credits."
SPREAD = "None of your accounts has enough credits alone. Transfer some first."
OTHER_ACCOUNT = "Your current account does not have enough credits. Choose another account first."


def pay(*money):
    return "".join(f"check comfort pay {thing}:{case}\n" for case in money for thing in THINGS)


GAMES = {
    "poor": "check comfort ready now\n" + pay("split", "debt", "none") + "check comfort pay software:parts\n",
    "rich": pay("enough") + "check comfort pay refund:debt\ncheck comfort note write\n",
}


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


def test_refund_of_a_gateway_needs_no_money(run):
    (mine,), fines, says = paid(run, "rich", "refund", "debt")
    assert mine > 0 and fines == 0 and says == ""


def test_edited_note_is_saved(run, tmp_path):
    assert told(run, "rich", "note write") == ["new"]
    log, _ = play_steps(tmp_path, "check comfort note read\n", before=run("rich", True), name="again")
    assert said(log, "check comfort note read") == ["new"]


@pytest.mark.parametrize("kind", ["ACADEMIC", "DNS"])
def test_dns_jobs_pay_like_academic_ones(kind):
    text = (TREE / "uplink/src/game/data/data.h").read_text(encoding="latin-1")
    assert re.search(rf"^#define\s+PAYMENT_MISSION_CHANGEDATA_{kind}\s+(\d+)", text, re.MULTILINE).group(1) == "1000"
