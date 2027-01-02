"""The second part of the improved version: names, spam, compilers, the second act, backdoors, surprises."""

import re

import pytest

from tests.test_fixes import said
from tests.test_improved import NEW_GAME
from tests.test_play import ENTER, LEAVE, play

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("more")]


@pytest.fixture
def run(tmp_path):
    return lambda script: play(tmp_path, "more", NEW_GAME + script + LEAVE)[0]


def fields(report, start):
    return [[part.strip() for part in line.split("|")] for line in said(report, start)]


def test_names_spam_and_viruses(run):
    report = run("""
check more spam
check more virus
pause 1000
check more memory
click msgbox_close
check more names
""")
    unique, surnames, aliases, first, second, made, longest = map(int, re.findall(r"\d+", said(report, "check names")[0]))
    assert unique == surnames > 900 and aliases > 200
    assert first > 230 and second > 25 and made == 200 and longest < 40
    early, mails, files, _, warnings = re.fullmatch(
        r"early (\d+), mails (\d+), files (\d+), first (.*), warnings (\d+)", said(report, "check spam")[0]).groups()
    assert "first Files from unknown senders" in said(report, "check spam")[0]
    assert (early, warnings) == ("0", "1")
    assert 60 < int(mails) < 145 and 5 < int(files) < 50
    # Programs that run and those of the story stay
    kept = set(said(report, "check memory")[0].split(", "))
    assert kept == {"File_de1eter", "File_Copier", "Faith", "nagicore.cpp", "musana.log"}


def test_slash_leaves_room_for_the_next_letter(run):
    """The font of Uplink gives it only half of its width."""
    sizes = [list(map(int, re.findall(r"\d+", line))) for line in said(run("check more slash\n"), "check slash")]
    assert len(sizes) == 3
    for slash, letter, both in sizes:
        assert slash + letter - 1 <= both <= slash + letter + 3


def test_compilers_make_better_programs(run):
    report = run("check more compile\n")
    sources = fields(report, "check source")
    assert len(sources) == 7
    for file, copies, locked, wrong, done, versions, runs in sources:
        assert int(copies) >= 1 and locked == "File is encrypted" and runs == "runs"
        assert wrong == ("Program not found" if file.endswith(".patch") else "Not an object file")
        assert done == ("Finished" if file.endswith(".patch") else "Finished, Finished")
        made, shop = map(int, versions.split(" over "))
        assert made == shop + 1
    assert said(report, "check refused") == ["Not a source file, Not an object file, Not an object file, Not a library source file"]


def test_compiler_on_the_screen(run):
    report = run("""
check more put File_Copier.cpp
click hud_memory
pause 500
check run Dependency_Check 1
click memory_block 0
wait msgbox_text
pause 3000
text msgbox_text
click msgbox_close
click compiler_close *
pause 500
check run C++_Compiler 1
click memory_block 0
wait compiler_progress * = Finished
check more memory
""")
    assert "Source code of File_Copier v3.0" in " ".join(report)
    assert "File_Copier.o" in said(report, "check memory")[0]


def test_second_act_with_marie(run):
    report = run("""
check more nagi files
check more nagi wait
check more nagi build
scene 1 1 12
scene 1 2 1
pause 1000
check more nagi wait
check more nagi take
pause 1000
check more nagi locked
pause 2000
check more nagi state
check more nagi marie
pause 2000
check more nagi state
check more nagi wait
""")
    steps = fields(report, "check nagi")
    subjects = [step[2] for step in steps]
    assert said(report, "check attached") == ["Library_Compiler"] and said(report, "check built") == ["Finished, copies 0"]
    assert said(report, "check log") == ["encrypted, link yes"]
    for subject in ("Unfinished work", "Traffic from your gateway", "Your file", "Re: musana.log", "thank you"):
        assert subject in subjects
    assert steps[-1][3] == "kernel 1, help 1" and steps[-1][5] == "wilson"
    assert int(steps[-1][4]) - int(steps[0][4]) == 60000


def test_second_act_goes_on_after_a_loss(run):
    """A lost compiler or source comes again, once. The help is felt on every route."""
    report = run("check more nagi files\ncheck more nagi wait\ncheck more nagi lose\ncheck more nagi trace\n")
    assert said(report, "check sent") == ["Library_Compiler nagicore.cpp, again 0"]
    slower = list(map(int, said(report, "check slower")[0].split(", ")))
    assert all(115 <= percent <= 125 for percent in slower)


