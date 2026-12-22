#!/usr/bin/env python3
"""Writes the Mac zip's recomplauncher.json from the one at the repository's root.

    launcher_manifest.py <recomplauncher.json> <output>

The Windows zip and the Linux AppImage ship the root file as it is; this only
reads it, so its settings and texts stay the same on a Mac. What differs is what
RecompLauncher's guide asks of a new build (docs/DEVELOPERS.md in
elripalda/RecompLauncher, read 22 December 2026):

- the app is one more program that setup and Play can start;
- the player's disc is a named input (the `game` field is deprecated);
- what the game writes is in the launcher's {data} (port/host/d012_portable.cpp,
  folder()). `saves` keeps its order: a save copy made on one system is put back
  on another by its place in that list.

There is no prepare.done: the game reads the player's disc at every start, and
without `done` the launcher asks for one that has moved.

MIT licence; see README.md at the repository root.
"""
import json
import sys

APP = "Dissidia012.app"


def moved(value):
    """Every path under the install folder's data/, under {data} instead."""
    if isinstance(value, dict):
        return {key: moved(item) for key, item in value.items()}
    if isinstance(value, list):
        return [moved(item) for item in value]
    if isinstance(value, str):
        return value.replace("{install}/data/", "{data}/data/")
    return value


def main() -> int:
    source, output = sys.argv[1:]
    with open(source, encoding="utf-8") as file:
        shared = json.load(file)
    result = {}
    for key, value in moved(shared).items():
        if key != "game":
            result[key] = value
            continue
        if value["kind"] != "iso":
            raise SystemExit(f"{source}: game.kind is not iso")
        result["inputs"] = [{
            "id": "game",
            "label": value["label"],
            "formats": [{"type": "file", "extensions": ["iso"]}],
            "check": value["check"],
        }]
        result["system"] = {"macos": {"version": "13", "minimum": {
            "os": "macOS 13 or newer, with Apple's free Command Line Tools",
            "cpu": "Apple Silicon (M1 or newer)",
        }}}
    for step in ("start", "prepare"):
        result[step]["program"].append(APP)
    prepare = result["prepare"]
    prepare["args"] = ["{input:game}" if arg == "{game}" else arg for arg in prepare["args"]]
    text = json.dumps(result, indent=2, ensure_ascii=False) + "\n"
    if "inputs" not in result or "{game}" in text or "{install}" in text:
        raise SystemExit(f"{source}: something in it has no Mac form here yet")
    with open(output, "w", encoding="utf-8", newline="\n") as file:
        file.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
