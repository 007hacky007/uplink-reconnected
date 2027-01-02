"""The ports: further libraries, the check for Uplink, the launcher."""

import io
import os
import plistlib
import re
import shutil
import subprocess
import tarfile
import zipfile

import pytest

from modtools import port
from modtools.__main__ import main
from modtools.inputs import InputError, public_root, sha256_file, workspace
from modtools.run import run_program

ROOT = public_root() / "port"
pytestmark = pytest.mark.xdist_group("port")  # the builds share folders


def archive(folder, name="lib-1.tar.gz"):
    path = folder / name
    if name.endswith(".zip"):
        with zipfile.ZipFile(path, "w") as z:
            z.writestr("lib-1/a.c", "int a;\n")
    else:
        with tarfile.open(path, "w:gz") as t:
            info = tarfile.TarInfo("lib-1/a.c")
            info.size = 7
            t.addfile(info, io.BytesIO(b"int a;\n"))
    return path


def listed(folder, path, digest=None):
    file = folder / "libraries.txt"
    file.write_text(f"# comment\nlib\t1\t{path.as_uri()}\t{digest or sha256_file(path)}\n")
    return port.read_libraries(file)


@pytest.mark.parametrize("name", ["lib-1.tar.gz", "lib-1.zip"])
def test_library_is_fetched_checked_and_unpacked_once(tmp_path, name):
    path = archive(tmp_path, name)
    libraries = listed(tmp_path, path)
    assert port.fetch(tmp_path / "out", libraries) == {"lib": tmp_path / "out/lib-1/lib-1"}
    assert (tmp_path / "out/lib-1/lib-1/a.c").read_text() == "int a;\n"
    path.unlink()
    assert port.fetch(tmp_path / "out", libraries)  # does not ask for it again


def test_library_with_another_hash_is_not_unpacked(tmp_path, monkeypatch):
    monkeypatch.setattr(port.download, "PAUSE", 0)
    libraries = listed(tmp_path, archive(tmp_path), "0" * 64)
    with pytest.raises(InputError, match="lib-1.tar.gz"):
        port.fetch(tmp_path / "out", libraries)
    assert not (tmp_path / "out/lib-1").exists()


@pytest.mark.parametrize("line", ["lib\t1\thttps://a", "lib\t1\thttps://a\tnohash"])
def test_bad_line_names_the_place(tmp_path, line):
    (tmp_path / "l.txt").write_text(line + "\n")
    with pytest.raises(InputError, match="l.txt:1"):
        port.read_libraries(tmp_path / "l.txt")


def test_every_library_has_a_safe_address():
    libraries = port.read_libraries(ROOT / "libraries.txt")
    assert {x.name for x in libraries} >= {"SDL2", "sdl12-compat", "SDL_mixer", "tinyfiledialogs"}
    assert all(x.url.startswith("https://") for x in libraries)


@pytest.mark.skipif(not (workspace() / "private/uplink").exists(), reason="needs the full source")
@pytest.mark.parametrize("system", ["mac", "windows"])
def test_nothing_of_x11_is_compiled_for_other_systems(tmp_path, system):
    ws = workspace()
    text = port.write_sources(ws, ws / "private/uplink", tmp_path, system).read_text()
    assert "tio.c" in text and "thardware.c" not in text
    assert ("contrib/irclib/linux" in text) == (system == "mac")


def test_a_failed_build_shows_only_what_failed():
    good = [f"[{n}/745] Building CXX object {n}.obj" for n in range(50)]
    log = [*good, "x.cpp:104:12: fatal error: Windows.h: No such file", "  104 | #include", "   |  ^", *good]
    assert port.what_failed("\n".join(log)).splitlines() == log[50:53]
    assert port.what_failed("\n".join(good)).splitlines() == good[-40:]


def test_equal_files_are_not_compiled_again(tmp_path):
    for name, text in {"fresh/a": "1", "fresh/b/c": "2", "old/a": "1", "old/b/c": "0", "old/gone": ""}.items():
        (tmp_path / name).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / name).write_text(text)
    before = (tmp_path / "old/a").stat().st_mtime_ns
    port.renew(tmp_path / "fresh", tmp_path / "old")
    assert (tmp_path / "old/a").stat().st_mtime_ns == before
    assert (tmp_path / "old/b/c").read_text() == "2"
    assert not (tmp_path / "old/gone").exists()


