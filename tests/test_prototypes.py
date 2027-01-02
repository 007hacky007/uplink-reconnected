"""Six programs that no shop sells: where they lie, who tells about them, and what they do."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said
from tests.test_play import texts

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("prototypes")]
CHECK = "check world prototype "
RATINGS = {"Night_Shift": 4, "Magpie": 5, "Long_Ear": 5, "Mimic": 6, "Deep_Freeze": 7, "Skeleton_Key": 8}
TECHNOLOGY = r"Tech|Soft|System|Electronic|Robotic|Lab|Dynamics|Network|Comput|Engineering|Instruments|Data"
GAMES = {
    "novice": f"{CHECK}days:4\n{CHECK}shops\n",
    "master": f"{CHECK}days:12\n",
    "lose": f"{CHECK}lose\n{CHECK}gone\npause 2000\n{CHECK}show\n",
    "hints": f"{CHECK}hints\n",
    "guard": f"{CHECK}gonerival\n",
    "tools": (
        f"{CHECK}admin:0\npause 1000\nclick msgbox_close\n{CHECK}leave\ncheck run Night_Shift 1\npause 500\ntext nightshift_status *\n{CHECK}admin:1\n{CHECK}leave\n"
        "click nightshift_close *\npause 500\ncheck run Magpie 1\npause 500\npicture magpie\n"
        f"{CHECK}magpie:5\n{CHECK}magpie:2\nclick magpie_close *\npause 500\n"
        f"check world rival take\n{CHECK}ear\npause 1000\nclick BBmessage 0\npause 3000\ntext bbs_details\n"
        "check run Long_Ear 1\npause 500\nclick BBmessage 0\npause 3000\ntext bbs_details\npicture ear\n"
    ),
    "mimic": f"check run Mimic 1\npause 300\n{CHECK}blame\npause 1000\nclick mimic_mark *\npause 4000\ntext mimic_status *\npicture mimic\n{CHECK}marked\n",
    "freeze": (
        f"check run Deep_Freeze 1\npause 300\n{CHECK}freeze\n"
        f"check run Trace_Tracker 4\npause 300\n{CHECK}frozen\npause 1500\ntext tracetracker_display *\n{CHECK}freezenow\npause 700\ntext tracetracker_display *\n"
        "pause 6000\ntext tracetracker_display *\npicture freeze\npause 18000\ntext tracetracker_display *\n"
    ),
    "key": f"check run Skeleton_Key 1\npause 300\n{CHECK}bank\n{CHECK}locks\npause 2000\ntext skeletonkey_progress *\npicture key\n{CHECK}use:4\npause 2000\ntext skeletonkey_progress *\n",
    "oldkey": f"check run Skeleton_Key 1\npause 300\n{CHECK}oldkey\n",
    "used": f"check run Skeleton_Key 1\npause 300\n{CHECK}use:1\npause 1000\n{CHECK}show\n",
    # Everything with tools that a shop sells
    "visit": (
        f"check new agent 5\n{CHECK}visit\nwait useridscreen_proceed\ncheck run Password_Breaker 1\npause 300\nclick useridscreen_code\n"
        "pause 15000\nclick useridscreen_proceed\npause 1500\nclick hud_analyser\nwait analyser_system 2\npause 1500\n"
        + "".join(
            f"check run {tool} 3\npause 300\nclick analyser_system {place}\npause 1500\n"
            for place, tool in enumerate(("Monitor_Bypass", "Proxy_Bypass", "Firewall_Bypass"))
        )
        + "click menuscreentext * = File Server*\npause 1500\n"
        f"check run File_Copier 2\npause 300\nclick fileserverscreen_file 0\npause 6000\nwait filecopier_progress * = Select source*\n"
        f"click filecopier_close *\n{CHECK}leave\n{CHECK}mine\n"
        # Decrypted at home, and it runs
        f"check run Decrypter 3\npause 300\n{CHECK}decrypt\nwait decrypter_progress * = Finished*\n{CHECK}mine\nclick decrypter_close *\n"
        "check run Magpie 1\npause 500\ntext magpie_file *\n"
    ),
}


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    folder = tmp_path_factory.mktemp("prototypes")
    with ThreadPoolExecutor(3) as pool:
        played = {name: pool.submit(play_steps, folder, steps, name=name) for name, steps in GAMES.items()}
    return lambda name, home=False: played[name].result()[home]


def homes(run, name):
    return [line.split(";") for line in said(run(name), "check prototype home")]


def test_never_more_than_two_in_the_world(run):
    assert said(run("novice"), "check prototype most") == ["1"]
    assert said(run("master"), "check prototype most") == ["2"]


def test_only_what_the_rating_allows(run):
    assert {title for title, *_ in homes(run, "novice")} == {"Night_Shift"}
    found = {title for title, *_ in homes(run, "master")}
    assert found <= set(RATINGS) and len(found) >= 4


def test_file_lies_on_a_company_of_the_right_size(run):
    found = homes(run, "novice") + homes(run, "master")
    assert len(found) >= 5
    for title, rating, place, size, encryption, company, control in found:
        assert int(rating) == RATINGS[title] and control == "open"
        assert int(encryption) == (3 if int(rating) < 6 else 5 if int(rating) < 8 else 7)
        if place != "rival":
            assert place == "internal" if int(rating) < 8 else place in ("internal", "mainframe")
            assert int(size) <= (59 if int(rating) < 6 else 64 if int(rating) < 8 else 71)
            assert re.search(TECHNOLOGY, company)


def test_rival_has_exactly_one(run):
    for name in ("novice", "master"):
        assert [place for _, _, place, *_ in homes(run, name)].count("rival") == 1


def test_no_shop_sells_one(run):
    assert numbers(said(run("novice"), "check prototype shops")[0])[0] == 0


def test_lost_one_returns_after_60_days(run):
    assert said(run("lose"), "check prototype is") == []
    assert said(run("lose"), "check prototype lose") == ["0 there, 0 while kept, 0 after 59 days, 1 after 61"]


def test_home_that_is_gone_gives_another(run):
    assert said(run("lose"), "check prototype gone") == ["another"]


def test_hint_names_the_company(run):
    title, company, wrong = said(run("hints"), "check prototype hint")[0].split(";")
    assert title in RATINGS and company and wrong == "0 wrong"
    stranger, trusted = said(run("hints"), "check prototype told")
    assert stranger == "0;" and 25 <= int(trusted.split(";")[0]) <= 80
    note = said(run("hints"), "check prototype note")[0]
    file = said(run("hints"), "check prototype file")[0]
    ally = said(run("hints"), "check prototype ally")[0]
    assert int(note.split(";")[0]) >= 3 and 10 <= int(file.split(";")[0]) <= 60
    for text in (trusted, note, file, ally):
        flat = text.replace("|", " ")
        assert title in flat and company in flat and "{" not in flat
    assert note.split(";")[-1] == file.split(";")[-1] == f"Prototype|{title}|at {company}"


def test_second_arrest_leaves_their_computer_open(run):
    assert said(run("guard"), "check prototype guard") == ["1 1 0, 1 there, address in the mail"]


def test_night_shift_keeps_the_administrator_away(run):
    assert said(run("tools"), "check prototype admin") == ["0 comes", "1 stays away"]


def test_magpie_copies_everything_and_stops_when_full(run):
    all_of_them, full = (line.split(";") for line in said(run("tools"), "check prototype magpie"))
    assert all_of_them[0] == "5: Finished, 5 copied" and all_of_them[1] == "5 there"
    assert abs(numbers(all_of_them[2])[0] - numbers(all_of_them[3])[0]) <= 5  # as fast as File_Copier 3
    assert full[0] == "2: Storage full, 2 copied" and full[1] == "7 there"


def test_long_ear_names_client_and_target_on_the_page(run):
    client, target = said(run("tools"), "check prototype ear")[0].split(";")
    before, after = texts(run("tools"), "bbs_details")
    assert client not in before and target not in before
    assert after.endswith(f"Client: {client} (Trusts you) / Target: {target} (Hostile)")


def test_agent_of_that_rating_can_get_it(run):
    copied, decrypted = said(run("visit"), "check prototype mine")
    assert copied == "Magpie, encrypted 3" and decrypted == "Magpie, encrypted 0"
    assert texts(run("visit"), "magpie_file *") == ["Select a file on the server"]


def test_prototypes_survive_saving(run, tmp_path):
    before = said(run("lose"), "check prototype show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("lose", home=True), "prototypes-again")[0]
    assert before and "Night_Shift;" in before[0]
    assert said(again, "check prototype show") == before


def test_blamed_company_instead_of_the_player(run):
    victim, other, chosen = said(run("mimic"), "check prototype chosen")[0].split(";")
    assert chosen == other != victim
    result, name, headline = said(run("mimic"), "check prototype blamed")[0].split(";")
    assert result == "0 opinion, 1 0 news, 0 jobs, known" and name == other and headline == f"{other} accused of hacking"
    opinion, jobs = numbers(said(run("mimic"), "check prototype honest")[0])
    assert opinion < 0 and jobs == 1


def test_bank_tells_it_once_as_well(run):
    assert said(run("mimic"), "check prototype bank") == ["several logs, 1 news, 0 rivals"]


def test_mimic_marks_one_log_at_a_time(run):
    assert texts(run("mimic"), "mimic_status *") == ["Done. Select the next log"]
    # Only one log of a visit makes them suspicious
    assert said(run("mimic"), "check prototype other log") == ["Take the log of a connection"]
    counts, name, status = said(run("mimic"), "check prototype marked")[0].split(";")
    marked, logs = numbers(counts)
    assert marked == 1 < logs and status == "They blame somebody already"


def test_feud_lasts_60_days(run):
    assert said(run("mimic"), "check prototype feud") == ["rivals, no partners", "no rivals, partners"]


def test_freeze_stops_the_trace_for_20_seconds_once(run):
    """The next step was due in 10 seconds. Clicked twice, and again on the next connection."""
    lines = said(run("freeze"), "check prototype freeze")
    # The third step was the last one, so the trace is over then
    assert lines == ["server 1 1 0;same speed"] * 2 + ["mainframe 1 1 0;same speed"] * 2


def test_tracker_stands_still(run):
    before, frozen, later, thawed = (numbers(text)[0] for text in texts(run("freeze"), "tracetracker_display *"))
    assert before - 3 <= frozen <= before and frozen - 1 <= later <= frozen + 1
    assert thawed <= frozen - 2


def test_key_opens_every_kind_of_lock(run):
    lines = [line.split(";") for line in said(run("key"), "check prototype lock")]
    assert [kind for kind, *_ in lines] == ["password", "userid", "cypher", "voice", "retina", "token", "vdpin", "vsec"]
    for kind, state, level, trace, text, _ in lines:
        running, expected = numbers(trace)
        assert (state, level, text) == ("open", "level 1", "2 left") and running == expected, kind
    assert said(run("key"), "check prototype no lock") == ["0"]
    assert texts(run("key"), "skeletonkey_progress *") == ["No lock here", "It is broken"]


def test_key_opens_the_account_that_was_typed(run):
    """Without one it stays whole. The pages behind the login belong to an account."""
    lines = said(run("key"), "check prototype account")
    assert lines == ["closed, 3 left, not theirs", "open, 2 left, theirs", "shown"]


def test_key_breaks_after_three_uses(run):
    """All copies share them, and only a new key has new ones."""
    assert said(run("key"), "check prototype use") == [
        "1;2 left;2 copies", "2;1 left;2 copies", "3;0 left;0 copies", "4;0 left;0 copies"
    ]
    assert said(run("key"), "check prototype new key") == ["later, 3 uses"]


def test_old_copy_of_the_key_stays_broken(run):
    """A copy that was put away has no new uses, and does not take the next key out of the world."""
    assert said(run("oldkey"), "check prototype oldkey") == ["new one stays", "old closed, 3 left", "new open, 2 left"]


def test_uses_count_after_loading(run, tmp_path):
    before = said(run("used"), "check prototype show")
    again = play_steps(tmp_path, f"{CHECK}show\n", run("used", home=True), "key-again")[0]
    assert "keyuses;1" in before[0] and said(again, "check prototype show") == before
