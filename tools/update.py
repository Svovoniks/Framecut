"""Install a tested pair of Framecut binaries without rewriting a mapped KWin library."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import keys

qdbus = os.environ.get("FRAMECUT_QDBUS", "qdbus6")
root = Path.home() / ".local/lib/framecut"
versions = root / "versions"
helper = root / "framecut"
plugin = root / "plugins/kwin/effects/plugins/framecut.so"
previous = root / "rollback"
files = ("framecut", "framecut.so")
shortcut_ids = {"FramecutFullScreen", "FramecutRegion", "FramecutControls"}
marker = (root / "installed").open()
fcntl.flock(marker, fcntl.LOCK_EX | fcntl.LOCK_NB)


def call(method, *args):
    return subprocess.check_output(
        [qdbus, "org.kde.KWin", "/Effects", "org.kde.kwin.Effects." + method, *args],
        text=True, timeout=5).strip()


def version():
    return call("debug", "framecut", "version")


def registered_actions():
    return set(subprocess.check_output(
        [qdbus, "org.kde.kglobalaccel", "/component/framecut",
         "org.kde.kglobalaccel.Component.shortcutNames"], text=True, timeout=5).splitlines())


def verify_shortcuts(label):
    # Older releases handle the number row and its aliases in the input filter.
    native = label not in ("", "2.0", "2.1")
    if native and not shortcut_ids.issubset(registered_actions()):
        raise RuntimeError("KDE did not register all three Framecut actions.")
    keys.migrate(native)


def idle():
    if call("isEffectLoaded", "framecut") != "true":
        sys.exit("Framecut must be loaded to update it in this session.")
    if "framecut" in call("activeEffects").splitlines() or call("debug", "framecut", "busy") == "true":
        sys.exit("Framecut is active. Finish the capture or dismiss the preview first.")


def identity(pair):
    return hashlib.sha256(b"".join(hashlib.sha256(data).digest() for data in pair)).hexdigest()


def read_pair(directory):
    return tuple((directory / name).read_bytes() for name in files)


def snapshot(pair, label):
    path = versions / identity(pair)
    if not path.exists():
        # Write complete files on the same filesystem before publishing this revision.
        with tempfile.TemporaryDirectory(dir=root) as work:
            for file, data in zip(files, pair):
                item = Path(work) / file
                item.write_bytes(data)
                item.chmod(0o755)
            (Path(work) / "version").write_text(label)
            os.replace(work, path)
    if read_pair(path) != pair or (path / "version").read_text() != label:
        sys.exit("Saved revision does not match the binaries and loaded version. No update made.")
    return path


def activate(target, fallback):
    # The helper's exact path is registered with KDE. Only the plugin is a
    # symlink. A distinct canonical path avoids Qt reusing an old loaded image.
    with tempfile.TemporaryDirectory(dir=root) as work:
        staging = Path(work)
        executable = staging / "framecut"
        executable.write_bytes((target / "framecut").read_bytes())
        executable.chmod(0o755)
        link = staging / "framecut.so"
        link.symlink_to(os.path.relpath(target / "framecut.so", plugin.parent))
        stamp = staging / "rollback"
        stamp.write_text(fallback.name + "\n")
        if call("isEffectLoaded", "framecut") == "true":
            call("unloadEffect", "framecut")
            if call("isEffectLoaded", "framecut") != "false":
                raise RuntimeError("KWin did not release Framecut.")
        os.replace(executable, helper)
        os.replace(link, plugin)
        if call("loadEffect", "framecut") != "true":
            raise RuntimeError("KWin rejected Framecut.")
        label = (target / "version").read_text()
        if version() != label:
            raise RuntimeError("KWin loaded an unexpected version.")
        if identity((helper.read_bytes(), plugin.read_bytes())) != target.name:
            raise RuntimeError("The installed pair failed verification.")
        verify_shortcuts(label)
        os.replace(stamp, previous)


def clean():
    # Unloading leaves the user's choices dormant for subsequent upgrades.
    # Only an explicit uninstall removes our own entries from KDE.
    components = subprocess.check_output([qdbus, "org.kde.kglobalaccel"],
                                         text=True, timeout=5).splitlines()
    if "/component/framecut" in components:
        for action in shortcut_ids & registered_actions():
            removed = subprocess.check_output(
                [qdbus, "org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel.unregister",
                 "framecut", action], text=True, timeout=5).strip()
            if removed != "true":
                sys.exit("Could not remove shortcut " + action)
    previous.unlink(missing_ok=True)
    if versions.is_dir() and not versions.is_symlink():
        for path in versions.iterdir():
            if path.is_symlink() or not path.is_dir() or not re.fullmatch("[a-f0-9]{64}", path.name):
                continue
            for file in (*files, "version"):
                (path / file).unlink(missing_ok=True)
            if not any(path.iterdir()):
                path.rmdir()
        if not any(versions.iterdir()):
            versions.rmdir()


def update(action):
    idle()
    versions.mkdir(exist_ok=True, mode=0o700)
    current = snapshot((helper.read_bytes(), plugin.read_bytes()), version())
    if action == "update":
        label = json.loads(Path("src/framecut.json").read_text())["KPlugin"]["Version"]
        target = snapshot((Path("build/framecut").read_bytes(),
                           Path("build/kwin/effects/plugins/framecut.so").read_bytes()), label)
    else:
        if not previous.is_file() or not re.fullmatch("[a-f0-9]{64}", previous.read_text().strip()):
            sys.exit("No previous managed release to restore.")
        target = versions / previous.read_text().strip()
        if identity(read_pair(target)) != target.name:
            sys.exit("The rollback files failed verification. Current installation preserved.")
    if current == target:
        verify_shortcuts(version())
        print("The requested Framecut release is already loaded.")
        return
    idle()
    try:
        activate(target, current)
    except BaseException:
        activate(current, target)
        print("The update failed. Restored the working release.", file=sys.stderr)
        raise
    print(f"Loaded Framecut {version() or 'original'}  {target.name[:12]}  ·  previous {current.name[:12]}")


if __name__ == "__main__":
    if sys.argv[1:] == ["clean"]:
        clean()
    elif sys.argv[1:] in (["update"], ["rollback"]):
        update(sys.argv[1])
    else:
        sys.exit("Use ./setup update or ./setup rollback")
