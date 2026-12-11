#!/usr/bin/env bash
# Build the legacy plib (libmchp_peripheral_32MX360F256L.a) from MPIDE 0150
# sources with the local XC32, because the prebuilt .a shipped in pic32libs/
# was compiled with an old GCC and overflows relocations under XC32 v6 (gcc13).
#
# Output: build/plib/libmchp_peripheral_32MX360F256L.a  (override PLIB_LIB in make)
set -euo pipefail

DEVICE="32MX360F256L"
XC32_BIN="${XC32_DIR:-/opt/microchip/xc32/v6.00}/bin"
DFP_PACK="${DFP_DIR:-/opt/packs}/pack"
TGZ_URL="${MPIDE_TGZ_URL:-https://chipkit.s3.amazonaws.com/0150release/mpide-0150-linux64-20150820.tgz}"
OUT="build/plib/libmchp_peripheral_${DEVICE}.a"

# Le tgz MPIDE peut venir du cache actions/cache (/tmp/mpide-0150.tgz)
if [ ! -s /tmp/mpide-0150.tgz ]; then
  curl -fL --retry 2 -o /tmp/mpide-0150.tgz "$TGZ_URL"
fi
rm -rf /tmp/mpide && mkdir -p /tmp/mpide
tar -xzf /tmp/mpide-0150.tgz -C /tmp/mpide

# Sources plib dans le tgz MPIDE (arborescence pic32-tools/pic32mx ou pic32-libs)
PLIBSRC=""
for d in $(find /tmp/mpide -type d -name peripheral); do
  if [ -n "$(find "$d" -name '*.c' | head -1)" ]; then PLIBSRC="$d"; break; fi
done
if [ -z "$PLIBSRC" ]; then
  echo "DEBUG: arborescence pic32-tools:"; find /tmp/mpide -type d -path "*pic32-tools*" | head -20
  echo "plib sources (.c) not found in MPIDE tgz"; exit 1
fi
echo "PLIBSRC=$PLIBSRC"; find "$PLIBSRC" -name "*.c" | head -5
PLIBINC=$(find /tmp/mpide -type d -path "*pic32mx/include" | head -1)

mkdir -p build/plib/obj
CFLAGS="-G0 -g -O1 -fgnu89-inline -mno-float -fno-pic -mno-abicalls -mprocessor=$DEVICE -mdfp=$DFP_PACK -Ipic32libs -Ipic32libs/peripheral -Ipic32libs/proc -I$PLIBINC -I$PLIBSRC"

for c in $(find "$PLIBSRC" -name "*.c" | sort); do
  o="build/plib/obj/$(basename "$c" .c)_$(echo "$c" | md5sum | cut -c1-6).o"
  "$XC32_BIN/xc32-gcc" $CFLAGS -c -o "$o" "$c"
done

"$XC32_BIN/xc32-ar" rcs "$OUT" build/plib/obj/*.o
ls -la "$OUT"
