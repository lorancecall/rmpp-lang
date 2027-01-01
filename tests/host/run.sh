#!/bin/sh
# Input tests on a Linux PC, no tablet: builds src/*.cpp for this machine with the SDK's Qt headers and the Qt of
# pyside6-essentials, and types into Qt's own TextEdit and TextInput (xochitl's note editor is not covered).
# Needs g++, uv and the SDK of build.sh. HOST_QT = folder with lib/libQt6Core.so.6 (default: through uv).
set -e
cd "$(dirname "$0")/../.."
SDK=${SDK:-../sdk}
Q=$SDK/qt/usr/include/qt6
HOST_QT=${HOST_QT:-$(uv run --no-project --with pyside6-essentials==6.10.1 python -c 'import PySide6; print(PySide6.__path__[0] + "/Qt")')}
B=$PWD/build/host-test
rm -rf "$B"
mkdir -p "$B/root/.config/rmpp-lang" "$B/root/.local/share/rmpp-lang"
cp -r languages "$B/root/.local/share/rmpp-lang/"
# The sources name the tablet's /home/root; the copies built here use a folder under build/.
for f in lang.cpp hangul.cpp hanja.cpp; do sed "s|/home/root|$B/root|g" "src/$f" > "$B/$f"; done
cp src/lang.h tests/host/input_test.cpp "$B/"
${HOST_CXX:-g++} -std=c++17 -O1 -fPIC -DQT_NO_VERSION_TAGGING -DQT_NO_DEBUG \
  -DTEST_CONF="\"$B/root/.config/rmpp-lang/lang.conf\"" \
  -I"$Q" -I"$Q/QtCore" -I"$Q/QtGui" -I"$Q/QtQml" -I"$Q/QtQuick" \
  "$B/input_test.cpp" "$B/lang.cpp" "$B/hangul.cpp" "$B/hanja.cpp" -o "$B/input_test" \
  -L"$HOST_QT/lib" -l:libQt6Core.so.6 -l:libQt6Gui.so.6 -l:libQt6Qml.so.6 -l:libQt6Quick.so.6 -ldl \
  -Wl,--allow-shlib-undefined -Wl,-rpath,"$HOST_QT/lib"
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QML2_IMPORT_PATH="$HOST_QT/qml" QT_PLUGIN_PATH="$HOST_QT/plugins" \
  "$B/input_test" 2> "$B/log.txt" || { echo "failed (log: $B/log.txt)"; exit 1; }
