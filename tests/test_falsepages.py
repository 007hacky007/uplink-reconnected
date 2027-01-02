"""The DNS Poisoner, the false pages and the jobs that need them."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("falsepages")]


def page(*steps):
    return "".join(f"check address page {step}\n" for step in steps)


def job(tier, version):
    """From the offer to the money, by clicks."""
    return f"""{page(f"accept{tier}", "route")}pause 300
check run DNS_Poisoner {version}
wait dnspoisoner_go *
wait dnspoisoner_status * = Detector level*
click dnspoisoner_go *
wait dnspoisoner_status * = Changing the record*
gone dnspoisoner_go *
pause 300
picture server
{page("leave", *["more"] * 6)}pause 500
text dnspoisoner_page *
picture home
click hud_pc
pause 800
picture control
click dnspoisoner_fetch *
wait dnspoisoner_status * = *
pause 300
{page("report")}"""


GAMES = {
    "numbers": page("where", "visitors", "found"), "money": page("caught", "fetch", "words"), "rest": page("clock", "mine", "crowd", "gone", "full"),
    "drawn": page("drawn"), "saved": page("save"), "four": job(4, 1), "six": job(6, 2),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("falsepages")
    with ThreadPoolExecutor(5) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def told(run, name, start):
    return said(run(name), f"check address page {start}")


def test_only_on_name_servers_and_three_at_most(run):
    line = told(run, "numbers", "where")[0]
    assert line == ("Only on the name server of a company|Denied access by Proxy Server|done|Your page is there already|done|done|"
                    "Three pages are enough, Uplink 0, levels 1 1")


def test_it_leaves_a_log(run):
    assert told(run, "numbers", "log") == ["there, from the last hop, quiet"]


def test_visitors_come(run):
    average, soonest, latest = numbers(told(run, "numbers", "visitors")[0])
    assert 28 <= average <= 32 and 20 <= soonest and latest <= 40


@pytest.mark.parametrize("level", [1, 2, 3])
def test_when_it_is_found(run, level):
    found = {}
    for line in told(run, "numbers", "level"):
        one, version, fifth, _, eighth, _ = numbers(line)
        found[one, version] = fifth, eighth
    fifth, eighth = found[level, level]
    assert fifth <= 4 and 28 <= eighth <= 50
    if level > 1:
        assert found[level, level - 1][1] > eighth  # an older program is a risk


def test_found_with_a_log(run):
    assert "with log: 0 pages, job gone, 1 mail, 1 fines, opinion falls, record longer" in told(run, "money", "found")


@pytest.mark.parametrize("case", ["no log", "a changed log"])
def test_found_without_a_log(run, case):
    line = next(line for line in told(run, "money", "found") if line.startswith(f"with {case}: "))
    assert line.split(": ")[1].startswith("0 pages, job gone, 1 mail, 0 fines") and line.endswith("record same")


@pytest.mark.parametrize("more,paid", [(-1, 0), (0, 10000), (3, 13000), (6, 14000), (30, 14000)])
def test_list_is_taken_from_home(run, more, paid):
    line = next(line for line in told(run, "money", "fetch") if line.startswith(f"{more} more: "))
    done = "completed" if paid else "not completed"
    assert line == (f"{more} more: Only from home, Nobody was there yet, done, 0 pages, {more} logins more to read, "
                    f"names the company, {done}, paid {paid}")


def test_full_memory_keeps_the_page(run):
    assert told(run, "rest", "full:") == ["Not enough free storage, 1 pages, 3 logins"]


def test_clock_stops_when_there_are_enough(run):
    assert told(run, "rest", "clock") == ["fast, then normal, then fast"]


def test_sometimes_a_login_for_me(run):
    """Only where somebody works on another computer of that company."""
    got, few, wrong = numbers(told(run, "rest", "mine")[0])
    assert 25 <= got <= 105 and few == 0 and wrong == 0  # one in three of 200; 27 tries gave 44 to 79, and one 95
    _, possible, companies = numbers(told(run, "rest", "staff")[2])
    assert possible >= 0.8 * companies  # the big ones. Rarely one has nobody but administrators, 18 of 19


def test_visitors_do_not_use_up_the_names(run):
    """There are 1200 first names for men, and a game that has none left would end."""
    assert numbers(told(run, "rest", "crowd")[0])[0] >= 6000


def test_company_is_gone(run):
    assert told(run, "rest", "gone:") == ["0 pages, 0 jobs"]


def test_own_address_does_not_matter(run):
    assert told(run, "rest", "moved:") == ["1 pages, 2 logins"]


def test_noticed_hack_makes_them_look(run):
    assert told(run, "rest", "noticed") == ["35"]


def test_targets(run):
    """Never a partner, of the right size, and no other agent races for it."""
    assert told(run, "drawn", "drawn") == ["many, partners 0, wrong size 0, raced 0"]


@pytest.mark.parametrize("tier", [4, 6])
def test_every_sixth_job_of_the_tier(run, tier):
    line = next(line for line in told(run, "drawn", "share") if line.startswith(f"tier {tier}"))
    assert 10 <= int(line.split(": ")[1]) <= 24


def test_page_is_saved(run, tmp_path):
    before = told(run, "saved", "save")[0]
    log, _ = play_steps(tmp_path, page("loaded"), before=run("saved", home=True), name="loaded")
    assert before != "none" and said(log, "check address page loaded") == [before]


@pytest.mark.parametrize("name", ["four", "six"])
def test_job_from_start_to_end(run, name):
    log = run(name)
    assert any(line.startswith("text dnspoisoner_page *") or " = 6 logins" in line for line in log)
    assert said(log, "check address page report") == ["yes, paid yes"]


def test_words_of_the_job(run):
    text = told(run, "money", "words")[0]
    assert "another 10 percent, up to 4 logins" in text and "leaves a log" in text and "every 20 to 40 minutes" in text
