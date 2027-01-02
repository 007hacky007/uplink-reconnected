"""Tools, missions and stories, played by a test build of the game."""

import pytest

from tests.test_play import DESKTOP, ENTER, FORM, LEAVE, SEND, fill, play

pytestmark = [
    pytest.mark.container,
    pytest.mark.inputs,
    pytest.mark.xdist_group("improved"),
]
NEW_GAME = FORM + fill("neo", "Thomas Anderson", "trinity", "trinity") + SEND + DESKTOP


def crack(version):
    return f"""
check lock {version}
pause 1500
check state
check run VSEC_Cracker 1
pause 800
click vseccrack_title *
wait vseccrack_progress * = Finished*
check state
pause 4000
"""


@pytest.fixture(scope="module")
def world(tmp_path_factory):
    script = NEW_GAME + "check addresses\ncheck locks\ncheck give VSEC_Cracker 1\n"
    script += crack(1) + crack(2) + crack(3) + LEAVE
    return play(tmp_path_factory.mktemp("improved"), "world", script)[0]


def test_every_address_can_be_that_of_a_public_server(world):
    line = next(line for line in world if line.startswith("check addresses"))
    assert line.endswith(" 0 wrong") and int(line.split()[2]) > 500


def test_new_worlds_have_only_the_simple_lock(world):
    line = next(line for line in world if line.startswith("check locks"))
    assert int(line.split()[2].rstrip(",")) > 20
    assert "later versions 0, too many clicks 0, unsolved 0" in line


def test_cracker_opens_every_version_of_the_lock(world):
    assert "check gave VSEC_Cracker 1 yes" in world
    states = [line.split()[-1] for line in world if line.startswith("check lock is")]
    assert states == ["closed", "open"] * 3


def names(server, search):
    """Search on a name server, look at the record, change its first contact, look again."""
    return f"""
check names {server}
wait name 0 0
click name 0 0
type {search}
key return
wait nsscreen_maintitle
pause 1200
text nsscreen_value 0
text nsscreen_value 1
text nsscreen_value 3
text nsscreen_count
click nsscreen_value 3
type Trinity
pause 300
click nsscreen_save
pause 1000
text msgbox_text
click msgbox_close
gone msgbox_text
click nsscreen_next
pause 500
click nsscreen_previous
pause 500
text nsscreen_value 3
click nsscreen_link
pause 1000
text msgbox_text
click msgbox_close
gone msgbox_text
click nsscreen_close
wait name 0 0
"""


@pytest.fixture(scope="module")
def servers(tmp_path_factory):
    script = NEW_GAME + names("InterNIC", "Public Access") + names("telephone", "a")
    script += names("company", "e") + LEAVE
    return play(tmp_path_factory.mktemp("improved-names"), "names", script)[0]


def test_name_servers_find_and_change_records(servers):
    found = [line.split(" = ", 1)[1] for line in servers if line.startswith("text nsscreen_value 0")]
    counts = [line.split(" = ")[1].split() for line in servers if line.startswith("text nsscreen_count")]
    admins = [line.split(" = ", 1)[1] for line in servers if line.startswith("text nsscreen_value 3")]
    assert len(found) == 3 and all(found) and "public access" in found[0].lower()
    assert all(int(count[3]) >= 1 for count in counts)
    assert all("Trinity" in after and "Trinity" not in before for before, after in zip(admins[::2], admins[1::2]))
    said = [line.split(" = ")[1] for line in servers if line.startswith("text msgbox_text")]
    # A message appears letter by letter, so the last ones can be missing
    assert len(said) == 6 and all("The record was changed.".startswith(text) for text in said[::2])
    assert all(text.startswith(("You already have", "The computer was")) for text in said[1::2])