@pytest.mark.inputs
def test_shift_and_the_wheel_arrive_on_a_mac(tmp_path):
    """macOS turns the wheel sideways while Shift is held, and SDL 1.2 knows no such wheel."""
    libraries = port.fetch(workspace() / "inputs/port", port.read_libraries(port.LIBRARIES))
    source = port._patched(libraries["sdl12-compat"], "sdl12-compat", tmp_path) / "src/SDL12_compat.c"
    wheel = source.read_text().split("case SDL_MOUSEWHEEL:")[1].split("break;")[0]
    assert "wheel.x == 0 || !(SDL20_GetModState() & KMOD_SHIFT)" in wheel
    include = libraries["SDL2"] / "include"
    done = subprocess.run(["cc", "-fsyntax-only", "-w", f"-I{include}", source], capture_output=True, text=True)
    assert done.returncode == 0, done.stderr


INCLUDE = re.compile(rb'^\s*#\s*include\s*"([^"]+)"', re.M)


@pytest.mark.skipif(not (workspace() / "private/uplink").exists(), reason="needs the full source")
def test_names_of_headers_have_the_right_letters():
    """macOS and Windows take any, Linux does not."""
    game = workspace() / "private/uplink/uplink/src"
    there = {p.relative_to(game).as_posix() for p in game.rglob("*.h")}
    lower = {name.lower() for name in there}
    wrong = {
        (path.name, name)
        for path in game.rglob("*.[ch]*")
        for name in (n.decode("latin-1") for n in INCLUDE.findall(path.read_bytes()))
        if name not in there and name.lower() in lower
    }
    assert {pair for pair in wrong if pair[0] != "ExceptionHandler.cpp"} == set()  # never compiled


FULL = (workspace() / "private/uplink").exists()
MAC_OWN = ("/usr/lib/", "/System/Library/")
WINDOWS_OWN = {
    *("advapi32 comdlg32 gdi32 glu32 imm32 kernel32 msvcrt ole32 oleaut32 opengl32".split()),
    *("setupapi shell32 user32 version winmm ws2_32".split()),
}
LINUX_OWN = re.compile(r"(ld-linux|lib(c|m|dl|rt|pthread|gcc_s|stdc\+\+|asound|GL|X\w+|xcb)\.so)")


@pytest.fixture(scope="module")
def built(tmp_path_factory):
    """Every system is built once. The folder of the build stays in private/analysis."""
    folders = {}

    def build(system):
        if system not in folders:
            out = tmp_path_factory.mktemp(system) / "out"
            folders[system] = port.build(workspace(), workspace() / "private/uplink", system, out)
        return folders[system]

    return build


def without_paths(*programs):
    """No path of this computer may stand in a program, it has the name of its owner."""
    for program in programs:
        data = program.read_bytes()
        for path in (str(workspace()), str(os.path.expanduser("~"))):
            assert path.encode() not in data, (program.name, path)


def shows_own_computer(game, system):
    """Who registers sees a computer with the sign of their own system."""
    data = game.read_bytes()
    names = ("linux", "mac", "win32")
    assert [n for n in names if f"start/localhost_{n}.png".encode() in data] == [system]


def output(*command):
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout


@pytest.mark.skipif(not FULL or os.uname().sysname != "Darwin", reason="needs a Mac and the source")
def test_mac_application_needs_only_itself_and_the_system(built):
    app = built("mac") / "Uplink Reconnected.app/Contents"
    inside = {p.name for p in (app / "Frameworks").iterdir()}
    assert inside == {"libSDL-1.2.0.dylib", "libSDL2-2.0.0.dylib"}
    programs = [app / "MacOS/uplink-reconnected", app / "MacOS/reconnected-game", *(app / "Frameworks").iterdir()]
    for program in programs:
        for line in output("otool", "-L", program).splitlines()[1:]:
            name = line.split(" (")[0].strip()
            assert name.startswith(MAC_OWN) or name.split("/")[-1] in inside, (program, name)
        commands = output("otool", "-l", program)
        assert "/opt/homebrew" not in commands and re.search(r"minos 11\.0\n", commands)
        subprocess.run(["codesign", "--verify", "--strict", program], check=True)
    without_paths(*programs)
    shows_own_computer(app / "MacOS/reconnected-game", "mac")
    named = plistlib.loads((app / "Info.plist").read_bytes())["CFBundleIconFile"]
    assert (app / f"Resources/{named}.icns").read_bytes().startswith(b"icns")
    assert "@executable_path/../Frameworks" in output("otool", "-l", app / "MacOS/reconnected-game")


