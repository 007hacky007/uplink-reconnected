"""Bugs that the mod does not have any more.

Checks that do not disturb each other share a game, because a game takes most of the time.
"""

import pytest

from tests.test_improved import NEW_GAME
from tests.test_play import LEAVE, play, texts

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("fixes")]


@pytest.fixture
def run(tmp_path):
    return lambda script: play(tmp_path, "fix", NEW_GAME + script + LEAVE)[0]


def said(report, start):
    return [line[len(start) + 1 :] for line in report if line.startswith(start + " ")]


def test_tools(run):
    report = run("""
check bug memory
check bug tasks
check bug defrags
pause 500
check bug closelast
wait defrag_progress * = Finished
check bug tasks
check bug key
check bug newlog
check bug spam
pause 9000
check bug keyloaded
check bug logs
""")
    # Closing one Defrag leaves the other alone, and no file gets lost
    before, after = said(report, "check tasks")
    assert before.split(", ")[1] == after.split(", ")[1]
    # The LAN Agent takes the key that was clicked, not the one at the same place at home
    assert said(report, "check key") == ["remote"]
    assert said(report, "check log") == ["Blank Action"]
    title, letters, file = said(report, "check spam")[0].rsplit(", ", 2)
    assert title not in ("", "none") and int(letters.split()[0]) > 50 and file != "file none"


def test_connections(run):
    report = run("""
check bug route
click hud_keypad
wait bounce_filtertext
click bounce_close
check bug place
click hud_keypad
wait bounce_filtertext
click bounce_filtertext
type server
click bounce_filter
pause 500
check bug placegone
click bounce_reset
pause 500
check bug connection
click bounce_close
check bug place
check bug oldroute
check bug connection
""")
    # The filter hides InterNIC, and a saved route leaves out the place that is gone
    assert said(report, "check connection") == ["2", "1"]


def test_known_access_code_after_a_wrong_login(run):
    report = run("""
click dontruntutorial*
click linksscreen_link 2
click useridscreen_code 0
pause 800
text useridscreen_name
text useridscreen_code
click useridscreen_name
type nobody
click useridscreen_proceed
pause 1000
click useridscreen_code 0
pause 800
text useridscreen_name
text useridscreen_code
""")
    first, second = zip(texts(report, "useridscreen_name"), texts(report, "useridscreen_code"))
    assert first == second and first[0] == "neo"


def test_money_news_and_the_leader(run):
    report = run("""
check bug loan
check bug receiver
check bug gateways
check bug news
check bug leader
check bug debt
click msgbox_close
""")
    assert said(report, "check borrowed") == ["balance 6000, loan 6000, account 3000 and 3000"]
    assert said(report, "check repaid") == ["balance 3000, loan 3000, account 3000 and 3000"]
    assert said(report, "check poor")[0].startswith("balance 0, loan 2500")
    assert said(report, "check after")[0].endswith("account 0 and 2500")
    line, modem, better = (int(part.split()[-1]) for part in said(report, "check line")[0].split(", "))
    assert modem == line and better == min(99, 2 * line)
    kinds, bar = said(report, "check gateways")[0].split(", bar ")
    assert int(bar.split()[2]) == int(kinds) >= int(bar.split()[0])
    assert said(report, "check news") == ["contradicts 0, gaps 0, tells of the loss"]
    assert said(report, "check leader") == ["done no before, yes after"]
    assert said(report, "check debt") == ["-500, new gateways 0"]


def test_first_side_story_goes_in_order(run):
    report = run("""
scene 1 1 8
check bug aside
scene 1 1 1
scene 1 1 2
check bug aside
scene 1 1 8
check bug aside
check bug write
check bug aside
scene 1 1 4
check bug aside
check bug write
check bug aside
scene 1 1 5
check bug write
check bug aside
check bug write
check bug aside
scene 1 1 11
check bug aside
scene 1 1 8
check bug aside
check bug write
check bug aside
check bug nagicore.cpp
check bug aside
""")
    told = [[part.strip() for part in line.split("|")] for line in said(report, "check aside")]
    assert [line[0] for line in told[:3]] == ["Welcome to Uplink"] + ["A tribute to Musana"] * 2
    assert [line[0] for line in told[3:7]] == ["Further Instructions", "Mission WARNING", "Are you serious?", "En route to your Gateway"]
    assert told[7][0] == "En route to your Gateway" and told[7][2].split().count("7") == 1
    assert told[8][0] == "En route to your Gateway"  # Noonan's turn has not come
    assert [line[0] for line in told[9:]] == ["Mission Update", "Mission Update", "Your recent submission"]
    assert "9" not in told[10][2].split() and told[11][2].split().count("9") == 1
    assert int(told[3][1]) - int(told[2][1]) == 35000
    assert int(told[11][1]) - int(told[10][1]) == 40000


def test_defeat_of_revelation_has_its_screen(tmp_path):
    report = play(tmp_path, "fix", NEW_GAME + "check bug defeat\npause 3000\nbuttons\nquit\n")[0]
    assert any("revelationlost" in line for line in report)


def test_story_and_hunts(run):
    report = run("""
check bug hunt
check bug jury
check bug tech
check bug side
""")
    # One hunt for a player who is found twice on one computer
    assert said(report, "check hunts") == ["1 more"]
    # The first question does not use up the evidence
    assert said(report, "check jury") == ["The wrong person has been framed"] * 2
    assert said(report, "check tech") == ["disabler 1, bypasser 1"] * 2
    # The scene for a player who waits does not come after the choice
    assert said(report, "check act") == ["3 2"]
    assert said(report, "check victory") == ["yes"]


def test_raid_on_a_gateway_that_is_gone(run):
    assert said(run("check bug raid\n"), "check raid") == ["nobody"]


def test_second_gateway_is_lost_with_orders_for_it(run):
    report = run("check bug losegateway\n")
    assert said(report, "check lost") == ["gateways 1, address gone"]
    assert said(report, "check delivery") == ["cancelled yes, refund yes"]
    assert said(report, "check trail") == ["leads to 0"]


def test_only_a_dish_looks_like_one(run):
    """Every part for a PCIe slot had the picture of a dish, also the receiver of a faster modem."""
    report = run("check bug parts\npause 1500\npicture parts\n")
    assert said(report, "check part") == [
        "Microwave Receiver: gateway/tower.png", "Tracking Dish: gateway/sata.png", "q-Bit Receiver: gateway/card.png",
        "Phased Array: gateway/sata.png", "Liquid Nitrogen Manager: gateway/card.png", "Ice Kami: gateway/card.png"]
