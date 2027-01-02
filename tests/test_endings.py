"""What can end a career, and that the game says so before. SPOILERS"""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("endings")]
OVER = "pause 500\nquit\n"  # the gateway is gone, so nobody can leave as usual
PAGES = {"hacked": "caught hacking", "fine": "You have refused to pay a fine", "trap3": "too far and too deep", "trap4": "destruction of Darwinia"}


def ending(*steps):
    return "".join(f"check comfort ending {step}\n" for step in steps)


GAMES = {
    "fine": ending("trap2:without", "trap2:router", "trap2:out"),
    "stories": ending("trap3:mail", "trap3:offered", "trap3:accepted", "trap4:news"),
    "pages": ending(*(f"page:{kind}" for kind in PAGES)),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("endings")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play, folder, name, NEW_GAME + steps + OVER) for name, steps in GAMES.items()}
    return lambda name, step: said(played[name].result()[0], f"check comfort ending {step}:")[0]


def test_trap2_without_it(run):
    assert run("fine", "trap2 without") == "game over"


def test_trap2_way_out(run):
    assert run("fine", "trap2 out") == "goes on, mail Gateway seizure"


def test_trap2_router_does_not_help(run):
    assert run("fine", "trap2 router") == "game over"


def test_trap2_in_a_saved_game(tmp_path):
    """Nothing in the saved game is new, so this is also how a game of 1.4 goes on."""
    log, home = play_steps(tmp_path, ending("trap2:save"), name="first")
    assert said(log, "check comfort ending trap2 save:") == ["they are coming"]
    log, _ = play(tmp_path, "second", ENTER + ending("trap2:loaded") + OVER, home)
    assert said(log, "check comfort ending trap2 loaded:") == ["goes on, mail Gateway seizure"]


def test_trap3_mail_says_it(run):
    assert "as soon as a trace starts there, we have to cut you off for good" in run("stories", "trap3 mail")


def test_trap3_only_after_accepting(run):
    assert run("stories", "trap3 offered") == "goes on"
    assert run("stories", "trap3 accepted") == "game over"


def test_trap4_news_says_it(run):
    assert "look closely at every agent who is caught anywhere" in run("stories", "trap4 news")


def test_trap4_rule_stays(run):
    assert run("stories", "trap4 news").startswith("goes on, game over; ")


@pytest.mark.parametrize("page", PAGES)
def test_each_ending_has_its_text(run, page):
    text = run("pages", f"page {page}")
    assert PAGES[page] in text and all(other not in text for kind, other in PAGES.items() if kind != page)


def test_fine_has_its_own_ending(run):
    assert "You have refused to pay a fine" in run("pages", "page fine") and "hacking" not in run("pages", "page fine")


@pytest.mark.parametrize("page", PAGES)
def test_exit_button_waits(run, page):
    """Not there after 2 seconds, there after 6."""
    assert 2 < float(re.match(r"button after (\S+),", run("pages", f"page {page}")).group(1)) <= 6
