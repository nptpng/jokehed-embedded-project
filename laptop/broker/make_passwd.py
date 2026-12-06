"""Make the broker password file (replaces `mosquitto_passwd -c passwd daydial`).

Usage:  python make_passwd.py            (user = daydial)
        python make_passwd.py <user>
You type the password (hidden). Only an Argon2 hash is written to ./passwd.
The password itself is never printed or saved.
"""
import getpass
import sys
from pathlib import Path

from pwdlib import PasswordHash
from pwdlib.hashers.argon2 import Argon2Hasher

user = sys.argv[1] if len(sys.argv) > 1 else "daydial"
pw1 = getpass.getpass(f"New password for '{user}': ")
pw2 = getpass.getpass("Type it again: ")
if not pw1 or pw1 != pw2:
    sys.exit("Passwords are empty or do not match. Nothing written.")

path = Path(__file__).with_name("passwd")
lines = []
if path.exists():
    lines = [l for l in path.read_text(encoding="utf-8").splitlines()
             if l.strip() and not l.startswith(f"{user}:")]
lines.append(f"{user}:{PasswordHash((Argon2Hasher(),)).hash(pw1)}")
path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"OK: user '{user}' saved in {path}. Restart the broker to load it.")
