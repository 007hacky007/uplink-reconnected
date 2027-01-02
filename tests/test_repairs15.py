"""Repairs of version 1.5: money, notes, jobs, news and routes."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("repairs15")]
GAMES = {"ready": "check comfort ready now\n"}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("repairs15")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def told(run, name, start):
    return said(run(name), f"check comfort {start}")


def test_checks_are_there(run):
    assert "check comfort ready" in run("ready")
