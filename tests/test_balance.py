"""Are the new jobs and tools fair?  Simulated with the numbers of the game itself."""

import math
import random
import re
from statistics import mean

import pytest

from tests.test_play import TREE

pytestmark = pytest.mark.inputs
DATA = TREE / "uplink/src/game/data"
JOBS = 3000

# The kinds of jobs that each tier with a new job had before: base of the payment, least difficulty
OLD = {
    3: [("CHANGEDATA_SOCIAL", 4), ("STEALFILE", 4), ("DESTROYFILE", 4), ("PLANTFILE", 4)],
    4: [("CHANGEDATA_CRIMINAL", 5), ("REMOVEUSER", 5), ("FINDDATA_FINANCIAL", 5)],
    5: [("REMOVECOMPUTER", 6), ("STEALALLFILES", 6), ("DESTROYALLFILES", 6), ("PLANTFILE", 6)],
    6: [("REMOVECOMPUTER", 7), ("STEALALLFILES", 7), ("DESTROYALLFILES", 7)],
    7: [("CHANGEACCOUNT", 8), ("CLOSEACCOUNT", 8), ("FRAMEUSER", 8)],
    8: [("REMOVECOMPUTER", 9), ("STEALALLFILES", 9), ("DESTROYALLFILES", 9)],
}
NEW = {3: ["SHIPPING"], 4: ["HARVEST"], 5: ["SHIPPING", "NEWS"], 6: ["HARVEST_LAN"], 7: ["NEWS"], 8: ["HARVEST_LAN"]}
HARVEST = {"HARVEST": 1, "HARVEST_LAN": 2}  # detector


@pytest.fixture(scope="module")
def number():
    text = (DATA / "data.h").read_text(encoding="latin-1")
    found = dict(re.findall(r"^#define\s+(\w+)\s+\(?(-?\d+(?:\.\d+)?)f?\b", text, re.MULTILINE))
    return lambda name: float(found[name])


def harvest(number, level, version, ask=4, leave_at=None):
    """Part of the agreed payment that a job brings on average, and how often it is lost.

    leave_at: suspicion at which the player comes back, None = as soon as there is enough.
    """
    chance = random.Random(7)
    daily = max(
        number("SNIFFER_LEAST"),
        number("SNIFFER_BASE") + number("SNIFFER_PERLEVEL") * level - number("SNIFFER_PERVERSION") * (version - 1),
    )
    paid, lost = 0.0, 0
    for _ in range(JOBS):
        suspicion, days = 0.0, 0
        while True:
            days += 1
            suspicion += daily * chance.uniform(number("SNIFFER_LOW"), number("SNIFFER_HIGH"))
            if suspicion >= 100:
                lost += 1
                break
            extra = days - ask
            if extra >= 0 and (leave_at is None or suspicion >= leave_at or extra == number("SNIFFER_MAXEXTRA")):
                paid += 1 + number("SNIFFER_EXTRAPAY") * extra
                break
    return paid / JOBS, lost / JOBS


@pytest.mark.parametrize("level", [1, 2, 3])
def test_right_sniffer_is_safe_and_watching_pays(number, level):
    once, lost = harvest(number, level, version=level)
    watched, _ = harvest(number, level, version=level, leave_at=70)
    greedy, _ = harvest(number, level, version=level, leave_at=101)
    assert lost < 0.05 and greedy < 0.5
    assert 1.05 < watched / once < 1.25


def test_old_sniffer_is_a_risk_and_a_better_one_pays(number):
    assert 0.10 < harvest(number, 2, version=1)[1] < 0.25
    assert 0.35 < harvest(number, 3, version=1)[1] < 0.65
    better = max(harvest(number, 1, version=2, leave_at=bar)[0] for bar in (70, 80, 90))
    assert 1.2 < better < 1.5


@pytest.mark.parametrize("tier", OLD)
def test_new_jobs_are_not_the_best_money(number, tier):
    best = max(number(f"PAYMENT_MISSION_{kind}") * least for kind, least in OLD[tier])
    least = OLD[tier][0][1]
    for kind in NEW[tier]:
        pay = number(f"PAYMENT_MISSION_{kind}") * least
        if level := HARVEST.get(kind):
            level = 3 if tier == 8 else level
            pay *= harvest(number, level, version=level, leave_at=70)[0]
        assert 0.6 * best < pay <= 1.25 * best, kind


CITIES = [(282, 69), (514, 104), (91, 125), (171, 98), (138, 88), (331, 70), (485, 133), (547, 244)]
CITIES += [(199, 229), (217, 200), (330, 225), (347, 115), (465, 158), (311, 85), (172, 186), (487, 99)]


