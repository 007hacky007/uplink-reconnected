"""The Downlink_Recorder and the Orbit_Planner."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests import satellites
from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitetools")]
CHECK = "check satellite tools "


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "recorder": steps("record:1", "record:2", "nolock", "cut", "full", "quiet", "text") + "pause 1000\npicture recorder\n",
    "planner": steps("passes", "satellite", "mark", "cities", "nodish", "far")
    + steps("show")
    + "pause 1500\npicture planner\n"
    + steps("showcities")
    + "pause 1500\npicture planner-cities\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("tools")
    with ThreadPoolExecutor(2) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name].result()[0]


@pytest.mark.parametrize(("version", "seconds"), [(1, 240), (2, 120)])
def test_recording_takes_4_or_2_minutes(run, version, seconds):
    took, title, size = said(run("recorder"), f"check satellite record {version}:")[0].split(";")
    assert abs(int(took) - seconds) <= 1 and title == "downlink_NAME.rec" and size == "1 GB"


def test_recorder_needs_a_lock(run):
    assert said(run("recorder"), "check satellite nolock") == ["No signal. Lock one with the SDR_Tuner."]


def test_recording_that_was_cut_begins_anew(run):
    assert said(run("recorder"), "check satellite cut short") == ["50 percent, 0 percent, 0 files"]


def test_recording_with_full_memory(run):
    """It waits until there is room."""
    assert said(run("recorder"), "check satellite full record") == ["Your storage is full. Make room for 1 GB.;0 files;then 1 file"]


def test_recording_leaves_no_log_and_no_trace(run):
    assert said(run("recorder"), "check satellite quiet record") == ["0 logs, no trace, no connection"]


def test_recording_can_be_read(run):
    """Of every satellite another text, and never the same as on other servers."""
    lines = said(run("recorder"), "check satellite text")
    assert len(lines) == 10 and len(set(lines)) >= 6 and all(len(line) > 40 for line in lines)


def passes_by_hand(line, place, hold):
    """All common passes of at least 4 minutes, from the best station, in steps of 5 seconds."""
    begin, *spots = line
    stations = list(zip(spots[::2], spots[1::2], strict=True))
    found = []
    for slot in range(7):
        now = {}
        for second in range(begin - 900, begin + 2 * 86400, 5):
            here = satellites.position(slot, second)
            for index, station in enumerate(stations):
                inside = max(satellites.distance(here, station), satellites.distance(here, place)) <= hold
                if inside:
                    now.setdefault(index, second)
                elif index in now:
                    start = now.pop(index)
                    if second - start >= 240 and second > begin:
                        found.append((slot, index, start, second))
    return found


def test_planner_lists_ten_passes(run):
    """Every row is right, each pass is there once with the station that holds it longest, and none is missing."""
    log = run("planner")
    begin, hold, x, y, *stations = (float(n) for n in said(log, "check satellite passes at")[0].split())
    rows = [numbers(row) for row in said(log, "check satellite passes row")]
    assert len(rows) == 10 and rows == sorted(rows, key=lambda row: row[2])
    expected = passes_by_hand([int(begin), *stations], (x, y), hold)
    for slot, station, start, end in rows:
        same = [e for e in expected if e[0] == slot and e[2] < end and e[3] > start]
        best = max(e[3] - e[2] for e in same)
        assert abs(best - (end - start)) <= 12
        assert any(e[1] == station and abs(e[2] - start) <= 6 and abs(e[3] - end) <= 6 for e in same)
    for slot, _station, start, end in expected:
        if end < rows[-1][2] and end - start >= 252:
            assert any(row[0] == slot and row[2] < end and row[3] > start for row in rows)


def test_planner_takes_satellites_as_target(run):
    assert said(run("planner"), "check satellite over it") == ["10 rows, all of this satellite"]


def test_planner_marks_for_the_clock(run):
    """A click marks it, and the clock goes back to normal one minute before. Marking costs nothing."""
    assert said(run("planner"), "check satellite marked") == ["not marked, marked, 60 s before, 0 credits"]


def test_planner_shows_cities(run):
    """The same for every city where a dish can stand, also for somebody who has none."""
    cities, right = numbers(said(run("planner"), "check satellite cities")[0])
    assert cities in (8, 16) and right == cities


def test_planner_uses_the_dish_that_is_there(run):
    assert said(run("planner"), "check satellite nodish") == ["without: no row, with: some rows from the dish"]


def test_planner_is_quick(run):
    """All rows and all cities together in less than a third of a second."""
    assert numbers(said(run("planner"), "check satellite far")[0])[0] < 330


@pytest.mark.parametrize("what", ["planner", "cities"])
def test_planner_can_be_seen(run, what):
    assert said(run("planner"), f"check satellite seen {what}") == ["visible"]
