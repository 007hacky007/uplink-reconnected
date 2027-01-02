"""Builds of the game that click and type by themselves."""

import shutil
import subprocess

import pytest

from modtools import drive
from modtools.inputs import InputError, workspace
from modtools.link import link_tree
from modtools.run import run_program

TREE = workspace() / "private/uplink"


def test_steps_are_read():
    text = (
        "# the first screen\nwait messagescreen_click *\n\ntype Agent Name\n  key return\nbuttons\n"
    )
    assert drive.read(text) == [
        drive.Step("wait", "messagescreen_click *"),
        drive.Step("type", "Agent Name"),
        drive.Step("key", "return"),
        drive.Step("buttons", ""),
    ]


@pytest.mark.parametrize("line", ["shortcut a+ctrl", "shortcut ctrl+1", "press ok", "press middle", "release", "move 3", "at", "wheel left", "wheel up 0", "click", "key f13", "pause soon", "networks many", "tour home", "tour 1.2.3.4 1.2.3.5 1.2.3.6", "tour 1.2.3.4 as", "connect", "connect 1.2.3.4 home", "date soon", "scene 1", "scene 1 2 3 4", "quit now", "picture", "picture ../up"])
def test_wrong_step_is_refused_with_its_line(line):
    with pytest.raises(InputError, match="line 2"):
        drive.read(f"buttons\n{line}\n")


def test_any_text_survives_the_compiler(tmp_path):
    if not shutil.which("cc"):
        pytest.skip("no compiler outside the container")
    text = 'a"b\\n ??/ %s \u00e4'
    show = (
        f"#include <stdio.h>\nint main () {{ fputs ( {drive.quoted(text)}, stdout ); return 0; }}\n"
    )
    (tmp_path / "show.c").write_text(show)
    subprocess.run(["cc", "-w", "-o", tmp_path / "show", tmp_path / "show.c"], check=True)
    shown = subprocess.run([tmp_path / "show"], capture_output=True, check=True).stdout
    assert shown == text.encode("latin-1")


@pytest.mark.parametrize("text", ["type \u20ac", "wait \u0119"])
def test_a_character_the_game_does_not_have_is_refused(text):
    with pytest.raises(InputError, match="line 2"):
        drive.read("pause 1\n" + text)


@pytest.mark.container
@pytest.mark.inputs
def test_build_without_steps_has_no_driver(tmp_path):
    link_tree(workspace(), TREE, tmp_path / "plain")
    assert b"Driver: done" not in (tmp_path / "plain").read_bytes()


@pytest.mark.container
@pytest.mark.inputs
@pytest.mark.xdist_group("game")
def test_driver_clicks_and_reports(tmp_path):
    text = "wait messagescreen_click *\npause 2000\ntext messagescreen_click *\nbuttons\n"
    text += "gone messagescreen_click * = Cancel*\nwait messagescreen_click * = O*\n"
    steps = drive.read(text + "click messagescreen_click * = OK\n")
    link_tree(workspace(), TREE, tmp_path / "driven", steps=steps)
    for attempt in range(6):
        out, home = tmp_path / f"out{attempt}", tmp_path / f"home{attempt}"
        result = run_program(workspace(), tmp_path / "driven", out, home, seconds=25)
        if "Couldn't open X11 display" not in result.log:
            break
    lines = [line for line in result.log.splitlines() if line.startswith("Driver: ")]
    assert lines[0] == "Driver: this build clicks by itself, it is a test"
    assert "Driver: text messagescreen_click * = OK" in lines
    assert any(
        line.startswith("Driver: buttons ") and "messagescreen_click" in line for line in lines
    )
    assert "Driver: gone messagescreen_click * = Cancel*" in lines
    assert "Driver: click messagescreen_click * = OK" in lines
