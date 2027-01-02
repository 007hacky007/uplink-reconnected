"""How different kinds of agents live for three times 60 days: a job on every second day."""

import re

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("days"),
]
NAMES = "jobs percent lowest open refused offers contracts races mails".split()


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder, done = tmp_path_factory.mktemp("days"), {}

    def report(profile):
        if profile not in done:
            done[profile] = play_steps(folder, f"check world days {profile}\n", None, profile)[0]
        return done[profile]

    return report


def periods(report):
    lines = said(report, "check days")
    assert len(lines) == 3, report[-3:]
    return [dict(zip(NAMES, map(int, re.findall(r"-?\d+", line)), strict=True)) for line in lines]


def test_careful_agent_is_disliked_by_nobody(run):
    """All logs deleted. One more visit without that shows that somebody would notice. Clients may
    still refuse an agent of the other side, that is what a reputation is for."""
    for period in periods(run("careful")):
        assert period["jobs"] >= 28 and period["lowest"] == 0 and period["open"] >= 70
    assert numbers(said(run("careful"), "check careless")[0])[0] <= -20


def test_agent_who_ignores_everything_earns_as_before(run):
    for period in periods(run("ignores")):
        assert period["jobs"] >= 28 and 100 <= period["percent"] <= 108


def test_friends_pay_a_fifth_more_at_most(run):
    """All offers, contracts and bets taken, and always the job with the highest bonus."""
    found = periods(run("friends"))
    assert all(period["jobs"] >= 28 and 100 < period["percent"] <= 120 for period in found)
    assert sum(period["offers"] for period in found) >= 5 and sum(period["contracts"] for period in found) >= 1


def test_disliked_agent_has_enough_jobs(run):
    """Five companies hostile all the time. The worst day of 30 had 69 to 97% of the jobs open in 12 tries."""
    found = periods(run("disliked"))
    assert all(period["open"] >= 60 for period in found) and sum(period["refused"] for period in found) > 0


def test_no_text_returns_within_20_jobs(run):
    files, again = numbers(said(run("texts"), "check days texts")[0])
    assert files >= 15 and again == 0


def test_mail_about_planting_names_the_firewall(run):
    assert "firewall" in said(run("planting"), "check days planting")[0]
