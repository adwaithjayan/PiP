"""Regression checks for the PiP 2 image and linked application.

These are build checks, not a substitute for measuring actual traffic.
Run after exporting the ESP-IDF environment and building .build/s3.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".build" / "s3"
BIN = BUILD / "merged-binary.bin"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def verify():
    image = BIN.read_bytes()
    app = (BUILD / "pip.bin").read_bytes()
    version = json.loads((ROOT / "flasher/package.json").read_text())["version"]
    require(0x10040 < len(image) <= 0x300000, "Unexpected flash layout")
    require(image[0x10000:] == app, "App and merged image disagree")
    for start in (0, 0x10000):
        require(image[start] == 0xE9 and image[start + 12:start + 14] == b'\x09\0',
                "Expected ESP32-S3 bootloader and application")
    require(image[0x9000:0xD000] == b'\xff' * 0x4000, "Unexpected data in NVS")
    require(sha256(image[0x8000:0x9000]).hexdigest() ==
            "dcdfa3a02c774a4691fd605ffeef2041da0e265f11126439b20d9486b881f1fd",
            "Partition layout changed. Review Studio upgrade compatibility.")
    for marker in [version.encode() + b'\0', b'pip-s3-zero', b'pool.ntp.org',
                   b'https://api.open-meteo.com/v1/', b'PIP V2.0 ALPHA 5', b'gestures3', b'rhythms4', b'autoTouch', b'petLife5', b'soundPlay5', b'voiceTeach']:
        require(marker in app, f"Expected application marker {marker!r}")
    settings = (BUILD / 'config/sdkconfig.h').read_text()
    for setting in ['MBEDTLS_HAVE_TIME_DATE', 'MBEDTLS_CERTIFICATE_BUNDLE',
                    'SPIRAM_MODE_QUAD', 'ESPTOOLPY_FLASHSIZE_4MB']:
        require(f'#define CONFIG_{setting} 1' in settings, f"Missing config {setting}")
    symbols = subprocess.check_output(['xtensa-esp32s3-elf-nm', '-C', str(BUILD / 'pip.elf')])
    for name in [b'i2s_channel_write', b'i2s_channel_read', b'esp_netif_sntp_init', b'esp_http_client_open']:
        require(name in symbols, f"Missing {name!r}")
    data = (symbols + app).lower()
    for name in [b'xiaozhi', b'wakeword', b'esp_sr_', b'esp_mqtt',
                 b'mcpserver', b'websocket', b'wss://', b'esp_afe_sr', b'esp_mn_iface']:
        require(name not in data, f"Unexpected service or audio input {name!r}")
    print(f'PASS ESP32-S3 {version}, {len(image)} bytes, verified layout, features and TLS settings')
    print('PASS physical mic input linked, no known cloud assistant or wake-word framework symbols')
    print(sha256(image).hexdigest(), BIN.name)


if __name__ == '__main__':
    verify()
