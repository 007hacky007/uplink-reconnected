"""What traces, logs, framing, break-ins and the police do. Written before the player had an address of
their own, and it has to say the same afterwards, except for the one line that is marked."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import said
from tests.test_improved import NEW_GAME
from tests.test_play import LEAVE, play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("addressbefore")]
OVER = "pause 500\nquit\n"  # no gateway is left, so nobody can leave as usual
GAMES = {
    "live": (("live",), LEAVE), "passive": (("passive",), LEAVE), "blame": (("blame", "tools", "ways"), LEAVE),
    "nuked": (("nuked", "console"), OVER), "police": (("police",), OVER),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("before")
    with ThreadPoolExecutor(5) as pool:
        played = {name: pool.submit(play, folder, name, NEW_GAME + "".join(f"check address before {step}\n" for step in steps) + end)
                  for name, (steps, end) in GAMES.items()}
    return lambda name, start: said(played[name].result()[0], f"check address {start}")


FINE, LEGAL, TACTICAL = "1 fines, police in -1", "0 fines, police in 180", "0 fines, police in 5"
# Hops, whether the player has an administrator's login on one of them: what the tracker shows at the start, seconds until they are caught
TRACES = {
    (0, False): (4, 1), (1, False): (6, 3), (1, True): (14, 11), (5, False): (14, 13), (5, True): (22, 21), (12, False): (28, 29), (12, True): (36, 37),
}


@pytest.mark.parametrize("action,follows", [("fine", FINE), ("legal", LEGAL), ("tactical", TACTICAL)])
@pytest.mark.parametrize("hops,account", TRACES)
def test_live_trace(run, action, follows, hops, account):
    shown, took = TRACES[hops, account]
    line = f"{action} {hops} hops, {'account' if account else 'no account'}: shown {shown}, took {took}, cut, {follows}"
    assert line in run("live", "live")


@pytest.mark.parametrize("hops", [1, 2, 5])
@pytest.mark.parametrize("deleted", ["nothing", "target", "first", "middle", "last", "own"])
def test_passive_trace(run, hops, deleted):
    """Agents of rating 5, 8 and 10 look. Who has the least of them cannot follow a log over a private gateway."""
    line = next(line for line in run("passive", "passive") if line.startswith(f"{hops} hops, {deleted} deleted: "))
    found = deleted in ("nothing", "own")  # the own log is no help, the last address is enough
    wanted = "looks like the player; nobody; the player; the player" if found else "looks like nobody; nobody; nobody; nobody"
    assert line.split(": ")[1] == wanted


@pytest.mark.parametrize("case,wanted", [
    ("nothing", "game over after 6 minutes, old gateway 0, router 0"),
    ("router", "goes on after 181 minutes, old gateway 0, router 1"),
    ("auxiliary", "game over after 181 minutes, old gateway 0, router 0"),
    ("self destruct", "goes on after 181 minutes, old gateway 1, router 0"),
    ("auxiliary destroyed", "goes on after 181 minutes, old gateway 1, router 0"),
    ("unpaid fine", "game over after 181 minutes, old gateway 0, router 0"),
    ("self destruct after unpaid fine", "goes on after 181 minutes, old gateway 1, router 0"),
])
def test_police(run, case, wanted):
    assert f"{case}: {wanted}" in run("police", "police")


def test_framing_and_other_agents(run):
    log, entry = run("blame", "framing")
    assert log == "log made, found, points at the player, open, then settled"
    assert entry == "entry made, open, trail of the other agent leads home"
    assert run("blame", "agent found") == ["at home"]


def test_tools_on_logs(run):
    assert [line.rstrip() for line in run("blame", "deleter")] == [
        "v1: 2 logs, first deleted Unknown", "v2: 2 logs, first deleted", "v3: 2 logs, first there from InterNIC", "v4: 1 logs, first there from InterNIC"]


def test_traceroute_and_route_limit(run):
    assert run("blame", "ways:") == [
        "traceroute 6 places, 5 lines, starts at home; route of 5, delay as the sum, limiter accepts and refuses one less"]


def test_console_on_own_gateway(run):
    assert run("nuked", "console:") == ["with logs the same, without logs another"]


def test_old_log_after_self_destruct(run):
    """The one thing that has changed since: a gateway had no address of its own, and the log led to the player."""
    assert run("nuked", "nuked, then the log leads to:") == ["nobody"]
