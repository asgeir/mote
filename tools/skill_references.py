#!/usr/bin/env python3
"""Writes the checking-mote skill's reference files from the guide (design 0059, D2).

The skill (.claude/skills/checking-mote/SKILL.md) is read whole when an agent loads it; the
reference files beside it, in references/, only when the skill says they are needed. Each
is a few sections of docs/guide/developing.md, copied as they are, so every fact has one
source: edit the guide, then run this script. As Sonde's own tools/skill_references.py
does for its skill (Sonde's design 0123).

    python3 tools/skill_references.py            # write them
    python3 tools/skill_references.py --check    # write nothing; fail if they are out of
                                                 # date, or SKILL.md leaves out an object
                                                 # or a surface Mote shows to Sonde

Links in a copied section are made relative to the reference file.
"""

import argparse
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SKILL_DIR = ROOT / ".claude/skills/checking-mote"
SKILL = SKILL_DIR / "SKILL.md"
GUIDE = "docs/guide/developing.md"
INTROSPECTION = ROOT / "src/introspection/introspection.cpp"

#: The reference files: (file name, title, when to read it, [headings of the guide]). A
#: heading's section runs to the next heading at its level or above. SKILL.md names each
#: file, which the check compares.
REFERENCES = [
    ("starting.md", "Starting the game, stepping, and the tools for checking",
     "starting the sandbox, the showcase or the roguelike, stepping to the same tick, and "
     "the places, move_body and watch.js, and \"show me\"",
     ["Starting it", "The same shot twice", "Tools for checking",
      "Showing the agent a bug"]),
    ("objects.md", "Mote's objects",
     "what an object gives and its methods: bodies, triggers, effects, figures, sound, "
     "actions and gamepads, saves, places in files, the back layer, backdrops and Lua",
     ["Bodies, triggers and effects", "Figures", "Sound", "Actions and gamepads", "Saves",
      "Places in files", "The back layer and backdrops", "Lua"]),
    ("input-and-screenshots.md", "The pointer, keys and screenshots",
     "clicking, dragging and pressing keys on the surfaces, and the screenshots of the "
     "window, the world and the renderer's passes",
     ["The pointer and keys", "Screenshots, the camera and the look"]),
]

FENCE = re.compile(r"^(```|~~~)")
HEADING = re.compile(r"^(#{1,6}) (.*)$")
LINK = re.compile(r"(\]\()([^)\s]+)(\))")


def section(heading):
    """The guide's section @p heading, from its heading to the next at its level or above,
    outside code blocks. Returns (level, lines)."""
    lines = (ROOT / GUIDE).read_text(encoding="utf-8").split("\n")
    fenced, start, level = False, None, 0
    for n, line in enumerate(lines):
        if FENCE.match(line):
            fenced = not fenced
            continue
        found = None if fenced else HEADING.match(line)
        if not found:
            continue
        depth = len(found.group(1))
        if start is None:
            if found.group(2).strip() == heading:
                start, level = n, depth
        elif depth <= level:
            return level, lines[start:n]
    if start is None:
        sys.exit(f"skill_references.py: {GUIDE} has no section {heading!r}")
    return level, lines[start:]


def link(target):
    """@p target, a link in the guide, as seen from the references folder."""
    if re.match(r"^[a-z][a-z0-9+.-]*:", target):
        return target
    path, _, fragment = target.partition("#")
    resolved = (ROOT / GUIDE).parent.joinpath(path).resolve() if path else ROOT / GUIDE
    relative = os.path.relpath(resolved, SKILL_DIR / "references")
    return relative + ("#" + fragment if fragment else "")


def reference(title, when, headings):
    """The text of one reference file."""
    out = [f"<!-- Written by tools/skill_references.py from {GUIDE}: edit that, then run "
           "it. -->", "", f"# {title}", "", f"Read this for {when}. Sections of {GUIDE}.", ""]
    for heading in headings:
        level, lines = section(heading)
        fenced = False
        for line in lines:
            if FENCE.match(line):
                fenced = not fenced
            elif not fenced:
                found = HEADING.match(line)
                if found:
                    depth = min(6, max(2, len(found.group(1)) - level + 2))
                    line = "#" * depth + " " + found.group(2)
                line = LINK.sub(lambda m: m.group(1) + link(m.group(2)) + m.group(3), line)
            out.append(line)
        while out and not out[-1].strip():
            out.pop()
        out.append("")
    return "\n".join(out)


def shown():
    """The names of the objects and surfaces Mote shows to Sonde."""
    text = INTROSPECTION.read_text(encoding="utf-8")
    objects = re.findall(r'PortObject\s+object\s*\{\s*"mote::\w+",\s*"([\w.]+)"', text)
    surfaces = re.findall(r'addSurface\(\s*(?:Sonde::Surface\s*\{\s*\.name\s*=\s*|pass\()'
                          r'"([\w.]+)"', text)
    return objects, surfaces


def problems():
    """What is out of date, as lines."""
    found = []
    for name, title, when, headings in REFERENCES:
        path = SKILL_DIR / "references" / name
        want = reference(title, when, headings)
        if not path.exists() or path.read_text(encoding="utf-8") != want:
            found.append(f"{path.relative_to(ROOT)} differs from {GUIDE}: run "
                         "python3 tools/skill_references.py")
    skill = SKILL.read_text(encoding="utf-8")
    for name, _, _, _ in REFERENCES:
        if f"references/{name}" not in skill:
            found.append(f"{SKILL.relative_to(ROOT)} doesn't name references/{name}")
    objects, surfaces = shown()
    if not objects or not surfaces:
        found.append(f"no objects or surfaces found in {INTROSPECTION.relative_to(ROOT)}: "
                     "has the way they are made changed?")
    for kind, names in (("object", objects), ("surface", surfaces)):
        for name in names:
            if f"`{name}`" not in skill:
                found.append(f"{SKILL.relative_to(ROOT)} doesn't name the {kind} `{name}`")
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--check", action="store_true",
                        help="write nothing; fail if anything is out of date")
    args = parser.parse_args()
    if not args.check:
        (SKILL_DIR / "references").mkdir(parents=True, exist_ok=True)
        for name, title, when, headings in REFERENCES:
            (SKILL_DIR / "references" / name).write_text(reference(title, when, headings),
                                                         encoding="utf-8")
    found = problems()
    for line in found:
        print(line)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