def routes(number, hops, planned):
    """Delays of 200 routes over servers that stand around the cities of the map."""
    chance = random.Random(7)

    def place():
        x, y = chance.choice(CITIES)
        return x + chance.uniform(-25, 25), y + chance.uniform(-25, 25)

    delays = []
    for _ in range(200):
        here, target = place(), place()
        servers = [place() for _ in range(60)]
        points = [here]
        for _ in range(hops):
            hop = chance.choice(servers)
            if planned:  # the nearest one, better in the direction of the target
                last = points[-1]
                hop = min(servers, key=lambda s: math.dist(last, s) + 0.25 * math.dist(s, target))
            servers.remove(hop)
            points.append(hop)
        points.append(target)
        delays.append(sum(number("ROUTE_HOPMS") + number("ROUTE_POINTMS") * math.dist(a, b)
                          for a, b in zip(points, points[1:], strict=False)))
    return sorted(delays)


def test_planned_route_fits_every_limit_and_a_careless_one_does_not(number):
    planned, careless = routes(number, 10, True), routes(number, 10, False)
    assert planned[180] < number("ROUTELIMIT_MAINFRAME") < number("ROUTELIMIT_NEWS") == number("ROUTELIMIT_BANK")
    assert mean(careless) > number("ROUTELIMIT_NEWS")


def test_other_numbers_are_those_of_the_design(number):
    design = {
        "MINDIFFICULTY_MISSION_SHIPPING": 4, "MINDIFFICULTY_MISSION_NEWS": 6, "MINDIFFICULTY_MISSION_HARVEST": 5,
        "TOKENLOCK_SECONDS": 5, "TOKENLOCK_KEEPHOURS": 24, "TICKSREQUIRED_PRINTRETINA": 5400,
        "TRACESPEED_FREIGHTDATABASE": 15, "HACKDIFFICULTY_FREIGHTDATABASE": 90,
        "TRACESPEED_NEWSDATABASE": 10, "HACKDIFFICULTY_NEWSDATABASE": 120,
        "NUM_EDITORS": 12, "DAYS_EDITORDUTY": 7, "DAYS_PRINTKEPT": 7, "PROB_HARDWAREOFFER": 8,
        "SNIFFER_NOTICED": 25, "SNIFFER_WARNING": 80, "SNIFFER_MAXPOSTS": 5, "DAYS_HARVEST": 14,
        "MINCOMPANYSIZE_ARPGUARD": 65, "ARP_PASSWORDSECONDS": 15, "ARP_INSTALLSECONDS": 5, "ROUTE_GRACESECONDS": 10,
    }
    assert {name: number(name) for name in design} == design


SHOP = [
    ("Token_Cloner", 4, [4000, 9000, 16000], [2, 2, 3]),
    ("Packet_Sniffer", 4, [9000, 19000, 38000], [3, 3, 4]),
    ("DNS_Poisoner", 4, [11000, 22000, 40000], [3, 3, 4]),
    ("ARP_Poisoner", 9, [18000, 28000, 42000], [3, 3, 4]),
    ("Retina_Printer", 15, [12000, 20000, 32000], [4, 4, 5]),
    ("Ping", 15, [1000], [1]),
    ("Latency_Masker", 5, [7000, 14000, 26000], [2, 3, 3]),
    ("Task_Scheduler", 15, [5000, 15000], [1, 2]),
    ("SDR_Tuner", 15, [9000, 19000, 36000], [2, 3, 3]),
    ("Link_Booster", 15, [8000, 17000, 32000], [2, 2, 3]),
    ("Bearing_Scrambler", 15, [16000, 34000], [2, 3]),
    ("Downlink_Recorder", 15, [7000, 16000], [2, 3]),
    ("Orbit_Planner", 15, [6000], [1]),
]


@pytest.mark.parametrize(("tool", "kind", "costs", "sizes"), SHOP)
def test_shop_has_the_new_tools(tool, kind, costs, sizes):
    text = (DATA / "data.cpp").read_text(encoding="latin-1")
    rows = re.findall(rf'"{tool}",\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),', text)
    assert [tuple(map(int, row)) for row in rows] == [(kind, *row) for row in zip(costs, sizes, range(1, 4), strict=False)]
    assert costs == sorted(set(costs))


TARGET = {"Record_Monitor": 1, "HUD_PcSecure": 1, "PC_Firewall": 3, "PC_Vault": 2, "PC_TraceBack": 3, "Decoy_Maker": 1,
          "HUD_TerminalServer": 1, "Traceroute": 1}  # against attacks


