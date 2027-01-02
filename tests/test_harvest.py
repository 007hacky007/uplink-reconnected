"""Packet Sniffer, Intrusion Detector and the jobs that collect traffic.

Checks that do not disturb each other share a game, and the games run side by side.
"""

import random
import re
from concurrent.futures import ThreadPoolExecutor
from statistics import mean

import pytest

from tests.jobs import numbers, old_save, play_steps, said  # noqa: F401
from tests.test_play import TREE

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("harvest")]

TOOL = """
check new agent 5
check new sniff place 1
check run Packet_Sniffer 1
wait packetsniffer_go *
click packetsniffer_go *
wait packetsniffer_status * = Collecting*
check new sniff state
pause 6000
picture stream
check new sniff leave
pause 1000
date 2
pause 1000
wait packetsniffer_post * = 2 GB*
picture list
check new sniff back
wait packetsniffer_collect *
click packetsniffer_collect *
pause 500
check new sniff state
click packetsniffer_remove *
wait packetsniffer_go *
check new sniff state
check run IP_Probe 3
wait probe_go *
click probe_go *
wait probe_display * = Results*
click hud_analyser
wait analyser_system 0
pause 5000
check new sniff shown
picture analyser
"""

# A job of tier 4, both visits under a trace and with bought tools only
VISIT = """
check new harvest route
pause 300
wait useridscreen_proceed
"""
RUN = f"""
check new agent 4
check new harvest accept
{VISIT}check run Password_Breaker 1
pause 300
click useridscreen_code
wait useridscreen_code = rosebud
pause 200
click useridscreen_proceed
pause 1000
check run Packet_Sniffer 1
wait packetsniffer_go *
click packetsniffer_go *
wait packetsniffer_status * = Collecting*
check trace
check new harvest leave
pause 1000
date 4
pause 3000
{VISIT}click useridscreen_code 0
pause 800
click useridscreen_proceed
pause 1000
wait packetsniffer_collect *
click packetsniffer_collect *
wait packetsniffer_status * = Copied*
click packetsniffer_remove *
wait packetsniffer_go *
check trace
check new harvest leave
check new harvest report
"""

GAMES = {
    "run": RUN,
    "jobs": "check new agent 5\ncheck new harvest many\ncheck new harvest tiers\ncheck new harvest extra\ncheck new harvest little\n"
            "check new harvest old\ncheck new harvest foreign\ncheck new harvest found\ncheck new harvest safe\ncheck new harvest words\n",
    "talk": "check new agent 5\ncheck new harvest talk\nwait contact_question 3 = I want more money*\nwait contact_question 6 = OK, agreed*\n"
            "wait contact_question 7 = No thanks*\nbuttons\npicture talk\n"
            "click contact_question 7\ngone contact_title\ngone contact_question 7\ngone contact_questionb 7\ngone contact_question 6\npause 100\n",
    "tool": TOOL,
    "days": "check new sniff all\n",
    "keep": "check new sniff place 1\ncheck new sniff install\ncheck new sniff leave\ncheck new sniff state\n"
            "date 3\npause 3000\ncheck new sniff state\n",
    "rest": "check new sniff levels\ncheck new sniff six\ncheck new sniff gone\ncheck new sniff full\ncheck new sniff merged\ncheck new sniff sentry\n"
            "check new sniff found\ncheck new sniff noticed\ncheck new sniff warned\ncheck new sniff logins\ncheck new sniff others\n",
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("harvest")
    with ThreadPoolExecutor(7) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}


def simulate(level, version, runs=6000):
    """How many of a hundred sniffers are found in the first four days, and on which day on average."""
    text = (TREE / "uplink/src/game/data/data.h").read_text(encoding="latin-1")
    number = {name: float(value) for name, value in re.findall(r"^#define\s+(SNIFFER_\w+)\s+([\d.]+)", text, re.MULTILINE)}
    daily = number["SNIFFER_BASE"] + number["SNIFFER_PERLEVEL"] * level - number["SNIFFER_PERVERSION"] * (version - 1)
    chance = random.Random(7)
    days = []
    for _ in range(runs):
        suspicion, day = 0.0, 0
        while suspicion < 100:
            suspicion += max(number["SNIFFER_LEAST"], daily) * chance.uniform(number["SNIFFER_LOW"], number["SNIFFER_HIGH"])
            day += 1
        days.append(day)
    return 100 * sum(day <= 4 for day in days) / runs, mean(days)


def test_suspicion_in_the_game_is_that_of_the_design(games):
    lines = said(games["days"].result()[0], "check sniffer")
    assert len(lines) == 9
    for line in lines:
        level, version, runs, early, middle = numbers(line)
        expected_early, expected_middle = simulate(level, version)
        assert runs == 2000 and abs(early - expected_early) <= 4 and abs(middle - expected_middle) < 0.4, line


def test_detector_follows_from_the_kind_and_size(games):
    # Internal services below and from size 60, networks up to and from size 65, mainframe, public server
    assert numbers(said(games["rest"].result()[0], "check levels")[0]) == [1, 2, 2, 3, 3, 0]


