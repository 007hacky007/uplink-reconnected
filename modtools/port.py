"""Build the versions for players: macOS, Windows and Linux."""

import hashlib
import re
import shutil
import subprocess
import tarfile
import tempfile
import zipfile
from dataclasses import dataclass
from pathlib import Path

from modtools import download, moddata
from modtools.build import BuildError, image_id, run_in_container
from modtools.inputs import InputError, public_root
from modtools.libraries import LIBRARIES as INSIDE
from modtools.libraries import _place
from modtools.link import link_port
from modtools.objects import FLAGS, GAME, NEW, NEW_NAMED, OWN, sources


@dataclass(frozen=True)
class Archive:
    name: str
    version: str
    url: str
    sha256: str


def read_libraries(path: Path) -> list[Archive]:
    """The further libraries: name, version, address and SHA-256, with tabs between."""
    found = []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) != 4 or len(parts[3]) != 64:
            raise InputError(f"{path.name}:{number}: expected name, version, address and SHA-256")
        found.append(Archive(*parts))
    return found


def _unpack(library: Archive, target: Path) -> None:
    file_name = library.url.rsplit("/", 1)[-1]
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        file = Path(scratch) / file_name
        download.fetch([library.url], library.sha256, file)
        unpacked = Path(scratch) / "unpacked"
        shutil.unpack_archive(file, unpacked, **({} if file_name.endswith(".zip") else {"filter": "data"}))
        download.move(unpacked, target)


def fetch(directory: Path, libraries: list[Archive]) -> dict[str, Path]:
    """Download what is missing. Returns the top folder of every library by name."""
    directory.mkdir(parents=True, exist_ok=True)
    found = {}
    for library in libraries:
        target = directory / f"{library.name}-{library.version}"
        if not target.is_dir():
            _unpack(library, target)
        (found[library.name],) = [p for p in target.iterdir() if p.is_dir()]
    return found


WITHOUT = ("unrar", "archive_reader")  # port/game/start.cpp takes their place
LIBRARIES = public_root() / "port/libraries.txt"
SYSTEMS = ("mac", "windows", "linux")


def _patched(source: Path, name: str, build: Path) -> Path:
    """A library with the changes in port/patches."""
    target = build / name
    patch = public_root() / f"port/patches/{name}.patch"
    if not shutil.which("patch"):
        raise BuildError("the command `patch` is missing, please install it")
    with tempfile.TemporaryDirectory(dir=build) as scratch:
        fresh = Path(scratch) / name
        shutil.copytree(source, fresh)
        done = subprocess.run(
            ["patch", "-p1", "-s", "-i", patch], cwd=fresh, capture_output=True, text=True
        )
        if done.returncode:
            raise BuildError(f"{patch.name} does not fit this {name}: {done.stdout}")
        renew(fresh, target)
    return target


