"""What the jobs with satellites bring for each minute of play, and two months of them in the real game."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.test_balance import DATA, phishing

KINDS = ("listen", "picture", "fetch", "falsify", "lookaway", "burn")
TIER = {"listen": 4, "picture": 5, "fetch": 6, "falsify": 6, "lookaway": 7, "burn": 9}

# Minutes of play, as the diary of a careful agent shows them: the route and the way in, two
# thirds of the time for one server, and the logs at the target and at the InterNIC
SERVER = 0.5 + 2.2 + 0.7
MAIL = 0.3  # the answer to the client
ALL_FILES = 1.5  # to copy or delete every one
NETWORK = 1.6  # a local network is longer
FRAMING = 4.0  # a second server, and the criminal database

# The best ones of each tier: base of the payment, difficulty, minutes
OLD = {
    4: [("CHANGEDATA_CRIMINAL", 5, SERVER + MAIL), ("REMOVEUSER", 5, SERVER + MAIL + 1), ("FINDDATA_FINANCIAL", 5, SERVER + MAIL)],
    5: [("REMOVECOMPUTER", 6, SERVER + MAIL), ("STEALALLFILES", 6, SERVER + MAIL + ALL_FILES)],
    6: [("REMOVECOMPUTER", 7, SERVER + MAIL + NETWORK), ("STEALALLFILES", 7, SERVER + MAIL + NETWORK + ALL_FILES)],
    7: [("CHANGEACCOUNT", 8, SERVER + MAIL + 0.8), ("CLOSEACCOUNT", 8, SERVER + MAIL + 0.8), ("FRAMEUSER", 8, SERVER + MAIL + FRAMING)],
    9: [("FINDDATA_BANKACCOUNT", 10, SERVER + MAIL), ("FRAMEUSER", 10, SERVER + MAIL + FRAMING)],
}
RENT = 0.7  # find a pass in the timetable and pay for it
PASS = 1.3  # the fast clock, and the last minute before it rises
SKY = 0.4 + 0.4 + 0.5  # lock and connect, the login, the logs
WAIT = 0.4  # four to nine customers, half an hour each, with the fast clock
KEY = SERVER + 0.3  # from the internal server of the operator, and to decrypt it


@pytest.fixture(scope="module")
def number():
    found = {}
    for name in ("data.h", "satellitedata.h"):
        text = (DATA / name).read_text(encoding="latin-1")
        found.update(re.findall(r"^#define\s+(\w+)\s+\(?(-?\d+(?:\.\d+)?)f?\b", text, re.MULTILINE))
    return lambda name: float(found[name])


@pytest.fixture(scope="module")
def jobs():
    text = (DATA / "satellitedata.cpp").read_text()
    rows = re.findall(r"\{ (\d+), (\d+), (\d+) \},?\s*//", text[text.index("SATELLITE_JOBS [6]"):])
    return dict(zip(KINDS, [tuple(map(int, row)) for row in rows], strict=True))


def minutes(kind, dish):
    speed = 2 if dish else 1  # of the line
    work = {
        "listen": 0.3 + 2.0,  # no login and no logs, the recorder v2
        "picture": KEY + SKY + 0.2 + 0.4 / speed,
        "fetch": SKY + 0.5 + 4.5 * 1000 / (90 * speed) / 60,
        "falsify": SKY + 0.7 + 3.5 * 1000 / (90 * speed) / 60,
        "lookaway": KEY + SKY + 0.3 + 0.5,  # and the clock stops for the named pass
        "burn": KEY + SKY + 0.2,
    }[kind]
    return (0 if dish else RENT) + PASS + work + MAIL


@pytest.mark.parametrize("dish", [False, True], ids=["station", "dish"])
@pytest.mark.parametrize("kind", KINDS)
def test_income_for_each_minute(number, jobs, kind, dish):
    """Not more than 10 percent above the best of its tier, and not less than about two thirds of it."""
    _, difficulty, payment = jobs[kind]
    income = (payment * difficulty - (0 if dish else number("RENT_PRICE"))) / minutes(kind, dish)
    best = max(number(f"PAYMENT_MISSION_{old}") * hard / time for old, hard, time in OLD[TIER[kind]])
    print(f"{kind} {income:.0f} of {best:.0f}")
    least = 0.60 if kind == "listen" else 0.65  # nobody can ever notice that one
    assert least * best <= income <= 1.10 * best


@pytest.mark.parametrize(("name", "tier", "level"), [("PHISHING", 4, 1), ("PHISHING_BIG", 6, 2)])
def test_income_of_false_pages(number, name, tier, level):
    """One visit as for the other servers, ten seconds for the record, and a fast clock for the customers."""
    difficulty = OLD[tier][0][1]
    best = max(number(f"PAYMENT_MISSION_{old}") * hard / time for old, hard, time in OLD[tier])
    for ordered in (4, 5):
        for leave_at in (None, 70):
            part, lost = phishing(number, level, level, ordered, leave_at)
            income = part * number(f"PAYMENT_MISSION_{name}") * difficulty / (SERVER + 0.2 + WAIT + MAIL)
            print(f"{name} {ordered} {leave_at} {income:.0f} of {best:.0f}, lost {lost:.2f}")
            assert 0.65 * best <= income <= 1.10 * best and lost < 0.1


PROGRAMS = {  # the rating at which somebody needs it, and the least of the jobs there
    "SDR_Tuner": [5, 7, 9], "Downlink_Recorder": [5, 7], "Link_Booster": [6, 8, 10], "Orbit_Planner": [6], "Bearing_Scrambler": [8, 10],
}


@pytest.mark.parametrize("program", PROGRAMS)
def test_programs_cost_4_jobs_at_most(number, program):
    costs = re.findall(rf'"{program}",\s*\d+,\s*(\d+),', (DATA / "data.cpp").read_text(encoding="latin-1"))
    assert len(costs) == len(PROGRAMS[program])
    for cost, rating in zip(costs, PROGRAMS[program], strict=True):
        assert int(cost) <= 4 * number("PAYMENT_MISSION_STEALFILE") * rating * 1.25


@pytest.fixture(scope="module")
def days(tmp_path_factory):
    folder = tmp_path_factory.mktemp("sixtydays")
    steps = {"many": "check satellite job days:8\n", "few": "check satellite job days:6\n"}
    with ThreadPoolExecutor(2) as pool:
        played = {name: pool.submit(play_steps, folder, text, name=name) for name, text in steps.items()}
    return lambda name: numbers(said(played[name].result()[0], "check satellite days")[0])


@pytest.mark.parametrize("name", ["many", "few"])
@pytest.mark.container
@pytest.mark.inputs
@pytest.mark.xdist_group("satellitebalance")
def test_60_days_of_jobs(days, name):
    """Every job that was offered had its passes until the last day, also while satellites burn up."""
    offered, kinds, without, longest, burned, most = days(name)
    assert offered >= 10 and kinds >= (5 if name == "many" else 4)  # of 6. Mostly all, chance can leave one out
    assert without == 0 and burned >= 2 and most <= 3