PATIENT = """
check patients
wait name 0 0
click name 0 0
type Thomas Anderson
key return
wait medical_photo
pause 25000
text medical_name
text medical_blood
text medical_conditions
click medical_allergies
key return
type Work
pause 300
click medical_commit
pause 1000
click msgbox_close
gone msgbox_text
text medical_allergies
click medical_close
wait name 0 0
"""


LOOK_AGAIN = """
check patients
wait name 0 0
click name 0 0
type Thomas Anderson
key return
wait medical_photo
pause 25000
text medical_dob
text medical_allergies
click medical_close
wait name 0 0
click name 0 0
type Nobody Atall
key return
wait medical_photo
pause 25000
text medical_name
buttons
click medical_close
wait name 0 0
"""


@pytest.fixture(scope="module")
def jobs(tmp_path_factory):
    folder = tmp_path_factory.mktemp("improved-jobs")
    script = NEW_GAME + PATIENT + "check job medical\ncheck job plant\npause 2000\n" + LEAVE
    first, home = play(folder, "jobs", script)
    return first, play(folder, "again", ENTER + LOOK_AGAIN + "check job medical\n" + LEAVE, home)[0]


def test_medical_database_has_everybody(jobs):
    _, _, records, _, ill = next(line for line in jobs[0] if line.startswith("check patients")).split()
    assert int(records.rstrip(",")) > 200 and int(records.rstrip(",")) / 10 < int(ill) < int(records.rstrip(",")) * 0.7
    shown = dict(line[5:].split(" = ", 1) for line in jobs[0] if line.startswith("text medical_"))
    assert shown["medical_name"] == "Thomas Anderson"
    assert shown["medical_blood"] == "O positive"
    assert shown["medical_allergies"].endswith("Work")


@pytest.mark.parametrize("kind", ["medical", "plant"])
def test_new_missions_can_be_done(jobs, kind):
    count = next(line for line in jobs[0] if line.startswith(f"check jobs {kind}"))
    assert count == f"check jobs {kind} 300 of 300, 300 in the list"
    assert f"check job {kind} early no, done yes" in jobs[0]


def test_text_of_a_medical_mission_can_be_typed(jobs):
    assert "check wanted texts of one line 300 of 300" in jobs[0]


def test_medical_database_after_a_saved_game(jobs):
    shown = [line[5:].split(" = ", 1) for line in jobs[1] if line.startswith("text medical_")]
    assert shown[0] == ["medical_dob", "10-01-2001"]
    assert "Work" in shown[1][1] and "NoneWork" not in shown[1][1]
    assert shown[2] == ["medical_name", "Record Not Found"]
    assert not any("[medical_commit]" in line for line in jobs[1])  # nothing to change


def test_medical_missions_come_after_a_saved_game(jobs):
    assert "check jobs medical 300 of 300, 300 in the list" in jobs[1]
    assert "check job medical early no, done yes" in jobs[1]


def test_file_to_plant_comes_by_mail(jobs):
    assert "check file came yes" in jobs[0]
    assert any(line.startswith("check file came again yes") for line in jobs[0])


TOOLS = """
check shop
check run Trace_Jammer 2
pause 800
click tracejammer_title *
pause 1500
text tracejammer_progress 1
check lock 1
pause 500
click vsecscreen_proceed
check trace
click tracejammer_title *
check trace
pause 1500
click tracejammer_title *
check trace
pause 5000
"""


@pytest.fixture(scope="module")
def tools(tmp_path_factory):
    return play(tmp_path_factory.mktemp("improved-tools"), "tools", NEW_GAME + TOOLS + LEAVE)[0]


def test_shop_has_every_new_tool(tools):
    line = next(line for line in tools if line.startswith("check shop"))
    assert line == "check shop 195 items, 0 wrong, last Voice_Analyser"


def test_jammer_holds_up_a_trace_once(tools):
    first = next(line for line in tools if line.startswith("text tracejammer_progress"))
    assert "No trace" in first
    traces = [line for line in tools if line.startswith("check trace")]
    before, jammed, again = (int(line.split()[-1]) for line in traces)
    assert all("runs" in line for line in traces)
    assert 20 <= jammed - before <= 30  # 25, and a step of the trace that was due in between
    assert again <= jammed


