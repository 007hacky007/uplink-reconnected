"""A click on a security system in the Connection Analyser starts the best program, and Killers are slow."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("analyserlink")]

LINK = "check comfort link "
KINDS = ["Proxy", "Firewall", "Encryption", "Sentry", "B.Monitor"]
# Ticks for each system on the server: the analysis, and a Disable
TICKS = {"Proxy": (50, 100), "Firewall": (40, 80), "Encryption": (40, 90), "Sentry": (40, 90), "B.Monitor": (40, 90)}
NOTHING = ["without", "off", "bypassed", "disabled"]
LEFT = {"without": "on", "off": "on", "bypassed": "bypassed", "disabled": "off"}

GAMES = {
    "link": "".join(f"{LINK}{step}\n" for step in ("bypass", "low", "disable", "none", *(f"nothing:{n}" for n in NOTHING), "hand", "ram")),
    "killer": f"{LINK}killer\n",
    "shop": f"{LINK}shop\n{LINK}owned\n",
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("analyserlink")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


@pytest.mark.parametrize("systems", [1, 4, 8])
@pytest.mark.parametrize("kind", KINDS)
def test_killer_takes_twice_a_disable(run, kind, systems):
    analysis, disable = TICKS[kind]
    line = said(run("killer"), f"check comfort link killer {kind} {systems}:")[0]
    assert line == f"{analysis * systems} {2 * disable * systems} off"


@pytest.mark.parametrize("kind", [*KINDS, "Monitor"])
def test_link_starts_the_best_bypass(run, kind):
    """It has 1, 3 and 5, and also a Disable and a Killer."""
    assert f"{kind}_Bypass v5, bypassed, hand empty, no trace, no box" in said(run("link"), "check comfort link bypass")


def test_link_starts_a_bypass_that_is_too_low(run):
    """Trying it is the player's risk. Nobody says anything about the level."""
    assert said(run("link"), "check comfort link low") == ["Proxy_Bypass v1, on, hand empty, no trace, no box"]


@pytest.mark.parametrize("kind", KINDS)
def test_link_opens_a_disable_and_waits(run, kind):
    index = KINDS.index(kind)
    opened = said(run("link"), "check comfort link disable")
    assert opened[index] == f"{kind}_Disable v4, on, hand empty, no trace, no box"
    line = said(run("link"), "check comfort link waits")[index]
    progress, across, down = re.match(r"(\d+), (-?\d+) (-?\d+) from the system", line).groups()
    assert progress == "0"
    assert abs(int(across)) <= 150 and abs(int(down)) <= 60
    assert line.endswith("then off")  # after a click on its button, as by hand


def test_link_never_starts_a_killer(run):
    line = said(run("link"), "check comfort link none")[0]
    assert line.startswith("nothing, on, hand empty, no trace, ")


def test_link_without_a_program(run):
    assert said(run("link"), "check comfort link none")[0].endswith("You have no Bypass or Disable for this system.")


@pytest.mark.parametrize("why", NOTHING)
def test_link_does_nothing(run, why):
    assert said(run("link"), f"check comfort link nothing {why}:") == [f"nothing, {LEFT[why]}, hand empty, no trace, no box"]


def test_program_in_the_hand_first(run):
    assert said(run("link"), "check comfort link hand") == ["Proxy_Bypass v1, bypassed, hand empty, no trace, no box, 1 running"]


def test_link_without_memory_for_the_program(run):
    line = said(run("link"), "check comfort link ram")[0]
    assert line.startswith("nothing, on, hand empty, no trace, ") and not line.endswith("no box")


def test_upgrade_is_sold_once(run):
    assert said(run("shop"), "check comfort link shop") == ["offered for 10000, not offered, a row, on off on, 1 ram"]


def test_upgrade_is_in_the_saved_game(run, tmp_path):
    assert said(run("shop"), "check comfort link owned") == ["yes, on"]
    again = play_steps(tmp_path, f"{LINK}owned\n", run("shop", home=True), "analyserlink-again")[0]
    assert said(again, "check comfort link owned") == ["yes, on"]