def renew(fresh: Path, target: Path) -> None:
    """Make target equal to fresh. Equal files keep their date, or everything is compiled again."""
    new = {p.relative_to(fresh) for p in fresh.rglob("*") if p.is_file()}
    old = {p.relative_to(target) for p in target.rglob("*") if p.is_file()}
    for name in old - new:
        (target / name).unlink()
    for name in new:
        if name not in old or (target / name).read_bytes() != (fresh / name).read_bytes():
            (target / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(fresh / name, target / name)


def _cmake(values: dict[str, list]) -> str:
    """Lists for CMake, every value in brackets that keep its characters."""
    lines = []
    for name, entries in values.items():
        lines += [f"set ( {name}", *(f"\t[==[{entry}]==]" for entry in entries), ")"]
    return "\n".join(lines) + "\n"


def write_sources(ws: Path, tree: Path, build: Path, system: str) -> Path:
    """The names of all sources for port/CMakeLists.txt, from the lists of the Linux build."""
    crisscross = _patched(ws / "inputs/crisscross/source", "crisscross", build)
    named = build / "named"
    named.mkdir(exist_ok=True)
    for name, place in NEW_NAMED.items():
        if not (named / name).is_symlink() or (named / name).readlink() != ws / place:
            (named / name).unlink(missing_ok=True)
            (named / name).symlink_to(ws / place)

    def moved(path: Path) -> Path:
        """The patched CrissCross instead of the original."""
        old = ws / "inputs/crisscross/source"
        return crisscross / path.relative_to(old) if path.is_relative_to(old) else path

    unix = "contrib/irclib/linux"  # headers and code in the place of Windows' own
    values: dict[str, list] = {"MOD_LIBRARIES": []}
    for library in INSIDE:
        name = library.name.replace(" ", "_")
        if name in WITHOUT:
            continue
        root = _place(library.root, ws, tree)
        files = [root / f for f in library.files(ws, tree).values()]
        # X11's list of screens, see port/compat/screens.c
        files = [f for f in files if f.name != "thardware.c"]
        includes = [_place(i, ws, tree) if "/" in i and not (root / i).exists() else root / i
                    for i in library.includes]  # fmt: skip
        flags = [f for f in library.flags if f not in ("-O2", "-DLinux", "-DUNIX")]
        if system == "windows":
            files = [f for f in files if unix not in f.as_posix()]
            includes = [i for i in includes if not i.as_posix().endswith(unix)]
            flags += ["-DWIN32", *(["-D_WINDOWS"] if name == "tcp4u" else [])]
        else:
            flags = [f for f in flags if f != "-fpermissive"]
            flags += [f for f in library.flags if f in ("-DLinux", "-DUNIX")]
        values["MOD_LIBRARIES"].append(name)
        values[f"{name}_FILES"] = [moved(f) for f in files]
        values[f"{name}_INCLUDES"] = [moved(i) for i in includes]
        values[f"{name}_FLAGS"] = [*dict.fromkeys([*flags, "-w"])]

    public = public_root()
    own = [name for name in OWN if system != "windows" or not name.endswith("/linux")]
    values["MOD_GAME_FILES"] = [
        tree / name for name in sources(tree, public / "lists/not-compiled.txt")
    ]
    values["MOD_GAME_INCLUDES"] = [
        *(tree / GAME, *(p for p in sorted((tree / "lib").iterdir()) if p.is_dir())),
        *(public / "container/shims", crisscross),
        *(tree / name for name in own),
        *(ws / place for place in NEW.values()),
        named,
    ]
    values["MOD_GAME_DEFINITIONS"] = [f[2:] for f in FLAGS if f.startswith("-D")]
    values["WORKSPACE"] = [ws]
    values["ZLIB_SOURCE"] = [ws / ZLIB]

    libraries = fetch(ws / "inputs/port", read_libraries(LIBRARIES))
    if system == "mac":  # the wheel with Shift
        libraries["sdl12-compat"] = _patched(libraries["sdl12-compat"], "sdl12-compat", build)
    values |= {f"LIB_{name}": [path] for name, path in libraries.items()}
    values["MIKMOD"] = [_mikmod(libraries, build)]
    out = build / "sources.cmake"
    out.write_text(_cmake(values), encoding="utf-8")
    return out


def what_failed(log: str) -> str:
    """The messages of the compiler without the hundreds of files that went well."""
    lines = log.splitlines()
    marks = ("error:", "Error:", "undefined reference", "Undefined symbols", "ld: ")
    found = [n for n, line in enumerate(lines) if any(mark in line for mark in marks)]
    if not found:
        return "\n".join(lines[-40:])
    return "\n".join(dict.fromkeys(line for n in found[:10] for line in lines[n : n + 3]))


def _cmake_build(ws: Path, tree: Path, system: str, every_mac: bool = False) -> Path:
    """Compile and link with CMake. Returns the folder of the build, which is kept."""
    folder = ws / f"private/analysis/port-{system}{'-all' if every_mac else ''}"
    folder.mkdir(parents=True, exist_ok=True)
    names = write_sources(ws, tree, folder, system)
    options = [f"-DMOD_SOURCES={names}", "-DCMAKE_BUILD_TYPE=Release"]
    if system == "mac":
        options.append("-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0")
    if every_mac:
        options.append("-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64")
    if system == "windows":
        options.append(f"-DCMAKE_TOOLCHAIN_FILE={public_root() / 'port/windows.cmake'}")
    source = public_root() / "port"
    cache = folder / "build/CMakeCache.txt"
    if cache.is_file() and f"CMAKE_HOME_DIRECTORY:INTERNAL={source}\n" not in cache.read_text(errors="replace"):
        shutil.rmtree(folder / "build")  # the repository was moved, CMake wants a new start then
    for name in ("cmake", "ninja"):
        if not shutil.which(name):
            raise BuildError(f"{name} is missing, `./dev build` brings it along")
    for command in (
        ["cmake", "-G", "Ninja", "-S", source, "-B", folder / "build", *options],
        ["cmake", "--build", folder / "build", "--parallel", "6", "--", "-k", "0"],
    ):
        done = subprocess.run(command, capture_output=True, text=True, errors="replace")
        (folder / "log.txt").write_text(done.stdout + done.stderr)
        if done.returncode:
            raise BuildError(f"{what_failed(done.stdout + done.stderr)}\nThe whole text is in {folder / 'log.txt'}")
    return folder / "build"


def _run(*command: str | Path) -> None:
    done = subprocess.run(command, capture_output=True, text=True, errors="replace")
    if done.returncode:
        raise BuildError(f"{command[0]}: {(done.stdout + done.stderr).strip()}")


# Where each library says what it allows. The game's own ones come first.
LICENCES = {
    "CrissCross": "inputs/crisscross/COPYING",
    "zlib": "inputs/lib/zlib-1.2.8/zlib-1.2.8/README",
    "FreeType": "inputs/lib/freetype-2.5.0.1/freetype-2.5.0.1/docs/FTL.TXT",
    "FTGL": "inputs/lib/ftgl-2.1.3-rc5/ftgl-2.1.3~rc5/COPYING",
    "tcp4u": "inputs/uplink155/contrib/tcp4u.331/LICENSE",
}
FETCHED_LICENCES = {
    "SDL2": "LICENSE.txt",
    "sdl12-compat": "LICENSE.txt",
    "SDL_mixer": "COPYING",
    "SDL_image": "COPYING",
    "libogg": "COPYING",
    "libvorbis": "COPYING",
    "libpng": "LICENSE",
    "tinyfiledialogs": "tinyfiledialogs.h",
}


def _origins(system: str) -> str:
    """Where the source of every library inside is, as the LGPL and others want it."""
    known = (public_root() / "lists/libraries.md").read_text(encoding="utf-8")
    ours = known.split("## Sources")[0].split("| Library |")[1].splitlines()[2:]
    rows = [[cell.strip() for cell in line.split("|")[1:4]] for line in ours if line.startswith("|")]
    rows = [row for row in rows if "UnRAR" not in row[0]]
    rows.append(["puff", "2.3, from zlib 1.2.8", "zlib"])
    lines = ["Libraries inside the game", ""]
    lines += [f"{name}: version {version}, licence: {licence}" for name, version, licence in rows]
    lines += ["", "Libraries for this system", ""]
    for library in read_libraries(LIBRARIES):
        lines.append(f"{library.name} {library.version}: {library.url}")
    lines.append("MikMod 3.1.12 (LGPL): inside the archive of SDL_mixer")
    if system == "linux":
        lines.append("GLU 9.0.0 (SGI FreeB): package libglu1-mesa of Ubuntu 18.04")
    return "\n".join(lines) + "\n"


def _texts(ws: Path, folder: Path, system: str) -> None:
    """The read-me and the licences."""
    shutil.copyfile(public_root() / "port/README.txt", folder / "README.txt")
    libraries = fetch(ws / "inputs/port", read_libraries(LIBRARIES))
    places = {name: ws / place for name, place in LICENCES.items()}
    for name, file in FETCHED_LICENCES.items():
        places[name] = libraries[name] / file
    build = ws / f"private/analysis/port-{system}"
    places["MikMod"] = _mikmod(libraries, build) / "COPYING.LESSER"
    if system == "windows":
        compiler = Path(shutil.which("x86_64-w64-mingw32-gcc") or "").resolve()
        texts = (p / name for p in compiler.parents for name in MINGW_LICENCES)
        found = next((p for p in texts if p.is_file()), None)
        if not found:
            raise BuildError("the licence of MinGW-w64 was not found beside its compiler")
        places["MinGW-w64"] = found
    (folder / "licences").mkdir(exist_ok=True)
    (folder / "licences/SOURCES.txt").write_text(_origins(system), encoding="utf-8")
    for name, path in places.items():
        text = path.read_bytes()
        if path.suffix == ".h":  # its licence is the comment at the top
            text = text[: text.index(b"*/") + 2] + b"\n"
        (folder / f"licences/{name}.txt").write_bytes(text)


# With Homebrew, and with Debian and Ubuntu
MINGW_LICENCES = ("COPYING", "share/doc/mingw-w64/COPYING", "share/doc/mingw-w64-common/copyright")
ZLIB = "inputs/lib/zlib-1.2.8/zlib-1.2.8"


def _mikmod(libraries: dict[str, Path], build: Path) -> Path:
    """The source of MikMod, which SDL_mixer brings along."""
    target = build / "mikmod-source"
    if not target.is_dir():
        shutil.unpack_archive(libraries["SDL_mixer"] / "libmikmod-3.1.12.zip", target)
    return target / "libmikmod-3.1.12.patched"


def _linux_libraries(ws: Path, libraries: dict[str, Path]) -> Path:
    """Compile the further libraries in the build container. Kept until something changes."""
    script = public_root() / "port/linux/libraries.sh"
    build = ws / "private/analysis/port-linux"
    build.mkdir(parents=True, exist_ok=True)
    own = public_root() / "port/common/recording.c"
    parts = script.read_bytes() + LIBRARIES.read_bytes() + own.read_bytes() + image_id().encode()
    done = build / hashlib.sha256(parts).hexdigest()[:16]
    if done.is_dir():
        return done
    with tempfile.TemporaryDirectory(dir=build) as scratch:
        out = Path(scratch) / "out"
        out.mkdir()
        mounts = {f"/lib-sources/{name}": path for name, path in libraries.items()}
        mounts |= {"/mikmod": _mikmod(libraries, build), "/zlib": ws / ZLIB}
        run_in_container(
            public_root() / "port", ["bash", "/tree/linux/libraries.sh"], mounts, writable=out
        )
        out.rename(done)
    return done


def _collect_mac(done: Path, out: Path) -> None:
    contents = out / f"{NAME}.app/Contents"
    for name in ("MacOS", "Frameworks", "Resources"):
        (contents / name).mkdir(parents=True)
    shutil.copyfile(public_root() / "port/launcher/Info.plist", contents / "Info.plist")
    shutil.copyfile(public_root() / "port/launcher/icon.icns", contents / "Resources/icon.icns")
    files = [("uplink-reconnected", "MacOS"), ("reconnected-game", "MacOS")]
    files += [("sdl12/libSDL-1.2.0.dylib", "Frameworks"), ("sdl2/libSDL2-2.0.0.dylib", "Frameworks")]
    for name, place in files:
        target = contents / place / Path(name).name
        shutil.copy(done / name, target)
        _run("strip", "-x", target)
        _run("codesign", "--force", "--sign", "-", target)


def _collect_windows(done: Path, out: Path) -> None:
    for name in ("uplink-reconnected.exe", "reconnected-game.exe", "sdl12/SDL.dll", "sdl2/SDL2.dll"):
        target = out / Path(name).name
        shutil.copy(done / name, target)
        _run("x86_64-w64-mingw32-strip", target)


def build(ws: Path, tree: Path, system: str, out: Path, every_mac: bool = False) -> Path:
    """Make a folder with the game for this system, the launcher and their libraries.

    A build for the Mac is for the processor of this Mac, or for those of Apple and Intel.
    """
    if system not in SYSTEMS:
        raise InputError(f"{system}: expected one of {', '.join(SYSTEMS)}")
    if out.exists():
        raise InputError(f"{out}: already exists")
    if system == "linux":
        libraries = fetch(ws / "inputs/port", read_libraries(LIBRARIES))
        link_port(ws, tree, libraries["tinyfiledialogs"], _linux_libraries(ws, libraries), out)
    else:
        done = _cmake_build(ws, tree, system, every_mac)
        out.mkdir(parents=True)
        (_collect_mac if system == "mac" else _collect_windows)(done, out)
    inside = out / f"{NAME}.app/Contents/Resources" if system == "mac" else out
    moddata.write(inside / moddata.PACKAGE)
    if system == "mac":
        _run("codesign", "--force", "--sign", "-", out / f"{NAME}.app")
    _texts(ws, out, system)
    return out


NAME = "Uplink Reconnected"  # as in port/common/places.cpp. Windows allows no colon in it
PACKED = re.compile(
    r"(uplink-reconnected|reconnected-game)(\.exe)?|README\.txt|reconnected\.dat|SDL2?\.dll|lib/lib[^/]+\.so[.\d]*|licences/[^/]+\.txt"
)
PACKED_MAC = re.compile(
    r"README\.txt|licences/[^/]+\.txt|Uplink Reconnected\.app/Contents/"
    r"(Info\.plist|_CodeSignature/CodeResources|MacOS/(uplink-reconnected|reconnected-game)|Frameworks/libSDL2?-[\d.]+\.dylib"
    r"|Resources/(reconnected\.dat|icon\.icns))"
)
PROGRAMS = ("uplink-reconnected", "reconnected-game")


def pack(folder: Path, system: str, out: Path) -> None:
    """Put a build into an archive. Only what the build itself makes may be inside."""
    if out.exists():
        raise InputError(f"{out}: already exists")
    files = sorted(p for p in folder.rglob("*") if p.is_symlink() or not p.is_dir())
    names = [p.relative_to(folder).as_posix() for p in files]
    for name, path in zip(names, files):
        if path.is_symlink() or not (PACKED_MAC if system == "mac" else PACKED).fullmatch(name):
            raise InputError(f"{name}: does not belong into a package")
    for needed in ("README.txt", moddata.PACKAGE):
        if not any(name.split("/")[-1] == needed for name in names):
            raise InputError(f"{needed}: missing")
    if system in ("windows", "mac"):
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
            for name, path in zip(names, files):
                info = zipfile.ZipInfo(f"{NAME}/{name}")
                if system == "mac":
                    info.create_system = 3  # the Mac reads from it which files are programs
                    info.external_attr = (0o100755 if path.name in PROGRAMS else 0o100644) << 16
                archive.writestr(info, path.read_bytes(), zipfile.ZIP_DEFLATED)
        return
    with tarfile.open(out, "w:gz") as archive:
        for name, path in zip(names, files):
            info = tarfile.TarInfo(f"{NAME}/{name}")  # without the name of who made it
            info.size = path.stat().st_size
            info.mode = 0o755 if name in PROGRAMS else 0o644
            with open(path, "rb") as f:
                archive.addfile(info, f)
