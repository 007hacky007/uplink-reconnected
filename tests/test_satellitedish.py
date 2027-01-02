"""The dish of the player: how it is bought and moved, and what it is worth when somebody follows the line."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("satellitedish")]
CHECK = "check satellite dish "


def steps(*names):
    return "".join(f"{CHECK}{name}\n" for name in names)


GAMES = {
    "buy": steps("noslot", "buy")
    + steps("cities")
    + "pause 1500\npicture dish-cities\n"
    + steps("installed", "route", "move", "array", "lost"),
    "trace": steps("trace:satellite", "trace:place", "scrambler:1", "scrambler:2", "jammer", "late", "investigation", "station"),
    "hop": steps("hop", "loaded"),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("dish")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in GAMES.items()}
    return lambda name: played[name].result()[0]


def test_no_slot_no_dish(run):
    assert said(run("buy"), "check satellite noslot") == ["You cannot fit this SATA II device in your gateway.;0 cities;0 credits"]


def test_buy_a_dish_for_a_city(run):
    """Every city of the map says what it reaches, and nothing is paid before one is chosen."""
    cities, before, paid, when = said(run("buy"), "check satellite buy")[0].split(";")
    assert cities in ("8 cities", "16 cities") and before == "0 credits"
    assert paid == "55000 credits" and when == "not there yet"
    assert said(run("buy"), "check satellite installed") == ["level 1, stands in the city, can be used"]


def test_direct_route(run):
    """Gateway and satellite, nothing between them."""
    assert said(run("buy"), "check satellite route") == [
        "direct open, with a hop: The dish talks to the satellite directly. Take out the places between."
    ]


def test_move_takes_a_day(run):
    assert said(run("buy"), "check satellite move") == ["offered;2000 credits;nothing for a day;then it stands in the other city"]


def test_array_takes_the_slot_of_the_dish(run):
    assert said(run("buy"), "check satellite array") == ["140000 credits;level 2;same city;1 device"]


def test_lost_gateway_loses_the_line(run):
    assert said(run("buy"), "check satellite lost") == ["Loss of signal;level 0"]


@pytest.mark.parametrize(("target", "seconds"), [("satellite", 63), ("place", 90)])
def test_live_trace_63_and_90(run, target, seconds):
    """Counted from the alarm, and the Trace Tracker knows it from the beginning."""
    took, shown = numbers(said(run("trace"), f"check satellite trace {target}:")[0])
    assert abs(took - seconds) <= 2 and abs(shown - seconds) <= 1


@pytest.mark.parametrize(("version", "seconds"), [(1, 103), (2, 143)])
def test_scrambler_adds_40_and_80(run, version, seconds):
    """Once for each connection."""
    assert abs(numbers(said(run("trace"), f"check satellite scrambler {version}:")[0])[0] - seconds) <= 2


def test_jammer_works(run):
    assert abs(numbers(said(run("trace"), "check satellite jammer")[0])[0] - 78) <= 2


def test_login_is_only_lost_when_it_was_late(run):
    assert said(run("trace"), "check satellite late") == ["after 20 s: kept, after 40 s: changed"]


def test_no_investigation_from_direct_logs(run):
    """20 visits with a trace, and then 30 days."""
    assert said(run("trace"), "check satellite investigation") == ["20 visits, 0 suspicious logs, 0 with an address, 0 mails"]


def test_station_log_kept_or_deleted(run):
    assert said(run("trace"), "check satellite station") == ["kept: found, deleted: not found"]


def test_array_hops_without_rent(run):
    assert said(run("hop"), "check satellite array hop") == ["dish: no, array: yes, same place"]


def test_dish_is_saved(run):
    assert said(run("hop"), "check satellite dish loaded") == ["the same city"]
