#!/usr/bin/env python3
"""Prepare a user-scoped PID guard and LaunchAgent. Does not install or start them."""
import argparse
import plistlib
import subprocess
from pathlib import Path

LABEL = "io.github.breakhash.hyperkit-pidguard"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    output = args.output.expanduser().resolve()
    if output.exists():
        parser.error("Choose a new output directory.")
    output.mkdir(parents=True, mode=0o700)
    source = Path(__file__).with_name("hyperkit-pid-guard.c")
    binary = output / "hyperkit-pid-guard"
    subprocess.run(["/usr/bin/clang", "-O2", "-Wall", "-Wextra", "-Werror", str(source), "-o", str(binary)], check=True)
    user_dir = Path.home() / "Library"
    installed = user_dir / "Application Support/RyzenHV Maintenance/hyperkit-pid-guard"
    logfile = user_dir / "Logs/RyzenHV Maintenance/hyperkit-pid-guard.log"
    config = {
        "Label": LABEL,
        "ProgramArguments": [str(installed), str(user_dir / "Containers/com.docker.docker/Data/vms/0/hyperkit.pid")],
        "RunAtLoad": True,
        "KeepAlive": True,
        "StandardOutPath": str(logfile),
        "StandardErrorPath": str(logfile),
    }
    (output / (LABEL + ".plist")).write_bytes(plistlib.dumps(config))
    print(f"Prepared only: {output}")
    print("No LaunchAgent was installed or loaded, and Docker was not restarted.")
    print("Do not publish the generated plist: it contains your home directory.")


if __name__ == "__main__":
    main()
