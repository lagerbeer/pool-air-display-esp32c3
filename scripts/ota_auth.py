# Passes OTA_PASSWORD from include/secrets.h to the uploader, so the password
# lives in one gitignored place instead of platformio.ini.
import os
import re

Import("env")  # noqa: F821

path = os.path.join(env.subst("$PROJECT_INCLUDE_DIR"), "secrets.h")
with open(path, encoding="utf-8") as f:
    match = re.search(r'^\s*#define\s+OTA_PASSWORD\s+"([^"]+)"', f.read(), re.M)

if match:
    env.Append(UPLOADERFLAGS=["--auth=" + match.group(1)])
else:
    print("OTA_PASSWORD is not set in include/secrets.h, so the device will not accept WiFi updates.")
