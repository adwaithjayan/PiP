"""Populate the static site's download folder directly from public release assets."""
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess

OUT = Path(__file__).resolve().parents[1] / "flasher" / "out" / "site"
REPO = "https://github.com/adwaithjayan/PiP/releases/download"
FILE = "Pip-S3-Zero.bin"


def main():
    versions = json.loads((OUT / "releases.json").read_text(encoding="utf8"))
    verified = {}
    for item in versions:
        tag = item["tag"]
        if not re.fullmatch(r"v\d+\.\d+(?:\.\d+)?(?:-(?:alpha|beta)\.\d+)?", tag):
            raise ValueError("Invalid tag")
        image = subprocess.check_output([
            "curl", "--proto", "=https", "--proto-redir", "=https", "--location",
            "--fail", "--silent", "--show-error", "--retry", "3", "--max-time", "120",
            f"{REPO}/{tag}/{FILE}",
        ])
        # v2 has no speech model partition payload, so its merged image is smaller.
        size_ok = (0x10040 < len(image) <= 0x300000 if tag.startswith("v2.")
                   else 0x300000 < len(image) <= 0x400000)
        if (not size_ok or image[0] != 0xe9 or image[0x10000] != 0xe9
                or image[12] != 9 or image[0x1000c] != 9
                or sha256(image).hexdigest() != item["sha256"]):
            raise ValueError(f"Release mismatch for {tag}")
        verified[tag] = image
        print("Verified", tag, item["sha256"])
    for tag, image in verified.items():
        folder = OUT / "downloads" / tag
        folder.mkdir(exist_ok=True, parents=True)
        (folder / FILE).write_bytes(image)


if __name__ == "__main__":
    main()
