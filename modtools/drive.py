"""Steps for a test build that clicks and types by itself.

The linker redirects the program's questions for events to a small driver with the
steps inside. So the container needs no tool for clicks and no further file, and the
recovered source stays as it is.
"""

import re
from dataclasses import dataclass
from importlib.resources import files

from modtools.inputs import InputError

KEYS = {"return": 13, "escape": 27, "tab": 9, "backspace": 8}
VERBS = {
    # until the button is there. A name that ends with * can go on in any way, and " = " and a
    # caption behind the name leave only buttons with this caption, which can end with * too
    "wait": True,
    "click": True,  # waits for it as well
    "gone": True,  # until the button is away
    "text": True,  # report its caption
    "type": True,
    "key": True,
    "at": True,  # the pointer goes to the middle of this button, or to X Y
    "move": True,  # the pointer goes on by X Y
    "press": True,  # left or right, where the pointer is
    "release": True,
    "wheel": True,  # up or down, then how often within one frame, then shift if it is held
    "shortcut": True,  # a letter with keys held down, like ctrl+alt+shift+a, as SDL 2 reports it
    "pause": True,  # milliseconds
    "networks": True,  # make so many local networks of each size, let the game check them
    # connect to this address or phone number and show all screens. More words, if needed: a second
    # address the connection goes through, then "as" and the name to log in with
    "tour": True,
    "connect": True,  # to the last of these addresses, through all the others
    "date": True,  # move the calendar on by so many days, the game does what was planned for them
    "scene": True,  # run ACT SCENE of the plot, or PLOT ACT SCENE of a side story, at once
    "check": True,  # what uplink/src/game/selfcheck.cpp of the improved version knows
    "picture": True,  # save what the game shows as NAME.ppm beside the log
    "buttons": False,  # report all that a player could hit
    "quit": False,  # as if the window was closed
}


@dataclass(frozen=True)
class Step:
    verb: str
    word: str


def read(text: str) -> list[Step]:
    """One step in a line. Empty lines and those that begin with # are left out."""
    steps = []
    for number, line in enumerate(text.splitlines(), 1):
        verb, _, word = line.strip().partition(" ")
        if not verb or verb.startswith("#"):
            continue
        if verb not in VERBS or bool(word) != VERBS[verb]:
            raise InputError(f"line {number}: {line.strip()!r} is not a step")
        if (verb == "key" and word not in KEYS) or (
            verb == "shortcut" and not re.fullmatch(r"(ctrl\+)?(alt\+)?(shift\+)?[a-z]", word)
        ) or (
            verb in ("networks", "pause", "date") and not word.isdecimal()
        ) or (verb == "picture" and not re.fullmatch(r"[a-z0-9-]+", word)) or (verb == "connect" and not re.fullmatch(r"\d[\d.-]+( \d[\d.-]+)*", word)) or (
            verb == "scene" and not re.fullmatch(r"\d+( \d+){1,2}", word)
        ) or (
            verb in ("press", "release") and word not in ("left", "right")
        ) or (
            verb == "move" and not re.fullmatch(r"-?\d+ -?\d+", word)
        ) or (
            verb == "wheel" and not re.fullmatch(r"(up|down)( [1-9]\d*)?( shift)?", word)
        ) or (
            verb == "tour" and not re.fullmatch(r"\d[\d.-]+( \d[\d.-]+)?( as \w+)?", word)
        ):
            raise InputError(f"line {number}: {verb} does not know {word!r}")
        if any(ord(c) > 255 for c in word):
            raise InputError(f"line {number}: the game has no letters like those in {word!r}")
        steps.append(Step(verb, word))
    return steps


def quoted(text: str) -> str:
    """The text as a string of C, every special character as a number."""
    code = (
        chr(b) if re.match(rb"[A-Za-z0-9_ .,*-]", bytes([b])) else f"\\{b:03o}"
        for b in text.encode("latin-1")
    )
    return '"' + "".join(code) + '"'


def source(steps: list[Step]) -> str:
    rows = "".join(
        f"\t{{ {quoted(s.verb)}, {quoted(s.word)}, {KEYS.get(s.word, 0) if s.verb == 'key' else 0} }},\n"
        for s in steps
    )
    driver = files("modtools").joinpath("driver.cpp").read_text()
    return driver.replace("/* STEPS */\n", rows)