def test_three_days_at_once_are_three_steps_and_are_saved(games, tmp_path):
    report, home = games["keep"].result()
    fresh, later = (numbers(line) for line in said(report, "check sniff"))
    assert fresh[:3] == [1, 0, 0]
    assert later[:2] == [1, 3] and 3 * 17 * 0.3 * 10 <= later[2] <= 3 * 17 * 1.7 * 10  # tenths
    report, _ = play_steps(tmp_path, "check new sniff loaded\ncheck new sniff state\ndate 1\npause 3000\ncheck new sniff state\n", home)
    again, next_day = (numbers(line) for line in said(report, "check sniff"))
    assert again[:2] == later[:2] and abs(again[2] - later[2]) <= 1  # saved in hundredths
    assert next_day[1] == 4 and next_day[2] > later[2]


def test_player_installs_collects_and_removes(games):
    placed, emptied, removed = (numbers(line) for line in said(games["tool"].result()[0], "check sniff"))
    assert placed[:2] == [1, 0] and placed[3] == 0
    assert emptied[:2] == [1, 0] and emptied[3:5] == [1, 2]  # one file of 2 GB, the sniffer stays
    assert removed[0] == 0 and removed[3:5] == [1, 2]


def test_probe_and_analyser_show_the_detector(games):
    assert said(games["tool"].result()[0], "check shown") == ["probe yes, analyser yes"]


def test_sixth_sniffer_is_refused(games):
    assert said(games["rest"].result()[0], "check six") == ["Five are enough, posts 5"]


def test_computer_that_is_gone_takes_its_sniffer_along(games):
    assert said(games["rest"].result()[0], "check gone") == ["posts 4"]


def test_capture_waits_when_the_memory_is_full(games):
    assert said(games["rest"].result()[0], "check full") == ["Not enough free storage, days 3"]


def test_parts_become_one_file(games):
    """Only traffic from after the order belongs to it, so an older part stays apart.  Without room for one file there are two."""
    assert said(games["rest"].result()[0], "check merged") == ["0: 6 GB", "1: 6 GB for the job", "2: 1 GB and 5 GB for the job", "3: 1 GB and 2 GB"]


def test_sentry_does_not_bring_it_back(games):
    assert said(games["rest"].result()[0], "check sentry") == ["posts 0, new files 0"]


def test_found_sniffer_marks_its_log(games):
    assert said(games["rest"].result()[0], "check found") == ["posts 0, suspicious 1", "posts 0, suspicious 0"]  # log there, log deleted


def test_noticed_hack_adds_to_the_suspicion(games):
    assert said(games["rest"].result()[0], "check noticed") == ["before 0, after 25"]


def test_one_capture_in_three_holds_a_login(games):
    captures, logins, usable, short = numbers(said(games["rest"].result()[0], "check logins")[0])
    assert captures == 300 and 70 < logins < 130 and usable == logins
    assert short == 0  # not after a single day


def test_login_is_never_that_of_a_customer_or_administrator(games):
    logins, banks, admins = numbers(said(games["rest"].result()[0], "check others")[0])
    assert logins > 100 and banks == admins == 0


def test_job_says_that_the_traffic_has_to_be_one_file(games):
    assert "in one file" in said(games["jobs"].result()[0], "check text")[0]


def test_administrator_may_be_there_when_the_bar_is_nearly_full(games):
    calm, warned = numbers(said(games["rest"].result()[0], "check warned")[0])
    assert calm == 0 and 60 < warned < 140  # of 200 visits


def test_thousand_harvest_jobs_can_be_done(games):
    made, impossible, twice, smallest, largest, three = numbers(said(games["jobs"].result()[0], "check harvests")[0])
    assert (made, impossible, twice) == (1000, 0, 0)
    assert 45 <= smallest and largest <= 59 and 280 <= three <= 390


def test_harvest_is_offered_in_tier_4(games):
    found, made = numbers(said(games["jobs"].result()[0], "check share")[0])
    assert made > 300 and 0.10 < found / made < 0.40


def test_harvest_from_start_to_end(games):
    report = games["run"].result()[0]
    agreed, days = numbers(said(report, "check agreed")[0])
    assert agreed > 0 and days == 14
    assert said(report, "check report") == [f"yes, paid {agreed}, missions 0"]
    assert len(said(report, "check trace")) == 2 and all(line.startswith("runs") for line in said(report, "check trace"))


def test_extra_traffic_pays(games):
    base, six, nine = numbers(said(games["jobs"].result()[0], "check extra")[0])
    assert six == pytest.approx(base * 1.30, abs=1) and nine == pytest.approx(base * 1.45, abs=1)


def test_too_little_is_refused(games):
    assert said(games["jobs"].result()[0], "check little") == ["no, missing 1 yes, missions 1"]


def test_only_new_traffic_of_that_system_counts(games):
    assert said(games["jobs"].result()[0], "check old") == ["no, missions 1"]
    assert said(games["jobs"].result()[0], "check foreign") == ["no, missions 1"]


def test_found_sniffer_ends_the_job(games):
    assert said(games["jobs"].result()[0], "check found missions") == ["0, mails 1, rating down yes"]


def test_who_has_the_traffic_already_can_still_send_it(games):
    assert said(games["jobs"].result()[0], "check safe") == ["missions 1, then yes"]


def test_no_question_stays_when_the_talk_is_over(games):
    assert "pause 100" in games["talk"].result()[0]


def test_no_payment_in_advance(games):
    report = games["talk"].result()[0]
    assert any("[contact_question 6]" in line for line in report)
    assert not any("[contact_question 4]" in line or "[contact_question 5]" in line for line in report)
