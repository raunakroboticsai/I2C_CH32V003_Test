#!/bin/sh
# Runs the slave's I2C state machine and register logic on a PC (no hardware).
# Uses stub WCH headers (ch32v00x.h here) and strips the WCH interrupt attribute.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC="$HERE/../../1_WeAct_CH32V003_Slave/User"
TMP=$(mktemp -d)
cp "$SRC"/*.c "$SRC"/*.h "$TMP"/
sed -i 's/__attribute__((interrupt("WCH-Interrupt-fast")))//' "$TMP"/*.c
gcc -DDOUT_TONE_HZ=0 -Wall -Wextra -Wno-unused-parameter -I"$HERE" -I"$TMP" -o "$TMP/t" \
    "$HERE/test.c" "$TMP/i2c_slave.c" "$TMP/regmap.c" "$TMP/mod_digital_out.c"
"$TMP/t"
