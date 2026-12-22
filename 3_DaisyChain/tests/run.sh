#!/bin/sh
# Real slave firmware + real UNO sketch on a simulated I2C bus (no hardware).
# Linux with gcc/g++. "./run.sh show" also prints the Serial Monitor output.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC="$HERE/../1_WeAct_Slave_v2/User"
INO="$HERE/../2_Arduino_UNO_Master/DaisyChainMaster"
cmp "$SRC/imp_protocol.h" "$INO/imp_protocol.h"
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
cp "$SRC"/*.c "$SRC"/*.h "$TMP"/
sed -i 's/__attribute__((interrupt("WCH-Interrupt-fast")))//' "$TMP"/*.c
gcc -shared -fPIC -DDOUT_TONE_HZ=0 -Wall -Wextra -Wno-unused-parameter -I"$HERE/mock" -I"$TMP" -o "$TMP/slave.so" \
    "$HERE/slave_shim.c" "$TMP/i2c_slave.c" "$TMP/regmap.c" "$TMP/enumeration.c" "$TMP/mod_digital_out.c"
cp "$INO/DaisyChainMaster.ino" "$TMP/ino.cpp"
g++ -w -I"$HERE/mock" -I"$INO" -I"$TMP" -o "$TMP/t" "$HERE/bus_test.cpp" "$INO/IMPBus.cpp" "$INO/IMPModule.cpp" -ldl
"$TMP/t" "$TMP/slave.so" $1
