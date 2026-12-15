#!/usr/bin/env python3
"""
check_shared.py - compares the files Gem Hunter Match and Babaylan Tayles share.

Usage:
    py check_shared.py "D:\\VS\\GemHunterMatchSDL\\SDLTest" "D:\\VS\\BabaylanTaylesSDL\\SDLTest"

    py check_shared.py GEM BABA --all                 also compare every other file name the two projects have in common
    py check_shared.py GEM BABA --diff Runner.cpp     show what differs in one file (Gem Hunter -> Babaylan Tayles)
    py check_shared.py GEM BABA --list my_list.txt    use your own list of file names (one per line, "#" starts a comment)

The two arguments are the folders that hold "include" and "src" (or the folders with the files themselves).
The list of shared files is inside this script (SHARED below), there is no file to keep up to date.
Line endings are ignored (CRLF and LF count as the same); everything else has to match.
Nothing is changed. Exit code: 0 when every shared file is identical, 1 otherwise.
"""
import argparse
import difflib
import sys
from pathlib import Path

# the files the two games share (see RESOURCE_SYSTEM.md, section 12)
SHARED = """
# resource system
AResource.h AResource.cpp
AResourceManager.h AResourceManager.cpp
IResourceListener.h
ResourceLoader.h ResourceLoader.cpp
ResourceGroup.h ResourceGroup.cpp
ThreadGuard.h ThreadGuard.cpp
AssetPath.h AssetPath.cpp
AssetTimer.h
ResourceStats.h ResourceStats.cpp
AppLifecycle.h AppLifecycle.cpp
ResourceDebugPanel.h ResourceDebugPanel.cpp
# managers and resources
TextureResource.h TextureResource.cpp
TextureManager.h TextureManager.cpp
AudioClip.h AudioClip.cpp
AudioManager.h AudioManager.cpp
AudioPlayer.h AudioPlayer.cpp
FontResource.h FontResource.cpp
FontManager.h FontManager.cpp
TextCache.h TextCache.cpp
ShaderResource.h ShaderResource.cpp
ShaderManager.h ShaderManager.cpp
DataAssetResource.h DataAssetResource.cpp
# scenes, startup and rendering
SceneManager.h SceneManager.cpp
AScene.h AScene.cpp
AGame.h AGame.cpp
Runner.h Runner.cpp
SpriteRenderer.h SpriteRenderer.cpp
TextRenderer.h TextRenderer.cpp
MetricsManager.h MetricsManager.cpp
LoadingOverlay.h LoadingOverlay.cpp
# tests (compiled only in a test configuration)
ResourceLoaderTest.cpp AsyncLoadTest.cpp DeviceResetTest.cpp TextCacheTest.cpp
"""


def shared_names(list_path=None):
    text = Path(list_path).read_text(encoding="utf-8", errors="replace") if list_path else SHARED
    names = []
    for line in text.splitlines():
        line = line.split("#", 1)[0]
        names.extend(line.split())
    return names


def find_file(root, name):
    for folder in ("include", "src", ""):
        path = Path(root) / folder / name if folder else Path(root) / name
        if path.is_file():
            return path
    return None


def content(path):
    data = path.read_bytes()
    return data.replace(b"\r\n", b"\n").replace(b"\r", b"\n")


def count_changes(a, b):
    la = a.decode("latin-1").split("\n")
    lb = b.decode("latin-1").split("\n")
    added = removed = 0
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, la, lb, autojunk=False).get_opcodes():
        if tag in ("replace", "delete"):
            removed += i2 - i1
        if tag in ("replace", "insert"):
            added += j2 - j1
    return added, removed


def common_names(gem, baba):
    def names(root):
        found = set()
        for folder in ("include", "src"):
            d = Path(root) / folder
            if d.is_dir():
                found.update(p.name for p in d.iterdir() if p.is_file() and p.suffix.lower() in (".h", ".cpp", ".hpp", ".c"))
        return found
    return sorted(names(gem) & names(baba))


def main():
    parser = argparse.ArgumentParser(description="Compare the files Gem Hunter Match and Babaylan Tayles share.")
    parser.add_argument("gem", help="Gem Hunter Match folder (the one with include and src)")
    parser.add_argument("baba", help="Babaylan Tayles folder (the one with include and src)")
    parser.add_argument("--list", help="a text file with the file names to compare, instead of the list in this script")
    parser.add_argument("--all", action="store_true", help="also compare every other file the two projects have in common")
    parser.add_argument("--diff", metavar="NAME", help="show the differences of one file")
    args = parser.parse_args()

    for label, root in (("Gem Hunter Match", args.gem), ("Babaylan Tayles", args.baba)):
        if not Path(root).is_dir():
            print("%s: the folder does not exist: %s" % (label, root))
            return 2

    if args.diff:
        g, b = find_file(args.gem, args.diff), find_file(args.baba, args.diff)
        if not g or not b:
            print("%s: not found in %s" % (args.diff, "Gem Hunter Match" if not g else "Babaylan Tayles"))
            return 2
        a = content(g).decode("latin-1").split("\n")
        c = content(b).decode("latin-1").split("\n")
        for line in difflib.unified_diff(a, c, "Gem Hunter Match/" + args.diff, "Babaylan Tayles/" + args.diff, lineterm=""):
            print(line)
        return 0

    names = shared_names(args.list)
    seen = set(names)
    extra = [n for n in common_names(args.gem, args.baba) if n not in seen] if args.all else []

    same, different, only_gem, only_baba, neither = [], [], [], [], []
    for name in names:
        g, b = find_file(args.gem, name), find_file(args.baba, name)
        if not g and not b:
            neither.append(name)
        elif not b:
            only_gem.append(name)
        elif not g:
            only_baba.append(name)
        else:
            cg, cb = content(g), content(b)
            if cg == cb:
                same.append(name)
            else:
                different.append((name,) + count_changes(cg, cb))

    print("shared files compared: %d" % len(names))
    print("identical:             %d" % len(same))
    if different:
        print("\nDIFFERENT (%d): lines only in Babaylan Tayles / only in Gem Hunter Match" % len(different))
        for name, added, removed in different:
            print("  %-28s +%d / -%d" % (name, added, removed))
    if only_gem:
        print("\nMISSING in Babaylan Tayles (%d): copy from Gem Hunter Match" % len(only_gem))
        for name in only_gem:
            print("  " + name)
    if only_baba:
        print("\nMISSING in Gem Hunter Match (%d):" % len(only_baba))
        for name in only_baba:
            print("  " + name)
    if neither:
        print("\nin neither project (%d): fine if the file does not exist yet" % len(neither))
        for name in neither:
            print("  " + name)

    if extra:
        print("\n--all: other files with the same name in both projects")
        extra_different = []
        for name in extra:
            g, b = find_file(args.gem, name), find_file(args.baba, name)
            if content(g) != content(b):
                extra_different.append((name,) + count_changes(content(g), content(b)))
        print("identical: %d of %d" % (len(extra) - len(extra_different), len(extra)))
        for name, added, removed in extra_different:
            print("  differs  %-28s +%d / -%d   (a game specific file is expected to differ)" % (name, added, removed))

    print("\nTo see what differs in one file:  py check_shared.py GEM_FOLDER BABAYLAN_FOLDER --diff FILE_NAME")
    return 0 if not (different or only_gem or only_baba) else 1


if __name__ == "__main__":
    sys.exit(main())