STEP = "check contract\npause 3000\n"


@pytest.fixture(scope="module")
def contract(tmp_path_factory):
    """A contract of five steps, the agent leaves after the second and comes back."""
    folder = tmp_path_factory.mktemp("improved-contract")
    first, home = play(folder, "first", NEW_GAME + "check offer 12\npause 3000\n" + STEP * 2 + LEAVE)
    return first + play(folder, "second", ENTER + STEP * 4 + LEAVE, home)[0]


def test_contracts_fit_the_rating(contract):
    assert "check large rivals 0" in contract


def test_only_one_contract_is_offered_at_a_time(contract):
    assert "check offer yes, a second no" in contract


def test_contract_goes_on_step_by_step_and_over_a_saved_game(contract):
    steps = [line.split() for line in contract if line.startswith("check contract type")]
    assert [line[3] for line in steps] == ["1", "12", "2", "1", "8"]
    assert [line[5:7] for line in steps] == [[str(part), "5"] for part in range(1, 6)]
    assert len({" ".join(line[7:]).split(",")[0] for line in steps}) == 1  # bonus and rival stay


def test_contract_ends_with_the_bonus(contract):
    last = next(line for line in contract if line.startswith("check contract type 8")).split()
    over = next(line for line in contract if line.startswith("check contract over"))
    assert "over, Contract fulfilled," in over
    assert int(over.split()[-1]) - int(last[-1]) > int(last[7]) == 5 * 12 * 500


def story(*steps):
    return "".join(f"check story {step}\npause 3000\ncheck story tell\n" for step in steps)


HALF = ("tell", "start", "wait", "patient", "do", "wait", "do", "wait")


def told(report):
    lines = [line.split(" | ") for line in report if line.startswith("check story scene")]
    return [(int(line[0].split()[3]), int(line[0].split()[5]), *line[1:]) for line in lines]


@pytest.fixture(scope="module")
def tale(tmp_path_factory):
    """The side story up to the choice, then both of its ends from the same saved game."""
    folder = tmp_path_factory.mktemp("improved-story")
    half, home = play(folder, "half", NEW_GAME + story(*HALF) + LEAVE)
    ends = {}
    for side, answer in (("doctor", "board"), ("company", "better")):
        script = ENTER + story(answer, "do", "wait", "do", "wait", "wait") + LEAVE
        ends[side] = told(play(folder, side, script, home)[0])
    ends["lost"] = told(play(folder, "lost", ENTER + story("board", "fine", "drop") + LEAVE, home)[0])
    return told(half), ends


def test_story_begins_with_a_good_rating_only(tale):
    scenes = [line[0] for line in tale[0]]
    assert scenes == [0, 0, 1, 2, 3, 4, 5, 6, 7]


def test_doctor_brings_the_company_down(tale):
    end = tale[1]["doctor"]
    assert [line[0] for line in end] == [8, 9, 10, 11, 12, 13]
    assert {line[1] for line in end} == {1}
    assert end[4][4] == "Vitacore: nine deaths, one arrest"
    assert int(end[4][5].split()[-1]) < int(end[3][5].split()[-1]) / 2


def test_company_wins_with_the_other_choice(tale):
    end = tale[1]["company"]
    assert [line[0] for line in end] == [8, 9, 10, 11, 12, 13]
    assert {line[1] for line in end} == {2}
    assert end[4][4] == "Calmadol conquers the world"
    assert end[5][3] == "Have you seen the news"


def test_story_is_over_when_its_mission_is_given_back(tale):
    assert [line[0] for line in tale[1]["lost"]] == [8, 8, 13]  # a fine changes nothing
    assert tale[1]["lost"][-1][3] == "Never mind"
