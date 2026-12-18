"""Generate the Modern Total War preset for English REX or M2EX.

Copy the output into a separate game installation. Move preferences/keys.dat
aside before launch so the game reads the new preset. For Barbarian Invasion,
also move bi/preferences/keys.dat aside. Keep these files to restore any
custom bindings. Select Modern Total War in Control Settings if needed.
"""

import argparse
import re
from pathlib import Path


# The FPS preset already has WASD, Q/E and the game's Shift modifiers.
BINDINGS = {
    "rot_u": "C repeating",
    "rot_d": "V repeating",
    "cam_up": "Z repeating",
    "cam_down": "X repeating",
    "dismiss_advice": "X ALT",
    "toggle_formation_tightness": "O",
    "toggle_fire_at_will": "B",
    "toggle_skirmish": "M",
    "toggle_defend": "H",
    "order_withdraw": "U",
    "toggle_run": "R",
    "toggle_special_ability": "F",
    "show_waypoints": "SPACE repeating",
}


def newline(data):
    return b"\r\n" if b"\r\n" in data else b"\n"


def add_preset(data, rome):
    if re.findall(rb"(?m)^keyset ([^\r\n]+)", data) != [b"default", b"fps"]:
        raise ValueError("Expected the two original English keysets")
    start = data.index(b"keyset fps")
    end = data.index(b";;;;;;;", start)
    modern = data[start:end].replace(b"keyset fps", b"keyset modern", 1)
    bindings = BINDINGS.copy()
    if rome:
        bindings["reveal_advice"] = "Z ALT"
        for action in ("rot_u", "rot_d", "cam_up", "cam_down"):
            bindings[action] = bindings[action].replace("repeating", "ALLOW_SHIFT repeating")
    for action, keys in bindings.items():
        pattern = rb"(?m)^([ \t]*" + action.encode() + rb")[ \t]+[^\r\n]*"
        modern, count = re.subn(pattern, rb"\1\t\t" + keys.encode(), modern)
        if count != 1:
            raise ValueError(f"Expected one FPS shortcut for {action}")
    return data[:end] + modern.rstrip() + newline(data) * 3 + data[end:]


def generate(game):
    rome = (game / "REX.exe").is_file()
    if rome == (game / "M2EX.exe").is_file():
        raise ValueError("Choose a directory with either REX.exe or M2EX.exe")

    shortcuts = [Path("data/text/descr_shortcuts.txt")]
    if rome:
        shortcuts.append(Path("bi/data/text/descr_shortcuts.txt"))
    files = {path: add_preset((game / path).read_bytes(), rome) for path in shortcuts}

    labels = Path("data/text/english/shortcut.txt")
    text = (game / labels).read_bytes()
    if b"{modern}" in text:
        raise ValueError("Modern Total War already exists")
    files[labels] = text + newline(text) + b"{modern}Modern Total War" + newline(text)

    configs = [Path("medieval2.preference.cfg")]
    if rome:
        configs = [Path("preferences/preferences.txt"), Path("bi/preferences/preferences.txt")]
    pattern = rb"(?m)^(KEYSET:)[0-9]+" if rome else rb"(?m)^(keyset = )[0-9]+"
    for config in configs:
        # A game that has never been launched may have no preferences yet.
        if not (game / config).exists():
            continue
        data = (game / config).read_bytes()
        files[config], count = re.subn(pattern, rb"\g<1>2", data)
        if count != 1:
            raise ValueError(f"Expected one keyset preference in {config}")
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="English REX or M2EX installation")
    parser.add_argument("output", type=Path, help="New directory for the changed files")
    args = parser.parse_args()
    try:
        files = generate(args.game)
        args.output.mkdir()
        for path, data in files.items():
            target = args.output / path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    for cache in ("preferences/keys.dat", "bi/preferences/keys.dat"):
        if (args.game / cache).exists():
            print(f"Move {cache} aside in the test copy before launching.")
    print("If needed, select Modern Total War in the game's control settings.")


if __name__ == "__main__":
    main()
