"""Reads the game trace that a program of the trace preset writes (docs/TESTING.md, "The game trace") and writes a
report of the game's functions that ran: when each ran for the first time, the stretches of frames it ran in, how
often, its file in the decompilation and what that file says it does.

    python3 tools/game_trace.py [options] TRACE [PROGRAM]
    python3 tools/game_trace.py [options] --run PROGRAM [ARGUMENTS...]

TRACE is the file the program wrote (game_trace.txt in the folder it ran in, or the file TD_GAME_TRACE_OUT names), and
PROGRAM the program that wrote it, build/trace/turnbuckle-dive by default. With --run, the tool first runs PROGRAM with
its ARGUMENTS, the trace going to a temporary file; it exits with 77 when PROGRAM writes no trace (a program of another
preset, or one that found no ROM).

    --frames A-B    only the functions that ran between frames A and B, both included
    --only-there    with --frames: only the functions that ran there and at no other time of the run
    --code          the C code of each function in the report, from the decompilation
    --find NAME     one line about one function instead of the report; exits with 1 when it did not run
    --out FILE      the report into FILE instead of the screen

The report is Markdown. A frame is one of the game's frame hand-offs, 30 a second. It needs Python 3 and addr2line (GNU
binutils).
"""
import collections
import os
import re
import subprocess
import sys
import tempfile

FPS = 30            # the game's frames a second
MOMENT = FPS        # functions that first ran within a second of each other make one moment
OVERLAYS = {0: "no other code loaded", 1: "the menus' code loaded (overlay 1)",
            2: "the match's code loaded (overlay 2)"}


