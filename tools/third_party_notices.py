#!/usr/bin/env python3
"""Writes THIRD-PARTY-NOTICES.txt for a release: the licence of every library built into the program or shipped beside
it (docs/CI.md, "Releases"). Most of those licences (MIT, BSD, Apache 2.0) ask that their notice come with every copy
of the program, so the AppImage and the Windows zip carry this file.

    python3 tools/third_party_notices.py BUILD_DIR OUTPUT

BUILD_DIR is the build folder of the release (build/relwithdebinfo or build/windows-clang-relwithdebinfo). The notices
are read from the build itself, so they follow the libraries when a version changes:
- the libraries LibUltraShip fetches into BUILD_DIR/_deps, ImGui in build/_sources, and LibUltraShip itself;
- on Linux, the libraries the AppImage carries (the program's shared libraries, less those every Linux system has),
  each with its Debian package's copyright file, and the headers compiled in from Debian packages (nlohmann-json);
- on Windows, every library vcpkg built into the program, with vcpkg's copyright file (build/_vcpkg).
A notice that cannot be found stops the script with an error, so no release goes out without one.
"""
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Libraries every Linux system has its own of: linuxdeploy leaves them out of the AppImage.
LINUX_SYSTEM = ("linux-vdso", "ld-linux", "libc.so", "libm.so", "libdl.so", "libpthread.so", "librt.so", "libgcc_s.so",
                "libstdc++.so", "libOpenGL.so", "libGLdispatch.so", "libGL.so", "libGLX.so", "libEGL.so", "libz.so")
# Debian packages whose headers are compiled into the program (no shared library to find them by).
LINUX_HEADERS = ("nlohmann-json3-dev",)
# Licences a Debian copyright file may name instead of quoting, whose text must come with the program: OpenSSL's
# libcrypto is under Apache 2.0. The other licences these files name (GPL for Debian's packaging scripts, Artistic and
# GPL-1 for OpenSSL's Perl tools) cover files that are not built into the program.
COMMON_LICENCES = ("Apache-2.0",)


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read().strip()


def first(pattern):
    """The one file matching pattern, or an error."""
    hits = sorted(glob.glob(pattern))
    if not hits:
        sys.exit(f"third_party_notices: no file matches {pattern}")
    return hits[0]


def stb_licence(path):
    """stb_image.h keeps its licence (MIT, or public domain) at the end of the file."""
    text = read(path)
    start = text.find("This software is available under 2 licenses")
    if start < 0:
        sys.exit(f"third_party_notices: no licence found in {path}")
    return text[start:].rstrip("*/ \n")


def built_libraries(build):
    """(name, licence text) for the libraries every build has, from the build's own sources."""
    deps = os.path.join(build, "_deps")
    found = [
        ("LibUltraShip", read(os.path.join(ROOT, "lib", "libultraship", "LICENSE"))),
        ("Dear ImGui", read(first(os.path.join(ROOT, "build", "_sources", "imgui-*", "LICENSE.txt")))),
        ("Guidelines Support Library (GSL)", read(first(os.path.join(deps, "gsl-src", "LICENSE")))),
        ("Monocypher", read(first(os.path.join(deps, "monocypher-src", "LICENCE.md")))),
        ("prism", read(first(os.path.join(deps, "prism-src", "LICENSE")))),
        ("thread-pool", read(first(os.path.join(deps, "threadpool-src", "LICENSE.txt")))),
        ("stb_image", stb_licence(first(os.path.join(deps, "stb", "stb_image.h")))),
        ("SDL_GameControllerDB (gamecontrollerdb.txt)",
         read(os.path.join(ROOT, "lib", "SDL_GameControllerDB", "LICENSE"))),
    ]
    sdl = os.path.join(deps, "sdl3-src", "LICENSE.txt")
    if os.path.exists(sdl):  # Linux builds SDL3 from source; Windows takes it from vcpkg
        found.append(("SDL3", read(sdl)))
    return found


def debian_package(path):
    """The Debian package that installed a file (merged /usr: the database may name either path)."""
    for candidate in (path, "/usr" + path if not path.startswith("/usr/") else path[4:]):
        result = subprocess.run(["dpkg", "-S", candidate], capture_output=True, text=True)
        if result.returncode == 0:
            return result.stdout.split(":")[0].strip()
    sys.exit(f"third_party_notices: no Debian package owns {path}")


def linux_libraries(program):
    """(name, licence text) for the shared libraries the AppImage carries, and the compiled-in headers."""
    out = subprocess.run(["ldd", program], capture_output=True, text=True, check=True).stdout
    packages = []
    for line in out.splitlines():
        m = re.match(r"\s*(\S+) => (\S+)", line)
        if m and not m.group(1).startswith(LINUX_SYSTEM):
            packages.append((m.group(1), debian_package(m.group(2))))
    packages += [(p, p) for p in LINUX_HEADERS]
    found, licences = [], set()
    for name, package in packages:
        text = read(first(f"/usr/share/doc/{package}/copyright"))
        found.append((f"{name} (Debian package {package})", text))
        licences.update(c for c in COMMON_LICENCES if "/usr/share/common-licenses/" + c in text)
    for licence in sorted(licences):
        found.append((f"The {licence} licence named above", read(f"/usr/share/common-licenses/{licence}")))
    return found


def windows_libraries():
    """(name, licence text) for every library vcpkg built (its helper ports, vcpkg-*, build nothing in)."""
    shares = sorted(glob.glob(os.path.join(ROOT, "build", "_vcpkg", "installed", "*-windows-static", "share", "*",
                                           "copyright")))
    found = [(os.path.basename(os.path.dirname(p)) + " (vcpkg)", read(p)) for p in shares
             if not os.path.basename(os.path.dirname(p)).startswith("vcpkg-")]
    if not found:
        sys.exit("third_party_notices: no vcpkg copyright files under build/_vcpkg/installed")
    return found


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: third_party_notices.py BUILD_DIR OUTPUT")
    build, output = sys.argv[1], sys.argv[2]
    found = built_libraries(build)
    if sys.platform.startswith("linux"):
        found += linux_libraries(os.path.join(build, "turnbuckle-dive"))
    elif sys.platform == "win32":
        found += windows_libraries()
    parts = ["Turnbuckle Dive is MIT-licensed (LICENSE below). It is built with the libraries listed here; each one's",
             "licence follows its name.", "", "=" * 78, "Turnbuckle Dive", "=" * 78,
             read(os.path.join(ROOT, "LICENSE"))]
    for name, text in found:
        parts += ["", "=" * 78, name, "=" * 78, text]
    with open(output, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(parts) + "\n")
    print(f"third_party_notices: {len(found)} notices written to {output}")


main()
