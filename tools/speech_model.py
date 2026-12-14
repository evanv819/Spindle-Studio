"""Include the exact matching ESP-SR data in a normal PlatformIO upload."""
Import("env")
from pathlib import Path
import hashlib

libs = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32-libs"))
model = libs / "esp32s3" / "esp_sr" / "srmodels.bin"
if hashlib.sha256(model.read_bytes()).hexdigest() != "2bb881de0511ad2cce5b19d10997351075b73f9f5527d6db5a98bb44f1258497":
    raise RuntimeError("Unexpected ESP-SR model. Reinstall the platform pinned in platformio.ini.")
env.BoardConfig().update("upload.arduino.flash_extra_images", [["0x990000", str(model)]])
from runpy import run_path
run_path(str(Path(env.subst("$PROJECT_DIR")) / "tools" / "page.py"))