def clock(frame):
    return "%d:%02d" % (frame // FPS // 60, frame // FPS % 60)


def read_trace(path):
    last, full, other, overlays, functions = 0, False, 0, [], []
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\n").split("\t")
            if parts[0] == "last-frame":
                last = int(parts[1])
            elif parts[0] == "full":
                full = True
            elif parts[0] == "other-threads":
                other = int(parts[1])
            elif parts[0] == "overlay":
                overlays.append((int(parts[1]), int(parts[2])))
            elif parts[0] == "function":
                stretches = [tuple(int(x) for x in s.split("-")) for s in parts[4].split(",") if s]
                functions.append({"offset": int(parts[1], 16), "calls": int(parts[2]), "frames": int(parts[3]),
                                  "stretches": stretches, "first": stretches[0][0], "last": stretches[-1][1]})
    return last, full, other, overlays, functions


def name_functions(functions, program, decomp, port):
    """Each function's name, file (relative to the decompilation or to this repository) and line, from addr2line."""
    offsets = "".join("%#x\n" % f["offset"] for f in functions)
    out = subprocess.run(["addr2line", "-e", program, "-f", "-C"], input=offsets, capture_output=True, text=True,
                         check=True).stdout.splitlines()
    for i, f in enumerate(functions):
        name, where = out[2 * i], out[2 * i + 1].split(" (discriminator")[0]
        path, _, line = where.rpartition(":")
        f["name"] = name
        f["path"] = os.path.normpath(path) if path and path != "??" else ""
        f["line"] = int(line) if line.isdigit() else 0
        f["file"] = f["path"]
        for root, label in ((decomp, ""), (port, "turnbuckle-dive: ")):
            if f["path"].startswith(root + os.sep):
                f["file"] = label + f["path"][len(root) + 1:]


_SOURCES = {}


def source_lines(path):
    if path not in _SOURCES:
        try:
            with open(path, encoding="utf-8", errors="replace") as f:
                _SOURCES[path] = f.read().splitlines()
        except OSError:
            _SOURCES[path] = []
    return _SOURCES[path]


def definition_line(f):
    """The index of the line where the function's definition starts, or -1."""
    lines = source_lines(f["path"])
    pattern = re.compile(r"^[A-Za-z_][\w \t\*]*\b" + re.escape(f["name"]) + r"\s*\(")
    start = f["line"] - 1
    for i in range(min(start, len(lines) - 1), -1, -1):
        if pattern.match(lines[i]) and not lines[i].rstrip().endswith(";"):
            return i
        if start - i > 40:
            break
    for i, text in enumerate(lines):
        if pattern.match(text) and not text.rstrip().endswith(";"):
            return i
    return -1


def comment_block(lines, i):
    """The comment that ends on line i (with */), as one line of text, and the line it starts on."""
    end = i
    while i > 0 and "/*" not in lines[i]:
        i -= 1
    text = " ".join(l.strip().lstrip("/*").rstrip("*/").strip() for l in lines[i:end + 1])
    return re.sub(r"\s+", " ", text).strip(), i


MATCHING = ("dh.py", "lk.py", "m2c", "assembler", ".rodata", "regalloc", "permuter")
DRAFT = "(its code is still the machine's draft, from m2c; nothing explains it yet.)"


def kind_of(block):
    """What a comment is: the decompilation's @header or SDK line ("header"), a note for the PC ("pc": "PC: ...", "On
    PC ...", or one about port.h), a note on how the code matches the ROM's bytes ("matching"), or other text
    ("text")."""
    first = first_sentence(block, 10000)
    if block.startswith(("@header", "SDK:")):
        return "header"
    if block.startswith(("PC:", "On PC")) or "port.h" in first:
        return "pc"
    if any(word in block for word in MATCHING):
        return "matching"
    return "text"


def comment_above(f):
    """What the comments just above the function say: the first that is not one of the decompilation's notes for the
    PC ("PC: ..."), and the nearest PC note."""
    lines = source_lines(f["path"])
    i = definition_line(f) - 1
    note = ""
    while i >= 0:
        text = lines[i].strip()
        signature = f["name"] in text and "(" in text and not text.startswith(("/*", "*")) and not text.endswith("*/")
        if not text or text.startswith(("#if", "#else", "#elif", "#endif")) or signature:
            i -= 1  # blank lines, #ifdef TARGET_PC and the N64's own first line of the function
            continue
        if not text.endswith("*/"):
            break
        block, i = comment_block(lines, i)
        i -= 1
        kind = kind_of(block)
        if kind == "pc":
            note = note or block
        elif kind == "text":
            return block, note
    return "", note


def file_comment(f):
    """The first comment at the top level of the function's file, after its @header and before the function, that
    explains the file's function: not a note for the PC or on matching, not one inside an #if (which explains the
    declarations there), and not one that explains the code right after it (explains_other_code)."""
    lines = source_lines(f["path"])
    end = definition_line(f)
    depth, ifs, i = 0, 0, 0
    while i < (end if end >= 0 else len(lines)):
        text = lines[i].strip()
        if text.startswith("#if"):
            ifs += 1
        elif text.startswith("#endif"):
            ifs = max(0, ifs - 1)
        if depth == 0 and text.startswith("/*"):
            j = i
            while j < len(lines) - 1 and "*/" not in lines[j]:
                j += 1
            block, _ = comment_block(lines, j)
            if ifs == 0 and kind_of(block) == "text" and not explains_other_code(lines, j + 1, f["name"], j == i):
                return block
            i = j + 1
            continue
        depth += text.count("{") - text.count("}")
        i += 1
    return ""


def explains_other_code(lines, k, name, one_line):
    """Whether the comment that ends before line k explains the code right after it rather than the file's function: a
    macro (#define), the definition of another function, such as a small helper above the one traced, or for a comment
    of one line a declaration (a type, a variable, a function's prototype)."""
    while k < len(lines) and (not lines[k].strip() or lines[k].strip().startswith(("#if", "#else", "#elif", "#endif"))):
        k += 1
    if k >= len(lines):
        return False
    if lines[k].strip().startswith("#"):
        return True
    if one_line and (lines[k].rstrip().endswith(";") or lines[k].lstrip().startswith(("typedef", "extern", "struct"))):
        return True
    m = re.match(r"^[A-Za-z_][\w \t\*]*?\b(\w+)\s*\(", lines[k])
    return bool(m) and m.group(1) != name and not lines[k].rstrip().endswith(";")


def sdk_comment(f):
    """The one-line comment that names where a Nintendo SDK function comes from, at the top of its file ("SDK: ...")."""
    for text in source_lines(f["path"])[:20]:
        m = re.match(r"\s*/\*\s*(SDK:.*?)\s*\*/", text)
        if m:
            return m.group(1)
    return ""


def explanation(f):
    """What the decompilation says the function does: the comment above it, its SDK line, the comment at the top of its
    file (for the function the file is named after, not a helper in it), or failing those its note for the PC. A file
    whose code is still the machine's draft says so ("machine draft (m2c) ..."), which is no explanation."""
    if not f["path"]:
        return ""
    said, note = comment_above(f)
    main = os.path.splitext(os.path.basename(f["path"]))[0] == f["name"]
    said = said or sdk_comment(f) or (file_comment(f) if main else "")
    if not said and any("machine draft (m2c)" in text for text in source_lines(f["path"])[:max(definition_line(f), 0)]):
        return DRAFT
    if not said and note:
        said = "(note for the PC) " + note[3:].strip()
    return said


def first_sentence(text, limit=200):
    m = re.match(r"(.+?[.!?])(\s|$)", text)
    text = m.group(1) if m else text
    return text if len(text) <= limit else text[:limit - 3] + "..."


def code_of(f):
    """The function's lines as its file has them, N64-only lines included; its end is found from the PC's lines."""
    lines = source_lines(f["path"])
    start = definition_line(f)
    if start < 0:
        return ""
    if start > 0 and lines[start - 1].strip() in ("#ifdef TARGET_PC", "#ifndef TARGET_PC"):
        start -= 1
    depth, seen, stack = 0, False, []  # stack: for each #if, whether its current lines are the N64's only
    for i in range(start, len(lines)):
        text = lines[i].strip()
        if text.startswith("#if"):
            stack.append(text == "#ifndef TARGET_PC")
            continue
        if text.startswith("#else") and stack:
            stack[-1] = not stack[-1] if lines_of_target(lines, i) else stack[-1]
            continue
        if text.startswith("#endif") and stack:
            stack.pop()
            continue
        if any(stack):
            continue
        depth += lines[i].count("{") - lines[i].count("}")
        seen = seen or "{" in lines[i]
        if seen and depth <= 0:
            return "\n".join(lines[start:i + 1])
    return "\n".join(lines[start:])


def lines_of_target(lines, i):
    """Whether the #else at line i belongs to an #ifdef or #ifndef TARGET_PC."""
    depth = 0
    for j in range(i - 1, -1, -1):
        text = lines[j].strip()
        if text.startswith("#endif"):
            depth += 1
        elif text.startswith("#if"):
            if depth == 0:
                return text in ("#ifdef TARGET_PC", "#ifndef TARGET_PC")
            depth -= 1
    return False


def overlay_at(overlays, frame):
    current = None
    for at, overlay in overlays:
        if at <= frame:
            current = overlay
    return current


def describe(f, with_code):
    said = explanation(f)
    stretches = ", ".join("%d-%d" % s if s[0] != s[1] else "%d" % s[0] for s in f["stretches"][:6])
    if len(f["stretches"]) > 6:
        stretches += ", ... (%d stretches)" % len(f["stretches"])
    text = "- `%s` (%s): %s Frames %s; %d calls in %d frames.\n" % (
        f["name"], f["file"] or "no file known", first_sentence(said) if said else "(its file explains nothing yet.)",
        stretches, f["calls"], f["frames"])
    if with_code:
        code = code_of(f)
        if said and len(first_sentence(said)) < len(said):
            text += "\n  " + said + "\n"
        if code:
            text += "\n  ```c\n" + "\n".join("  " + l for l in code.splitlines()) + "\n  ```\n"
    return text


def is_port(f):
    """The port's own code: its files that are built like the game's, and port.h's helpers (port_be16 and the others,
    which addr2line names with the file that includes port.h)."""
    return f["file"].startswith("turnbuckle-dive: ") or f["name"].startswith("port_")


def report(trace, program, last, full, other, overlays, functions, frames, only_there, with_code):
    port = [f for f in functions if is_port(f)]
    functions = [f for f in functions if not is_port(f)]
    out = ["# The game's code at work\n",
           "From `%s`, written by `%s`: frames 0 to %d (%s at %d frames a second). %d of the game's functions ran."
           % (trace, program, last, clock(last), FPS, len(functions))]
    if port:
        out.append(" The port's own functions that ran with them are left out: %d, from its files built like the "
                   "game's (such as src/extra_characters.c) and port.h's helpers (such as port_be16)." % len(port))
    if full:
        out.append(" The trace ran out of room: some functions are missing.")
    if other:
        out.append(" %d calls of game code came from another thread than the game's and are not in it." % other)
    out.append("\n")
    chosen = functions
    if frames:
        a, b = frames
        chosen = [f for f in functions if any(s[0] <= b and s[1] >= a for s in f["stretches"])]
        if only_there:
            chosen = [f for f in chosen if f["first"] >= a and f["last"] <= b]
        out.append("\nOnly the %d functions that ran between frames %d and %d (%s to %s)%s.\n"
                   % (len(chosen), a, b, clock(a), clock(b), ", and at no other time" if only_there else ""))
    unexplained = sum(1 for f in chosen if explanation(f) in ("", DRAFT))
    out.append("\n%d of the %d functions listed have no explanation in their files yet: they say so on their line.\n"
               % (unexplained, len(chosen)))
    out.append("\nThe code in the overlay area: " + "; ".join(
        "from frame %d, %s" % (at, OVERLAYS.get(o, "overlay %d" % o)) for at, o in overlays) + ".\n")
    out.append("\n## When each function first ran\n\nEach moment groups the functions that ran for the first time "
               "within a second of each other. A function's frames are the stretches of frames in which it ran.\n")
    chosen = sorted(chosen, key=lambda f: (f["first"], f["name"]))
    moment, events = [], [e for e in overlays if not frames or frames[0] <= e[0] <= frames[1]]
    for f in chosen + [None]:
        if f is not None and moment and f["first"] - moment[-1]["first"] <= MOMENT:
            moment.append(f)
            continue
        if moment:
            start = moment[0]["first"]
            title = "\n### Frame %d (%s): %d function%s ran for the first time" % (
                start, clock(start), len(moment), "" if len(moment) == 1 else "s")
            while events and events[0][0] <= moment[-1]["first"]:
                at, o = events.pop(0)
                title += "; at frame %d, %s" % (at, OVERLAYS.get(o, "overlay %d" % o))
            out.append(title + "\n\n")
            out.extend(describe(g, with_code) for g in moment)
        moment = [f] if f is not None else []
    return "".join(out)


def main(argv):
    args = argv[1:]
    frames, only_there, with_code, find, out_path, run = None, False, False, None, None, None
    while args and args[0].startswith("--"):
        option = args.pop(0)
        if option == "--frames" and args:
            m = re.fullmatch(r"(\d+)-(\d+)", args.pop(0))
            if not m:
                print("game_trace.py: --frames takes A-B, two frame numbers", file=sys.stderr)
                return 2
            frames = (int(m.group(1)), int(m.group(2)))
        elif option == "--only-there":
            only_there = True
        elif option == "--code":
            with_code = True
        elif option == "--find" and args:
            find = args.pop(0)
        elif option == "--out" and args:
            out_path = args.pop(0)
        elif option == "--run" and args:
            run = args
            args = []
        else:
            print(__doc__.split("\n\n")[1], file=sys.stderr)
            return 2
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if run:
        program = run[0]
        fd, trace = tempfile.mkstemp(prefix="game_trace", suffix=".txt")
        os.close(fd)
        os.remove(trace)
        result = subprocess.run(run, env=dict(os.environ, TD_GAME_TRACE_OUT=trace))
        if not os.path.exists(trace):
            if result.returncode == 77:
                print("game_trace.py: %s found no ROM" % program, file=sys.stderr)
            else:
                print("game_trace.py: %s wrote no trace: build it with the trace preset" % program, file=sys.stderr)
            return 77
        if result.returncode != 0:
            print("game_trace.py: %s ended with %d" % (program, result.returncode), file=sys.stderr)
    elif args:
        trace = args[0]
        program = args[1] if len(args) > 1 else os.path.join(here, "build", "trace", "turnbuckle-dive")
    else:
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    try:
        last, full, other, overlays, functions = read_trace(trace)
        decomp = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(program)), "..", "..", "..", "source"))
        name_functions(functions, program, decomp, here)
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        print("game_trace.py: %s" % e, file=sys.stderr)
        return 2
    finally:
        if run:
            os.remove(trace)
    if find:
        for f in functions:
            if f["name"] == find:
                print("%s: first ran at frame %d, last at frame %d, in %d frames, %d calls (%s)"
                      % (find, f["first"], f["last"], f["frames"], f["calls"], f["file"]))
                return 0
        print("%s: did not run" % find)
        return 1
    shown = os.path.relpath(program)
    shown = program if shown.startswith("..") else shown
    text = report(os.path.basename(trace) if not run else "a run of " + " ".join(run), shown, last, full, other,
                  overlays, functions, frames, only_there, with_code)
    if out_path:
        with open(out_path, "w", encoding="utf-8") as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