@pytest.mark.skipif(not FULL or not shutil.which("x86_64-w64-mingw32-g++"), reason="needs MinGW")
def test_windows_folder_needs_only_itself_and_the_system(built):
    folder = built("windows")
    inside = {p.name.lower() for p in folder.iterdir()}
    assert {"uplink-reconnected.exe", "reconnected-game.exe", "sdl.dll", "sdl2.dll"} <= inside
    shows_own_computer(folder / "reconnected-game.exe", "win32")
    # The large picture of the icon stands in the program as it is
    icon = (public_root() / "port/launcher/icon.ico").read_bytes()
    large = icon[icon.rindex(b"\x89PNG") :]
    assert large in (folder / "uplink-reconnected.exe").read_bytes() and large in (folder / "reconnected-game.exe").read_bytes()
    programs = [p for p in folder.iterdir() if p.suffix in (".exe", ".dll")]
    without_paths(*programs)
    for program in programs:
        text = output("x86_64-w64-mingw32-objdump", "-p", program)
        for name in re.findall(r"DLL Name: (\S+)", text):
            name = name.lower()
            own = name.removesuffix(".dll") in WINDOWS_OWN or name.startswith("api-ms-win-crt-")
            assert own or name in inside, (program.name, name)
        if program.suffix == ".exe":
            assert "(Windows GUI)" in text and "AllocConsole" not in text
            assert b"<activeCodePage" in program.read_bytes()


@pytest.mark.container
@pytest.mark.inputs
@pytest.mark.skipif(not FULL, reason="needs the full source")
def test_linux_folder_needs_only_itself_and_the_system(built):
    from elftools.elf.elffile import ELFFile

    folder = built("linux")
    inside = {p.name for p in (folder / "lib").iterdir()}
    assert inside == {"libSDL-1.2.so.0", "libSDL2-2.0.so.0", "libGLU.so.1"}
    programs = [folder / "uplink-reconnected", folder / "reconnected-game", *(folder / "lib").iterdir()]
    shows_own_computer(folder / "reconnected-game", "linux")
    without_paths(*programs)
    for program in programs:
        with open(program, "rb") as f:
            tags = list(ELFFile(f).get_section_by_name(".dynamic").iter_tags())
        for tag in tags:
            if tag.entry.d_tag == "DT_NEEDED":
                assert LINUX_OWN.match(tag.needed) or tag.needed in inside, (program.name, tag.needed)
        if program.name == "reconnected-game":
            assert [t.rpath for t in tags if t.entry.d_tag == "DT_RPATH"] == ["$ORIGIN/lib"]


@pytest.mark.container
@pytest.mark.inputs
@pytest.mark.skipif(not FULL, reason="needs the full source")
def test_linux_build_does_not_start_without_uplink(built, tmp_path):
    program = built("linux") / "reconnected-game"
    result = run_program(workspace(), program, tmp_path / "out", tmp_path / "home", seconds=20)
    assert result.exit_code == 3
    assert "Uplink: Reconnected is a mod and needs Uplink by Introversion Software" in result.log


@pytest.mark.parametrize("system", ["windows", "linux"])
def test_package_has_no_original_file(tmp_path, system):
    folder = tmp_path / "folder"
    (folder / "licences").mkdir(parents=True)
    for name in ("uplink-reconnected", "reconnected-game", "reconnected.dat", "README.txt", "licences/SDL2.txt"):
        (folder / name).write_text(name)
    out = tmp_path / ("mod.zip" if system == "windows" else "mod.tar.gz")
    port.pack(folder, system, out)
    shutil.unpack_archive(out, tmp_path / "unpacked")
    names = {p.relative_to(tmp_path / "unpacked").as_posix() for p in (tmp_path / "unpacked").rglob("*")}
    assert "Uplink Reconnected/README.txt" in names and "Uplink Reconnected/licences/SDL2.txt" in names
    for wrong in ("data.dat", "users/agent.usr", "graphics.dat", "launcher.log"):
        (folder / wrong).parent.mkdir(exist_ok=True)
        (folder / wrong).write_text("x")
        with pytest.raises(InputError, match=wrong.split("/")[0]):
            port.pack(folder, system, tmp_path / f"other{out.suffix}")
        (folder / wrong).unlink()
        if "/" in wrong:
            (folder / wrong).parent.rmdir()


