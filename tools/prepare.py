"""Assemble the S3 firmware from the PiP sources and a pinned XiaoZhi backend."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
REVISION = "1f3852b144e4537258d9976eb180309523482bf1"
URL = "https://github.com/KhanhDev54/xiaozhi-s3zero-oled-vn.git"
BACKEND = ROOT / ".build" / "xiaozhi"


def run(*args, cwd=BACKEND, **kwargs):
    return subprocess.run(args, cwd=cwd, check=True, **kwargs)


def prepare(source):
    BACKEND.mkdir(exist_ok=True, parents=True)
    if not (BACKEND / ".git").exists():
        run("git", "init", "-q")
    if subprocess.run(["git", "cat-file", "-e", REVISION], cwd=BACKEND,
                      stderr=subprocess.DEVNULL).returncode:
        run("git", "fetch", "--depth=1", source or URL, REVISION)
    # Only refresh the pinned checkout inside the ignored build directory.
    run("git", "checkout", "-q", "--detach", REVISION)
    changes = ROOT / "tools" / "framework.patch"
    paths = [line[6:] for line in changes.read_text(encoding="utf8").splitlines()
             if line.startswith("+++ b/")]
    run("git", "restore", "--source", REVISION, "--", *paths)
    run("git", "apply", "--unidiff-zero", str(changes))
    target = BACKEND / "main" / "boards" / "pip-zero"
    if target.is_dir():
        for old in target.rglob("*"):
            if old.is_file() and not (ROOT/"firmware"/old.relative_to(target)).exists():
                old.unlink()
    shutil.copytree(ROOT/"firmware", target, dirs_exist_ok=True)
    shutil.copyfile(ROOT/"tools"/"dependencies.lock", BACKEND/"dependencies.lock")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", help="Local mirror containing the pinned Git commit")
    ap.add_argument("--prepare-only", action="store_true")
    opts = ap.parse_args()
    prepare(opts.source)
    if not opts.prepare_only:
        if not os.environ.get("IDF_PATH"):
            sys.exit("Export ESP-IDF 6.1 for esp32s3 first.")
        run(sys.executable, "scripts/build.py", "pip-zero", "--name", "pip-zero-096",
            "--language", "en-US", "--wake-word", "hiesp")
        print(BACKEND / "build" / "merged-binary.bin")
