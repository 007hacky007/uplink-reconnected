"""The maps are dragged with the mouse and follow the wheel, and a click stays a click."""

from concurrent.futures import ThreadPoolExecutor

import pytest

from tests.jobs import numbers, play_steps, said

pytestmark = [pytest.mark.container, pytest.mark.inputs, pytest.mark.xdist_group("mapdrag")]

SERVER = "at worldmap 208.77.188.101\n"
MIDDLE = "at worldmap_largemap\n"
WHERE = "check comfort map where\n"
ROUTE = "check comfort map route\n"
OFF = "check comfort map off\n"
MARK = "check comfort map mark\n"
LAN = "check comfort lan where\n"


def drag(x, y, parts=1):
    return "press left\n" + f"move {x // parts} {y // parts}\n" * parts + "release left\n"


def zoom(value):
    return f"check comfort map zoom:{value}\n"


OPEN = "check comfort map open\npause 300\n"
ELSEWHERE = {"panel": "at worldmap_connect\n", "outside": "at 3000 2500\n"}

GAMES = {
    "drag": OPEN
    + MIDDLE + WHERE + drag(-100, 40) + WHERE
    + zoom(2) + MARK + drag(-100, 40, parts=4) + OFF + WHERE
    + MIDDLE + "press left\nmove 100 -90\n" + "release left\n" + WHERE,
    "click": OPEN
    + zoom(2) + ROUTE
    + SERVER + drag(3, 0) + ROUTE + WHERE
    + SERVER + drag(4, 0) + ROUTE + WHERE
    + SERVER + drag(-60, 30, parts=3) + ROUTE
    + SERVER + drag(0, 0) + ROUTE
    + "".join(SERVER + "press left\nmove 20 20\n" + place + "release left\n" + ROUTE + SERVER + drag(0, 0) + ROUTE for place in ELSEWHERE.values())
    + SERVER + "press left\nmove 20 20\ncheck comfort map small\nrelease left\n" + OPEN + SERVER + drag(0, 0) + ROUTE,
    "edges": OPEN
    + zoom(2) + MIDDLE + "pause 300\n" + WHERE + "press left\nmove 20 0\n" + MARK + "at 40 200\n" + OFF + "pause 700\n" + OFF + WHERE
    + "release left\npause 500\n" + WHERE
    + MIDDLE + "pause 100\n" + zoom(2) + MIDDLE + WHERE + "at 1240 200\npause 700\n" + WHERE,
    "wheel": OPEN
    + "at 400 200\n" + WHERE + MARK + "wheel up\n" + WHERE + OFF
    + "wheel up\npause 50\n" * 9 + WHERE + OFF
    + "wheel down\n" + WHERE + OFF
    + "wheel up 6\n" + WHERE
    + "wheel up\npause 30\n" * 25 + WHERE + "wheel down\npause 30\n" * 35 + WHERE
    + zoom(2) + "check comfort map list\n" + "check comfort map listed\n" + "at 400 200\nwheel down\ncheck comfort map listed\n"
    + "at 290 20\nwheel down\ncheck comfort map listed\nwheel up\ncheck comfort map listed\n" + WHERE,
    "labels": OPEN
    + "pause 1500\n" + zoom(2) + "pause 300\ncheck comfort map labels\n"
    + SERVER + drag(0, 0) + "pause 500\ncheck comfort map labels\n" + SERVER + drag(0, 0) + "pause 500\n"
    + "at worldmap_zoom\npause 300\ncheck comfort map laid\npause 600\npicture settled\ncheck comfort map fresh\npause 600\npicture start\n"
    + MIDDLE + drag(-80, 80) + "at worldmap_zoom\npause 600\npicture dragged\ncheck comfort map fresh\npause 600\npicture fresh\n",
    "lan": "check new agent 8\ncheck new lan accept8\ncheck new lan open\nwait lan_background\npause 500\n"
    + "check comfort lan other\n" + "at lan_background\n" + LAN
    + drag(-40, 30, parts=2) + LAN
    + "check comfort lan other\n" + "at lan_background\n" + LAN + "wheel down\n" + LAN + "wheel up\n" + LAN + "wheel down shift\n" + LAN + "wheel up shift\n" + LAN
    + drag(3, 0) + LAN
    + "".join(f"check comfort lan far:{side}\n" for side in ("left", "right", "up", "down"))
    + "at lan_background\npress left\n" + "move 90 70\n" * 30 + "release left\n" + LAN
    + "press left\nmove 20 20\ncheck new lan leave\npause 500\nmove 20 20\nrelease left\npause 300\n" + OPEN + ROUTE + SERVER + drag(0, 0) + ROUTE,
}


@pytest.fixture(scope="module")
def games(tmp_path_factory):
    folder = tmp_path_factory.mktemp("mapdrag")
    with ThreadPoolExecutor(3) as pool:
        yield {name: pool.submit(play_steps, folder, steps, None, name) for name, steps in GAMES.items()}, folder


@pytest.fixture
def run(games):
    return lambda name: games[0][name].result()[0]


def where(report):
    return [numbers(line) for line in said(report, "check comfort map where")]


def off(report):
    return [numbers(line) for line in said(report, "check comfort map off")]


def route(report):
    return [numbers(line)[0] for line in said(report, "check comfort map route")]