def test_mac_package_has_the_whole_application_and_nothing_else(tmp_path):
    folder, contents = tmp_path / "folder", "Uplink Reconnected.app/Contents"
    inside = (
        "Info.plist", "_CodeSignature/CodeResources", "MacOS/uplink-reconnected", "MacOS/reconnected-game",
        "Frameworks/libSDL-1.2.0.dylib", "Frameworks/libSDL2-2.0.0.dylib", "Resources/reconnected.dat", "Resources/icon.icns",
    )
    names = {"README.txt", "licences/SDL2.txt", *(f"{contents}/{name}" for name in inside)}
    for name in names:
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_text(name)
    port.pack(folder, "mac", tmp_path / "mod.zip")
    with zipfile.ZipFile(tmp_path / "mod.zip") as archive:
        modes = {i.filename.removeprefix("Uplink Reconnected/"): i.external_attr >> 16 & 0o777 for i in archive.infolist()}
    assert set(modes) == names
    assert {n for n, mode in modes.items() if mode == 0o755} == {f"{contents}/MacOS/uplink-reconnected", f"{contents}/MacOS/reconnected-game"}
    for wrong in ("graphics.dat", f"{contents}/Resources/data.dat", f"{contents}/MacOS/Uplink"):
        (folder / wrong).write_text("x")
        with pytest.raises(InputError, match=wrong.split("/")[-1]):
            port.pack(folder, "mac", tmp_path / "other.zip")
        (folder / wrong).unlink()


@pytest.mark.skipif(not FULL or os.uname().sysname != "Darwin", reason="needs a Mac and the source")
def test_packed_mac_version_is_for_every_mac_and_wants_uplink(tmp_path):
    out = port.build(workspace(), workspace() / "private/uplink", "mac", tmp_path / "out", every_mac=True)
    port.pack(out, "mac", tmp_path / "mod.zip")
    subprocess.run(["ditto", "-xk", tmp_path / "mod.zip", tmp_path / "unpacked"], check=True)
    app = tmp_path / "unpacked/Uplink Reconnected/Uplink Reconnected.app"
    subprocess.run(["codesign", "--verify", "--deep", "--strict", app], check=True)
    programs = [*(app / "Contents/MacOS").iterdir(), *(app / "Contents/Frameworks").iterdir()]
    without_paths(*programs)
    for program in programs:
        assert set(output("lipo", "-archs", program).split()) == {"arm64", "x86_64"}
    # Neither the launcher nor the game does anything without Uplink, on both kinds of processor
    nothing = tmp_path / "nothing"
    nothing.mkdir()
    for kind in ("arm64", "x86_64"):
        if subprocess.run(["arch", f"-{kind}", "/usr/bin/true"], capture_output=True).returncode:
            continue
        for command in (["uplink-reconnected", "--console", "--check", "--uplink", nothing], ["reconnected-game"]):
            done = subprocess.run(
                ["arch", f"-{kind}", app / "Contents/MacOS" / command[0], *command[1:]],
                capture_output=True, text=True, timeout=60, cwd=nothing, env={"HOME": str(nothing), "PATH": "/usr/bin"},
            )
            assert done.returncode == 3, (kind, command, done)


@pytest.mark.parametrize("system", port.SYSTEMS)
def test_origin_of_every_library_is_named(system):
    text = port._origins(system)
    for library in port.read_libraries(port.LIBRARIES):
        assert library.url in text
    for name in ("MikMod", "tcp4u", "irclib", "puff", "terra", "FreeType"):
        assert name in text
    assert "UnRAR" not in text


def test_readme_says_that_uplink_is_needed():
    text = " ".join((ROOT / "README.txt").read_text(encoding="utf-8").split())
    assert "only if a copy of Uplink, purchased from Introversion Software" in text
    assert "is also installed on the machine" in text