def test_second_act_with_uplink_and_without_an_answer(run):
    build = "check more nagi files\ncheck more nagi wait\ncheck more nagi build\nscene 1 2 1\ncheck more nagi wait\n"
    report = run(build + """
check more nagi take
pause 1000
check more nagi uplink
pause 2000
check more nagi state
check more nagi wait
check more nagi build
check more nagi reset
""" + build + "check more nagi wait\n")
    steps = fields(report, "check nagi")
    sold = [step for step in steps if step[5] == "safe"][0]
    assert sold[3] == "kernel 0, help 0"
    assert int(sold[4]) - int(steps[0][4]) == 170000
    # Nagi does not come back for those who have sold the log
    assert said(report, "check built") == ["Finished, copies 0", "Failed, copies 3", "Finished, copies 0"]
    assert [step[3] for step in steps if step[0] == "build"][1] == "kernel 0, help 0"
    # Nobody gets the log: the story is over, and no news of Marie
    assert steps[-1][1] == "8" and steps[-1][3] == "kernel 0, help 0" and "wilson" not in steps[-1][5]


def test_backdoor_is_found_after_some_days(tmp_path):
    script = """
check more days
check more door guest
click backdoor_title *
pause 2500
text backdoor_progress 1
check more door admin
click backdoor_title *
pause 25000
text backdoor_progress 1
check more door made
click backdoor_title *
pause 2500
text backdoor_progress 1
check more door leave
"""
    report, home = play(tmp_path, "door", NEW_GAME + script + LEAVE)
    for line, (least, most) in zip(said(report, "check days"), ((3, 7), (6, 14), (12, 28)), strict=True):
        shortest, longest, halved = map(int, re.findall(r"\d+", line)[1:])
        assert least <= shortest < longest <= most and halved == 60
    refused = [line.split("= ")[1] for line in report if line.startswith("text backdoor_progress")]
    assert refused == ["Error: Not admin", "Installed", "Already installed"]
    made = next(door for door in fields(report, "check door") if door[0] == "made")
    assert made[1:] == ["level 1", "known 1", "active", "suspicious 0", "hunts 0"]
    # Also after loading. A log that was left makes the hunt begin, a clean installation has no consequence
    report, _ = play(tmp_path, "found", ENTER + """
check more door loaded
check more door find
check more door again
check more door clean
check more door find
""" + LEAVE, home)
    doors = {door[0]: door[1:] for door in fields(report, "check door")}
    assert doors["loaded"] == ["level 1", "known 1", "active", "suspicious 0", "hunts 0"]
    found = [door[1:] for door in fields(report, "check door") if door[0] == "find"]
    assert found[0] == ["none", "known 1", "not active", "suspicious 1", "hunts 1"]
    assert found[1][0] == "none" and found[1][2:4] == ["not active", "suspicious 0"]


def test_file_vanishes_while_a_tool_works_on_it(run):
    assert said(run("check more tools gone\n"), "check gone") == ["1 1 1"]


def test_patched_tools_run_everywhere(run):
    """Access control knows the versions of the shop only. A source that was destroyed comes back."""
    report = run("check more tools room\ncheck more tools allowed\npause 500\nclick msgbox_close\ncheck more tools lost\n")
    assert said(report, "check room") == ["wrong 0"]
    allowed = said(report, "check allowed")[0]
    assert "connected 1, kept 1" in allowed and allowed.endswith(": yes yes no no")
    assert said(report, "check lost") == ["1, 0, 1, patches 1"]


def test_moved_file_is_paid_in_full(run):
    """Also when a part was paid in advance."""
    report = run("".join(f"check more surprise {kind}\ncheck more surprise finish\n" for kind in ("half", "all")))
    for line in said(report, "check total"):
        total, payment = map(int, line.split(" of "))
        assert payment - 1 <= total <= payment
    assert len(said(report, "check total")) == 2