def lan(report):
    return [numbers(line) for line in said(report, "check comfort lan where")]


def test_drag_moves_the_world_map(run):
    start, unzoomed, moved, other = where(run("drag"))
    assert start == unzoomed == [1.0, 0.0, 0.0]
    (x, y), = off(run("drag"))
    assert abs(x) <= 1 and abs(y) <= 1
    assert moved[1] > 0.25 and moved[2] < 0.25  # the middle of the map was in the middle
    assert other[1] < moved[1] and other[2] > moved[2]


def test_short_drag_is_a_click(run):
    none, three, four = route(run("click"))[:3]
    assert three == none + 1 and four == three
    assert where(run("click"))[0][1] == 0.25 and where(run("click"))[1][1] < 0.25


def test_drag_starts_on_a_server(run):
    _, three, _, dragged, clicked = route(run("click"))[:5]
    assert dragged == three and clicked == three - 1  # the next click takes it out


@pytest.mark.parametrize("place", [*ELSEWHERE, "map closed"])
def test_release_elsewhere(run, place):
    counts = route(run("click"))[4:]
    assert all("open" in line for line in said(run("click"), "check comfort map route"))
    at = [*ELSEWHERE, "map closed"].index(place)
    if place == "map closed":
        assert abs(counts[-1] - counts[-2]) == 1
    else:
        assert counts[1 + 2 * at] == counts[2 * at] and abs(counts[2 + 2 * at] - counts[1 + 2 * at]) == 1


def test_no_edge_scrolling_while_dragging(run):
    (x, _), (later, _) = off(run("edges"))
    assert abs(x) <= 1 and abs(later) <= 1


def test_edges_rest_until_the_pointer_has_left_them(run):
    """Otherwise a drag that ends at an edge would be taken back at once."""
    _, dragged, rested = where(run("edges"))[:3]
    assert rested == dragged


def test_edge_scrolling_still_works(run):
    before, after = where(run("edges"))[3:]
    assert after[1] > before[1]


def test_wheel_zooms_at_the_pointer(run):
    places, steps = where(run("wheel")), off(run("wheel"))
    assert [place[0] for place in places[:4]] == [1.0, 1.1, 2.0, 1.9]
    assert all(abs(x) <= 1 and abs(y) <= 1 for x, y in steps)
    assert len(steps) == 3


def test_many_steps_in_one_frame_are_one(run):
    """A trackpad sends a lot of small ones."""
    assert where(run("wheel"))[4][0] == 2.0


def test_wheel_keeps_the_limits(run):
    assert where(run("wheel"))[5][0] == 4.0 and where(run("wheel"))[6] == [1.0, 0.0, 0.0]


def test_wheel_elsewhere_scrolls_lists(run):
    before, onmap, down, up = [numbers(line) for line in said(run("wheel"), "check comfort map listed")]
    assert before == onmap == up == [50, 50]
    assert down == [56, 50]
    assert where(run("wheel"))[7][0] == 1.9  # only the step on the map has changed it


def test_labels_stay_beside_their_dots(run):
    for line in said(run("labels"), "check comfort map labels"):
        count, most = numbers(line)
        assert count > 2 and most <= 13  # a dot is 3 pixels from its corner, at most four times as much


def test_labels_move_with_the_map(run, games):
    """The names come from a display list. It must be made again after every move, also a diagonal one, and when they have been laid out."""
    report, _ = games[0]["labels"].result()
    folder = next(games[1].glob("labels-out*"))
    pictures = {}
    for name in ("settled", "start", "dragged", "fresh"):
        head, pixels = (folder / f"{name}.ppm").read_bytes().split(b" 255\n", 1)
        width, height = (int(n) for n in head.split()[1:])
        inside = [pixels[(y * width + 30) * 3 : (y * width + width - 30) * 3] for y in range(60, height - 110)]
        pictures[name] = b"".join(inside)
    def differ(a, b):
        return sum(x != y for x, y in zip(pictures[a], pictures[b]))
    assert differ("start", "fresh") > 20000
    assert differ("dragged", "fresh") < 600
    assert differ("settled", "start") < 600  # the names have found their places since the list was made


def test_drag_in_the_lan(run):
    before, moved = lan(run("lan"))[:2]
    assert moved[:2] == [before[0] - 40, before[1] + 30]
    assert moved[2] == before[2]  # the system under the pointer was not clicked


def test_wheel_in_the_lan(run):
    start, down, up, right, left = [place[:2] for place in lan(run("lan"))[2:7]]
    assert down[0] == start[0] and down[1] < start[1]
    assert right[1] == start[1] and right[0] < start[0]
    assert up == left == start


def test_short_drag_in_the_lan_is_a_click(run):
    other = numbers(said(run("lan"), "check comfort lan other")[1])[0]
    before, clicked = lan(run("lan"))[6:8]
    assert before[2] != other and clicked[2] == other


def test_lan_stays_in_view(run):
    sides = [numbers(line)[0] for line in said(run("lan"), "check comfort lan far")]
    assert len(sides) == 4 and min(sides) >= 1
    assert lan(run("lan"))[8][3] >= 1


def test_line_cut_while_dragging(run):
    before, after = route(run("lan"))
    assert abs(after - before) == 1