def test_shop_has_all_rows():
    """The game counts them itself."""
    text = (DATA / "data.cpp").read_text(encoding="latin-1")
    listed = text[text.index("SOFTWARE_UPGRADES [] = {"):text.index("int const NUM_STARTINGSOFTWAREUPGRADES")]
    names = re.findall(r'^\s*"([^"]+)",\s*\d+,\s*\d+,\s*\d+,\s*\d+,', listed.split("};")[0], re.MULTILINE)
    assert {name: names.count(name) for name in TARGET} == TARGET
    assert names.count("SYS_AnalyserLink") == 1
    assert len(names) == 150 + sum(len(costs) for _, _, costs, _ in SHOP) + sum(TARGET.values())


def test_only_the_dishes_are_about_satellites():
    """A faster modem must not sound like what the jobs with satellites need."""
    text = (DATA / "data.cpp").read_text(encoding="latin-1")
    hardware = text[text.index("HARDWARE_UPGRADES [] = {"):].split("};")[0]
    names = re.findall(r'^\s*"([^"]+)",\s*\d+,\s*\d+,', hardware, re.MULTILINE)
    assert [name for name in names if "Microwave" in name] == [
        "Microwave Modem ( 12 Gbit/s )", "Microwave Modem ( 16 Gbit/s )", "Dual Channel Microwave Modem ( 20 Gbit/s )", "Microwave Receiver"]
    assert not [name for name in names if "Satellite" in name]


def price(tool, version, owned=0):
    """What a version costs whoever gives back an older one."""
    costs = next(costs for name, _, costs, _ in SHOP if name == tool)
    return costs[version - 1] - (0.75 * costs[owned - 1] if owned else 0)


@pytest.mark.parametrize(("kind", "tier", "tools", "most"), [
    ("SHIPPING", 3, [("Token_Cloner", 1)], 3),
    ("HARVEST", 4, [("Packet_Sniffer", 1)], 3),
    ("NEWS", 5, [("Retina_Printer", 1)], 3),
    ("PHISHING", 4, [("DNS_Poisoner", 1)], 4),
    ("PHISHING_BIG", 6, [("DNS_Poisoner", 2, 1)], 4),
    ("HARVEST_LAN", 6, [("ARP_Poisoner", 2), ("Packet_Sniffer", 2, 1)], 4),
    ("HARVEST_LAN", 8, [("ARP_Poisoner", 3, 2), ("Packet_Sniffer", 3, 2)], 4),
])
def test_tools_soon_pay_for_themselves(number, kind, tier, tools, most):
    pay = number(f"PAYMENT_MISSION_{kind}") * OLD[tier][0][1]
    assert sum(price(*tool) for tool in tools) <= most * pay


# ============================================================================
# Is there enough time?


def trace(number, computer, hops, account):
    """Seconds until a trace has passed the places on the way."""
    slower = number(f"TRACESPEED_MODIFIER_{'HASACCOUNT' if account else 'NOACCOUNT'}")
    return hops * max(2, int(number(f"TRACESPEED_{computer}") * slower))


def test_beginner_hears_the_token_lock_in_two_visits(number):
    codes = 5  # version 1
    before = 4  # seconds until the lock is on the screen, the password is known
    visit = trace(number, "FREIGHTDATABASE", 10, False)
    assert visit >= 20 and 2 * int((20 - before) / number("TOKENLOCK_SECONDS")) >= codes
    assert trace(number, "FREIGHTDATABASE", 10, True) > codes * number("TOKENLOCK_SECONDS") + 20


def printing(number, ghz, version=1):
    faster = {1: 1.0, 2: 1.6, 3: 2.4}[version]
    return number("TICKSREQUIRED_PRINTRETINA") / faster / (ghz / 2)  # half of the processor


def test_retina_print_is_ready_before_the_trace(number):
    assert printing(number, 200) <= 60 < trace(number, "NEWSDATABASE", 10, True)
    assert printing(number, 200, 3) <= 25  # without a single account on the way
    assert printing(number, 400, 3) < trace(number, "NEWSDATABASE", 10, False)


def phishing(number, level, version, ordered, leave_at=None):
    """Part of the agreed payment that a list brings on average, and how often the page is found first."""
    chance = random.Random(7)
    visit = max(
        number("FALSEPAGE_LEAST"),
        number("FALSEPAGE_BASE") + number("FALSEPAGE_PERLEVEL") * level - number("FALSEPAGE_PERVERSION") * (version - 1),
    )
    paid, lost = 0.0, 0
    for _ in range(JOBS):
        suspicion, logins = 0.0, 0
        while True:
            logins += 1
            suspicion += visit * chance.uniform(number("SNIFFER_LOW"), number("SNIFFER_HIGH"))
            if suspicion >= 100:
                lost += 1
                break
            extra = logins - ordered
            if extra >= 0 and (leave_at is None or suspicion >= leave_at or extra == number("FALSEPAGE_MAXEXTRA")):
                paid += 1 + number("FALSEPAGE_EXTRAPAY") * extra
                break
    return paid / JOBS, lost / JOBS