def test_surprises(run):
    report = run("""
check more surprise often
check more surprise moved
check more surprise finish
check more surprise lied
check more surprise finish
check more surprise admin
check more surprise slow
check more surprise hurry
wait msgbox_text
pause 3000
text msgbox_text
click msgbox_close
check more surprise state
pause 25000
check more surprise state
""")
    early, none, admin = map(int, re.findall(r"\d+", said(report, "check often")[0]))
    assert early == 0 and 220 < none < 295 and admin > 3
    moved, lied, visit = fields(report, "check surprise")
    assert moved[1] == "same company" and moved[3:6] == ["file there 1, still here 0", "link", "mail 1"]
    assert 118 <= int(moved[2][:-1]) <= 120
    assert lied[1:4] == ["same place", "100%", "file there 1, still here 1"] and lied[6] == "proxy +1"
    assert visit[1:3] == ["same place", "100%"]
    results = [list(map(int, re.findall(r"\d+", line))) for line in said(report, "check finish")]
    paid, payment, completed, sorry = results[0]
    assert paid == payment and (completed, sorry) == (1, 0)
    paid, payment, completed, sorry = results[1]
    assert paid == payment + payment // 200 * 100 and (completed, sorry) == (2, 1)
    assert any("administrator has logged in" in line for line in report)
    assert said(report, "check state") == ["surprise 1, trace 0", "surprise 1, trace 1"]


def test_menu_says_which_version_this_is(tmp_path):
    ask = LEAVE.replace("quit", "text mainmenu_version\ntext login_int_version\npicture menu\nquit")
    report = play(tmp_path, "menu", NEW_GAME + ask)[0]
    assert "text mainmenu_version = Reconnected 1.5" in report
    assert "text login_int_version = Uplink: Reconnected 1.5" in report
    picture = next(tmp_path.rglob("menu.ppm")).read_bytes()
    head, pixels = picture.split(b" 255\n", 1)
    assert head == b"P6 1280 1024" and len(pixels) == 1280 * 1024 * 3 and any(pixels)


def test_smaller_gateway_keeps_what_fits(run):
    for had, kept in fields(run("check more repair gateway\n"), "check exchanged"):
        had = had.split(", ")
        assert len(had) == 3 and kept.split(", ") == had[:2]


def test_music_is_as_loud_as_before_after_a_fade(run):
    assert said(run("check more repair music\n"), "check volume") == ["50, after 50, turned 20"]


def test_vdpin_cracker_starts_again_after_an_error(run):
    run("""
check more repair lights
check run VDPIN_Cracker 1
click vdpincrack_title *
wait vdpincrack_progress 1 = Error*
click vdpincrack_title *
wait vdpincrack_progress 1 = Analysing*
wait vdpincrack_progress 1 = Error*
""")


def test_broken_code_of_a_lock_writes_nothing_outside_the_grid(run):
    """The code comes from the saved game, where anything can stand."""
    assert said(run("check more repair codes\n"), "check codes") == ["outside 0, wrong 0"]


@pytest.mark.parametrize("harm", ["broken", "gone"])
def test_lock_without_its_code_gets_a_new_one(run, harm):
    report = run(f"check more repair {harm}\n")
    assert said(report, "check vdpin") == said(report, "check vsec") == [f"{harm}, new code"]


def test_mail_about_codes_that_are_gone(run):
    assert said(run("check more repair mails\n"), "check mails") == ["written, codes in them, empty 0"]


def test_newest_version_is_the_best(run):
    assert said(run("check more repair newest\n"), "check newest") == ["3.0"]


def test_catalogue_leaves_out_files_that_are_gone(run):
    one, none = said(run("check more repair catalogue\n"), "check catalogue")
    assert re.fullmatch(r"2 left, copying, memory [1-9]\d*", one) and none == "0 left, finished, memory 0"


def test_unknown_person_in_the_criminal_database(run):
    report = run("check more repair person\nclick msgbox_close\n")
    assert said(report, "check unknown") == ["Nobody Atall, profile '', Arrest Rejected"]


def test_preset_without_all_of_its_songs(run):
    assert said(run("check more repair songs\n"), "check presets") == ["odd 0, serenity 1, songs 2"]


def test_leaving_during_a_trace_marks_the_arrival(run):
    assert said(run("check more repair leave\n"), "check marked") == ["PLAYER arrives"]
