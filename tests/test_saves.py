"""A damaged saved game loses what is damaged, but it can still be played."""

import shutil
import sqlite3
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import old_save, play_steps, said  # noqa: F401
from tests.test_harvest import RUN as HARVEST
from tests.test_improved import NEW_GAME
from tests.test_news import MEDICAL, NEWS_WITHDRAWN, SOCIAL
from tests.test_play import ENTER, LEAVE, USERS, play, rows
from tests.test_shipping import HOLD as SHIPPING

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("saves")]

LONG = "x" * 3000
# Each list is one copy of the game. Every line is a harm of its own
HARMS = {
    "columns": """
ALTER TABLE player DROP COLUMN photoindex
ALTER TABLE agent DROP COLUMN voiceindex
ALTER TABLE person DROP COLUMN age
ALTER TABLE company DROP COLUMN sharehistory_3
ALTER TABLE company DROP COLUMN lastmonthset
ALTER TABLE computer DROP COLUMN isinfected_revelation
ALTER TABLE computer DROP COLUMN lastaudit
ALTER TABLE secsystem DROP COLUMN level
ALTER TABLE message DROP COLUMN date
ALTER TABLE data DROP COLUMN version
ALTER TABLE darwinia DROP COLUMN infection
ALTER TABLE plotgenerator DROP COLUMN version_faith
ALTER TABLE hardware DROP COLUMN nextdecrement
ALTER TABLE mission DROP COLUMN createdate
""",
    "texts": f"""
UPDATE person SET phonenumber = '{LONG}' WHERE id < 9
UPDATE accounts SET content = '{LONG} {LONG}' WHERE id < 9
UPDATE message SET subject = '{LONG}', body = '{LONG}'
UPDATE data SET title = '{LONG}' WHERE id < 9
UPDATE mission SET description = '{LONG}', completionA = '{LONG}' WHERE id < 9
UPDATE news SET headline = '{LONG}'
UPDATE company SET boss = '{LONG}' WHERE id < 9
UPDATE codes SET key = '{LONG} {LONG}'
UPDATE accesscodes SET content = '{LONG}'
UPDATE loginrecord SET name = '{LONG}', pass = 'it''s {LONG}' WHERE id < 9
UPDATE hardware SET name = '{LONG}' WHERE id < 9
""",
    "numbers": """
UPDATE vlocation SET x = 99999, y = -5 WHERE id < 200
UPDATE "secsystem" SET type = 99 WHERE id < 200
UPDATE hardware SET type = 99 WHERE id < 50
UPDATE mission SET type = 99 WHERE id = 3
UPDATE data SET size = -4, pos = 100000 WHERE id < 30
UPDATE databank SET capacity = -3 WHERE id < 30
UPDATE agent SET currentaccount = 77
UPDATE agent SET bloodtype = 50, photoindex = -9
UPDATE medicalrecord SET bloodtype = -7
UPDATE message SET date = '99999-77--4T99-99-99 1'
UPDATE company SET size = -100 WHERE id < 9
UPDATE plot SET act = 44, scene = -2
UPDATE connection SET traceprogress = 5
UPDATE local SET screenindex = 500
""",
    "places in lists": """
UPDATE data SET key = -1 WHERE id = 5
UPDATE data SET key = 2000000000 WHERE id = 6
UPDATE data SET key = NULL WHERE id = 7
UPDATE accesslog SET key = -3 WHERE id < 5
UPDATE message SET key = 2000000000 WHERE id = 3
UPDATE links SET key = -1 WHERE id = 4
UPDATE vlocation SET key = NULL WHERE id = 700
UPDATE accounts SET content = NULL WHERE id = 4
UPDATE links SET content = NULL WHERE id = 6
UPDATE accesscodes SET key = NULL WHERE id = 2
UPDATE codes SET key = 'one'
UPDATE codes SET key = NULL WHERE id = 1
""",
    "owners": """
UPDATE data SET sup_ref = NULL WHERE id < 5
UPDATE accesslog SET sup_ref = NULL WHERE id IN (3, 9, 20)
UPDATE message SET sup_ref = '99999(player)' WHERE id = 2
UPDATE loginrecord SET sup_ref = NULL WHERE id > 2700
UPDATE secsystem SET sup_ref = '7(nothing)' WHERE id = 60
DELETE FROM bankaccount WHERE id < 9
DELETE FROM vlocation WHERE computer LIKE '%LAN%' AND id % 7 = 0
""",
    "counts": """
DELETE FROM sqlite_sequence
UPDATE accesslog SET original = 99999 WHERE id < 40
UPDATE databank SET capacity = -3
UPDATE mission SET id = id + 1000000 WHERE id > 20
""",
}
CHECK = "check bug progress\ncheck bug mail\ncheck bug files\ncheck bug hardware\n"


@pytest.fixture(scope="module")
def loaded(tmp_path_factory):
    folder = tmp_path_factory.mktemp("saves")
    report, saved = play(folder, "new", NEW_GAME + CHECK + LEAVE)

    def load(name, harms):
        before = folder / f"{name} before"
        shutil.copytree(saved, before)
        with sqlite3.connect(before / USERS / "neo.db") as database:
            tables = {table for (table,) in database.execute("SELECT name FROM sqlite_master")}
            for harm in filter(None, harms.splitlines()):
                if "news" in tables or not harm.startswith("UPDATE news"):  # a new world can have no news yet, and then no table for them
                    database.execute(harm)
        # Once more after it was saved again
        return play(folder, name.replace(" ", "-"), ENTER + CHECK + LEAVE, before)

    with ThreadPoolExecutor(6) as pool:
        yield {"new": report, **{name: pool.submit(load, name, harms) for name, harms in HARMS.items()}}


