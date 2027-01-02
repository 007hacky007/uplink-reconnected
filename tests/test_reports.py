"""What players have reported about older versions, tried in the running game."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, LEAVE, play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("reports")]

CHECK = "check comfort report "
PAUSE = "click hud_speed 0\npause 9000\nclick msgbox_close\npause 300\n"

GAMES = {
    "trail": f"{CHECK}trail\n",
    "logs": f"{CHECK}logs\n{CHECK}fast:on\npause 15000\n{CHECK}fast:off\n",
    "world": f"{CHECK}visitors\n{CHECK}myself\n{CHECK}sentry:on\n{CHECK}sentry:off\n",
    "mail": f"{CHECK}mail:write\npause 500\nat sendmail_send\npress left\nrelease left\npress left\nrelease left\npause 500\n{CHECK}mail:read\n",
    "pause": f"{CHECK}tracker:begin\npause 6000\n{CHECK}tracker:before\n{PAUSE}{CHECK}tracker:after\n"
    + f"{CHECK}voice:begin\npause 500\n{CHECK}voice:before\n{PAUSE}{CHECK}voice:after\npause 6000\n{CHECK}voice:later\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("reports")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_logs_that_point_at_each_other(run):
    """Every rating can follow them, and the game goes on for a month and at the highest speed."""
    assert said(run("logs"), "check comfort report logs")[0].endswith("in time")
    assert said(run("logs"), "check comfort report fast") == ["on", "off"]


def test_every_suspicious_log_is_followed_by_itself(run):
    """The repair for the two logs had joined them, and that made the player much easier to find."""
    assert said(run("trail"), "check comfort report trail") == ["1 2 3"]


def test_player_is_not_in_invented_logs(run):
    """Companies log visits that nobody made. The own gateway could be one of those visitors, with its inner number."""
    assert said(run("world"), "check comfort report visitors") == ["others only"]


def test_clock_goes_on_in_the_next_game(tmp_path):
    """A game that ends stands still, and the next one of the same run has to go on."""
    back = "click hud_mainmenu\nwait userid_proceed\npause 1000\n"
    clock = f"{CHECK}clock:begin\npause 1500\n{CHECK}clock:end\n"
    log, _ = play(tmp_path, "twice", f"{NEW_GAME}{clock}{CHECK}clock:pause\n{clock}{back}{ENTER}{clock}{LEAVE}")
    assert said(log, "check comfort report clock") == ["goes", "stands", "goes"]


def test_sent_twice_is_paid_once(run):
    price = re.search(r"for (\d+)$", said(run("mail"), "check comfort report mail written,")[0]).group(1)
    assert said(run("mail"), "check comfort report mail paid") == [f"{price}, 1 answers, 0 jobs"]


def test_nobody_is_paid_to_trace_themselves(run):
    line = said(run("world"), "check comfort report myself")[0]
    assert line.startswith("refused, still offered yes, ") and "instructions of the employer" in line


def test_trace_tracker_stands_still_in_a_pause(run):
    """Version 4 shows two times. The second one is its own clock."""
    before, after = (re.search(r"step (\d+), Trace: (\d+)s \((\d+)\)", said(run("pause"), f"check comfort report tracker {when}:")[0]).groups() for when in ("before", "after"))
    assert int(after[0]) - int(before[0]) <= 1  # the trace has not moved in the pause, but it can just before or after
    assert int(before[2]) - int(after[2]) <= 2


def test_voice_analyser_stands_still_in_a_pause(run):
    assert [said(run("pause"), f"check comfort report voice {when}:")[0] for when in ("before", "after", "later")] == ["busy", "busy", "ready"]


@pytest.mark.parametrize("sentry", ["on", "off"])
def test_file_of_a_sentry_is_never_lost_from_sight(run, sentry):
    """It comes back when the player leaves, also if the Sentry was switched off in the meantime. Otherwise nobody can delete it."""
    assert said(run("world"), f"check comfort report sentry {sentry}:") == ["hidden, then can be seen, still there for the client"]
