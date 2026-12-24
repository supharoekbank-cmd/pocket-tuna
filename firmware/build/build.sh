#!/bin/bash
# Build Pocket Tuna firmware. Run from an empty work dir: bash build.sh /path/to/pocket-tuna/firmware
# Needs: github.com access. Installs arduino-cli 1.2.2, esp32 core 3.2.0 (only the Xtensa toolchain), Waveshare libs, ArduinoJson 7.2.1, XPowersLib.
set -e
FW=${1:?firmware dir}; W=$PWD
[ -x arduino-cli ] || { curl -sSL -o acli.tgz https://github.com/arduino/arduino-cli/releases/download/v1.2.2/arduino-cli_1.2.2_Linux_64bit.tar.gz; tar xzf acli.tgz arduino-cli; }
export ARDUINO_DIRECTORIES_DATA=$W/ad ARDUINO_DIRECTORIES_USER=$W/au ARDUINO_DIRECTORIES_DOWNLOADS=$W/adl
if [ ! -d ad/packages/esp32/hardware/esp32/3.2.0 ]; then
  curl -sSL -o idx.json https://github.com/espressif/arduino-esp32/releases/download/3.2.0/package_esp32_index.json
  python3 - <<'PY'
import json
d=json.load(open('idx.json'));p=d['packages'][0]
pl=[x for x in p['platforms'] if x['version']=='3.2.0'][0]
keep={'esp32-arduino-libs','esp-x32','esptool_py'}
pl['toolsDependencies']=[t for t in pl['toolsDependencies'] if t['name'] in keep]
p['platforms']=[pl];v={(t['name'],t['version']) for t in pl['toolsDependencies']}
p['tools']=[t for t in p['tools'] if (t['name'],t['version']) in v]
json.dump(d,open('idx_local.json','w'))
PY
  ./arduino-cli config init --overwrite >/dev/null; [ -n "$HTTPS_PROXY" ] && ./arduino-cli config set network.proxy "$HTTPS_PROXY"
  ./arduino-cli config set board_manager.additional_urls file://$W/idx_local.json
  mkdir -p ad && echo '{"packages":[]}' > ad/package_index.json
  ./arduino-cli core update-index || true; ./arduino-cli core install esp32:esp32@3.2.0
fi
[ -d ws ] || git clone -q --depth 1 https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.8 ws
mkdir -p extlib
[ -d extlib/ArduinoJson ] || git clone -q --depth 1 -b v7.2.1 https://github.com/bblanchon/ArduinoJson extlib/ArduinoJson
[ -d extlib/XPowersLib ] || cp -r ws/examples/arduino/libraries/XPowersLib extlib/
mkdir -p fakectags; printf '#!/bin/sh\nexit 0\n' > fakectags/ctags; chmod +x fakectags/ctags
rm -rf pocket_tuna_fw; mkdir pocket_tuna_fw; cp $FW/*.ino $FW/*.h $FW/*.c $FW/partitions.csv pocket_tuna_fw/ 2>/dev/null || true
./arduino-cli compile -b "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB,FlashMode=qio" \
  --build-property "runtime.tools.ctags.path=$W/fakectags" --build-property "upload.maximum_size=8257536" \
  --libraries ws/examples/arduino-v2/libraries --libraries extlib --output-dir outfw pocket_tuna_fw