@pytest.mark.parametrize("harm", HARMS)
def test_damaged_game_loads(loaded, harm):
    report, home = loaded[harm].result()
    assert any(line.startswith("check mail") for line in report)
    if harm == "numbers":  # not a damage, the trace of a computer is this far
        assert "check progress 5" in report
    if harm == "counts":  # neither the counts nor the sizes of the memories are needed
        kept = [line for line in loaded["new"] if line.startswith(("check files", "check hardware"))]
        assert [line for line in report if line.startswith(("check files", "check hardware"))] == kept
        assert "check mail 1" in report


@pytest.mark.parametrize("how", ["exchange", "remove"])
def test_hardware_bought_after_a_loss_is_kept(tmp_path, how):
    """Lost hardware left a gap in the saved list, and the next item took the place of another."""
    before, home = play(tmp_path, "buy", NEW_GAME + f"check bug {how}\n" + LEAVE)
    after, _ = play(tmp_path, "load", ENTER + "check bug hardware\n" + LEAVE, home)
    (bought,), (loaded,) = ([line for line in report if line.startswith("check hardware")] for report in (before, after))
    assert "Motion Sensor" in bought and loaded == bought


def test_credits_machine_of_an_older_agent_has_its_new_name(tmp_path):
    """It had another name once, by which the game found its screens after loading."""
    _, saved = play(tmp_path, "new", NEW_GAME + LEAVE)
    query = "SELECT computer FROM vlocation WHERE ip = '128.185.0.3'"
    assert rows(saved, "neo", query) == [("Reconnected Credits Machine",)]
    with sqlite3.connect(saved / USERS / "neo.db") as database:
        for table, column in (("computer", "name"), ("vlocation", "computer")):
            changed = database.execute(f"UPDATE {table} SET {column} = 'Old Credits Machine' WHERE ip = '128.185.0.3'")
            assert changed.rowcount == 1
    report, _ = play(tmp_path, "load", ENTER + "connect 128.185.0.3\ntext messagescreen_maintitle\n"
                     "text messagescreen_message\npause 3000\npicture credits\n" + LEAVE, saved)
    assert "text messagescreen_maintitle = Uplink: Reconnected" in report
    assert next(tmp_path.rglob("credits.ppm")).stat().st_size


@pytest.fixture(scope="module")
def old_agent(tmp_path_factory, old_save):  # noqa: F811
    """The new jobs in a world of 1.0, once as it is and once without the medical database."""
    folder = tmp_path_factory.mktemp("old")
    without = folder / "without"
    shutil.copytree(old_save, without)
    with sqlite3.connect(without / USERS / "neo.db") as database:
        for table, column in (("vlocation", "computer"), ("computer", "name")):
            assert database.execute(f"DELETE FROM {table} WHERE {column} = 'Global Medical Database'").rowcount == 1
        # A world from before it had no jobs and links for it either
        database.execute("DELETE FROM mission WHERE completionA = '199.173.225.18'")
        database.execute("DELETE FROM links WHERE content = '199.173.225.18'")
        database.execute("DELETE FROM dnsrecord WHERE ip = '199.173.225.18'")

    def job(name, before, steps):
        report, home = play(folder, name, ENTER + "check new freight shop\n" + steps + LEAVE, before)
        again, _ = play(folder, f"{name}-again", ENTER + "check new press state\ncheck new freight state\n" + LEAVE, home)
        return report, again

    jobs = {"shipping": SHIPPING, "harvest": HARVEST, "news": NEWS_WITHDRAWN}
    with ThreadPoolExecutor(3) as pool:
        yield {
            (kind, world): pool.submit(job, f"{kind}-{world}", {"as it is": old_save, "without": without}[world].resolve(),
                                       steps if world == "as it is" else steps.replace(MEDICAL, SOCIAL))
            for world in ("as it is", "without") for kind, steps in jobs.items()
        }


@pytest.mark.parametrize("world", ["as it is", "without"])
@pytest.mark.parametrize("kind", ["shipping", "harvest", "news"])
def test_agent_of_1_0_does_all_new_jobs(old_agent, kind, world):
    report, again = old_agent[kind, world].result()
    assert said(report, "check sold") == ["16 versions of new tools"]
    assert said(report, "check report")[-1].startswith("yes")
    assert said(again, "check database") and said(again, "check freight")


def test_satellite_modem_of_older_agents_is_a_microwave_modem(tmp_path):
    """They were renamed in 1.4. The receiver still doubles the line."""
    _, home = play_steps(tmp_path, "check bug receiver\n")
    with sqlite3.connect(home / USERS / "neo.db") as database:
        database.execute("UPDATE gateway SET modemtype = replace(modemtype, 'Microwave', 'Satellite')")
        assert database.execute("UPDATE hardware SET name = 'Satellite Receiver' WHERE name = 'Microwave Receiver'").rowcount == 1
    report, _ = play_steps(tmp_path, "check bug modem\n", home, "again")
    name, line = said(report, "check modem")[0].split(", ")
    have, without = map(int, line.split(" of "))
    assert name == "Microwave Modem ( 99 Gbit/s )" and have == min(99, 2 * without) > without
