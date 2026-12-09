# Generates a gitignored header so the SSID and password are not -D compiler flags.
# A failed build would otherwise print those flags in the compiler error.

from pathlib import Path

Import("env")

ROOT = Path(env["PROJECT_DIR"])
LOCAL = ROOT / "platformio.local.ini"
HEADER = ROOT / "variants" / "radiomaster_nomad" / "nomad_wifi_local.h"


def unquote(value):
    value = value.strip()
    while len(value) >= 2 and value[0] == value[-1] and value[0] in "'\"":
        value = value[1:-1]
    return value


def c_string(value):
    escaped = value.replace("\\", "\\\\").replace('"', '\\"')
    return '"' + escaped + '"'


def read_credentials():
    ssid = ""
    pwd = ""
    if not LOCAL.exists():
        return ssid, pwd
    for line in LOCAL.read_text().splitlines():
        stripped = line.strip()
        if stripped.startswith(";") or "=" not in stripped:
            continue
        key, value = stripped.split("=", 1)
        key = key.strip()
        value = unquote(value)
        if key in ("ssid", "WIFI_SSID") or key.endswith("WIFI_SSID"):
            ssid = value
        elif key in ("pwd", "WIFI_PWD") or key.endswith("WIFI_PWD"):
            pwd = value
    return ssid, pwd


ssid, pwd = read_credentials()
HEADER.write_text(
    "#pragma once\n"
    "// Generated from platformio.local.ini. Do not commit.\n"
    "#define WIFI_SSID %s\n"
    "#define WIFI_PWD %s\n" % (c_string(ssid), c_string(pwd))
)
print("Nomad Wi-Fi header: ssid_len=%d pwd_len=%d" % (len(ssid), len(pwd)))

# This Nomad's LR1121 reports use-case 0xF3. The id is the low nibble, 0x03.
# RadioLib compares the whole byte and then never finishes radio init.
find_chip = ROOT / ".pio" / "libdeps" / env["PIOENV"] / "RadioLib" / "src" / "modules" / "LR11x0" / "LR11x0.cpp"
needle = "if((versionInfo.device == ver) || (versionInfo.device == RADIOLIB_LR11X0_DEVICE_BOOT)) {\n      this->versionDevice = versionInfo.device;"
replacement = "if(((versionInfo.device & 0x0F) == ver) || (versionInfo.device == RADIOLIB_LR11X0_DEVICE_BOOT)) {\n      this->versionDevice = ((versionInfo.device & 0x0F) == ver) ? ver : versionInfo.device;"
if find_chip.exists():
    source = find_chip.read_text()
    if needle in source:
        find_chip.write_text(source.replace(needle, replacement, 1))
        print("Nomad: patched LR1121 version check")
    elif "versionInfo.device & 0x0F" in source:
        print("Nomad: LR1121 version check already patched")
    else:
        print("Nomad: LR1121 version check not found, radio init may fail")
