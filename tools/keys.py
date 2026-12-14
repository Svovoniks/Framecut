"""Manage only Framecut's optional three rules on the existing keyd setup."""
from pathlib import Path
import os
import re
import sys
import tempfile

path = Path.home() / ".config/keyd/app.conf"
backup = Path.home() / ".local/lib/framecut/keyd-before.conf"
previous = ["alt+shift.4 = M-S-f12", "alt+shift.3 = S-print"]
legacy = ["alt+shift.4 = M-S-f10", "alt+shift.3 = M-S-f9", "alt+shift.5 = M-S-f11"]
# Explicit pass-through overrides the system-level Alt+Shift+4 fallback and
# application-specific Alt+digit mappings without tying two KDE shortcuts together.
native = [f"alt+shift.{i} = A-S-{i}" for i in (4, 3, 5)]


def read_config():
    if path.is_symlink() or not path.is_file():
        sys.exit("Expected a regular keyd app.conf")
    return path.read_text().splitlines(keepends=True)


def save(lines):
    original = path.stat()
    with tempfile.TemporaryDirectory(dir=path.parent) as work:
        staged = Path(work) / path.name
        staged.write_text("".join(lines))
        if staged.stat().st_gid != original.st_gid:
            os.chown(staged, -1, original.st_gid)
        staged.chmod(original.st_mode & 0o777)
        os.replace(staged, path)
    print("Switch windows to refresh the keyd application mapper.")


def enable():
    if backup.exists():
        sys.exit("Backup exists. Restore the old shortcuts before switching again.")
    lines = read_config()
    if ([s.strip() for s in lines[:3]] != ["[*]", *previous] or
            any(re.match(r"\s*alt\+shift\.[345]\s*=", line, re.I) for line in lines[3:])):
        sys.exit("Shortcut layout changed. No keyd rules were edited.")
    with backup.open("x") as f:
        f.writelines(lines)
    lines[1:3] = [s + "\n" for s in native]
    save(lines)


def managed_rules(lines):
    for rules in (native, legacy):
        if [s.strip() for s in lines[:4]] == ["[*]", *rules]:
            return rules
    return None


def migrate(use_native):
    """Update an unmodified managed block, leaving all personal mappings alone."""
    if not backup.is_file() or path.is_symlink() or not path.is_file():
        return
    lines = read_config()
    current = managed_rules(lines)
    if current is None:
        print("Custom keyd rules left in place. Check for remapped capture shortcuts.", file=sys.stderr)
        return
    target = native if use_native else legacy
    if current != target:
        lines[1:4] = [s + "\n" for s in target]
        save(lines)


def restore():
    if not backup.is_file():
        sys.exit("No managed shortcut backup.")
    lines = read_config()
    if managed_rules(lines) is None:
        sys.exit(f"Shortcut layout changed. Merge the three rules manually using {backup}")
    lines[1:4] = backup.read_text().splitlines(keepends=True)[1:3]
    save(lines)
    backup.unlink()


if __name__ == "__main__":
    if sys.argv[1:] == ["enable"]:
        enable()
    elif sys.argv[1:] == ["restore"]:
        restore()
    else:
        sys.exit("Use ./setup keys or ./setup restore-keys")
