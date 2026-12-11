#!/usr/bin/env bash
# Fallback CI : build XC32 v4.45 from Microchip's GPL source archive into
# /opt/microchip/xc32/v4.45 (used when the official installer download is
# blocked, HTTP 403 from ww1.microchip.com).
#
# Source zip URL can be overridden with the XC32_SRC_URL repository variable
# (self-hosted mirror of xc32-v4.45-src.zip).
set -euo pipefail

VERSION="4.45"
PREFIX="/opt/microchip/xc32/v${VERSION}"
DEFAULT_SRC_URL="https://ww1.microchip.com/downloads/aemDocuments/documents/DEV/ProductDocuments/SoftwareTools/xc32-v${VERSION}-src.zip"
SRC_URL="${XC32_SRC_URL:-$DEFAULT_SRC_URL}"
UA="Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0 Safari/537.36"
REFERER="https://www.microchip.com/en-us/tools-resources/develop/mplab-x-ide"

if [ -x "$PREFIX/bin/xc32-gcc" ]; then
  echo "XC32 v${VERSION} already present at $PREFIX"
  exit 0
fi

sudo apt-get update -qq
sudo apt-get install -y -qq unzip bzip2 flex bison texinfo \
  libgmp-dev libmpfr-dev libmpc-dev zlib1g-dev libreadline-dev

cd /tmp
# /tmp/xc32-src.zip peut venir du cache actions/cache : ne retélécharger que s'il manque
if [ ! -s /tmp/xc32-src.zip ]; then
  curl -fL --retry 2 -A "$UA" -e "$REFERER" -o /tmp/xc32-src.zip "$SRC_URL"
fi
rm -rf /tmp/xc32src && mkdir -p /tmp/xc32src
unzip -q /tmp/xc32-src.zip -d /tmp/xc32src
cd /tmp/xc32src
# selon le zip, les tarballs sont à la racine ou dans un unique sous-dossier
if [ ! -f pic32m-gcc-binutils.tar.bz2 ] && [ -n "$(ls -d */ 2>/dev/null)" ]; then cd */; fi
for f in *.tar.bz2; do tar -xjf "$f"; done
[ -d pic32m-source ] || { echo "ERROR: pic32m-source introuvable"; ls -la; exit 1; }

sudo mkdir -p "$PREFIX"
cd pic32m-source
# --- Stub du license manager propriétaire (host-lm.h / mchp-license-manager.o
# absents du zip GPL) : on exclut l'objet et on fournit les symboles de mchp.c.
MCHP_DIR="$PWD/gcc/gcc/config/pic32m"
# host-lm.h (license manager propriétaire) n'existe pas dans le zip GPL :
# on fournit un header vide là où il est inclus.
touch "$MCHP_DIR/host-lm.h" "$PWD/gcc/gcc/host-lm.h"
sed -i 's/mchp-license-manager\.o//g' "$MCHP_DIR/t-mchp" "$PWD/gcc/gcc/config.gcc"
# Symboles du license manager / smart-io proprietary (absents du zip GPL) :
# stubs no-op ajout\u00e9s \u00e0 mchp.c (compil\u00e9 dans libbackend.a, li\u00e9 dans cc1/lto1).
cat >> "$MCHP_DIR/mchp.c" <<'EOF'

/* GPL source build: stubs for proprietary license-manager / smart-io symbols. */
const smartio_suffix *get_suffix_info (void) { return 0; }
extern const uint32_t valid_suffixes = 0;
void mchp_subtarget_override_options_license (void) { }
void mchp_override_options_after_change (void) { }
int pic32_licensed_xccov_p (void) { return 0; }
EOF
# --- binutils cible d'abord : gcc a besoin de pic32mx-as / pic32mx-ld pour
# compiler et linker les programmes cibles (configure de libgcc, etc.).
mkdir -p build-binutils && cd build-binutils
../binutils/configure --target=pic32mx --build=x86_64-linux-gnu --host=x86_64-linux-gnu \
  --program-prefix=pic32m- --prefix="$PREFIX" \
  --disable-nls --disable-werror --disable-gdb --disable-sim --disable-gprof \
  --with-system-readline \
  CFLAGS='-O2 -std=gnu89 -fcommon -D_BUILD_MCHP_ -D_BUILD_C32_ -DTARGET_IS_PIC32MX -DTARGET_MCHP_PIC32MX -Wno-error=implicit-function-declaration -Wno-error=implicit-int -Wno-error=int-conversion -Wno-error=return-mismatch -Wno-error=incompatible-pointer-types' \
  CXXFLAGS='-O2 -fcommon -D_BUILD_MCHP_ -D_BUILD_C32_ -DTARGET_IS_PIC32MX -DTARGET_MCHP_PIC32MX -Wno-error=implicit-function-declaration'
make -j"$(nproc)"
sudo make install
for t in as ld ar ranlib nm strip objcopy objdump readelf; do
  sudo ln -sf "$PREFIX/bin/pic32m-$t" "$PREFIX/bin/pic32mx-$t"
done
export PATH="$PREFIX/bin:$PATH"
cd ../build 2>/dev/null || { mkdir -p ../build && cd ../build; }
# Target Microchip : pic32mx, binaires préfixés pic32m- (cf. guide communautaire
# ElectricRCAircraftGuy/Microchip_XC32_Compiler). _XC32_VERSION_ est requis par
# gcc/gcc/config/pic32m/mchp.h (macro normalement injecté par le build Microchip).
# Flags exigés par le port Microchip du gcc (cf. guide communautaire
# ElectricRCAircraftGuy/Microchip_XC32_Compiler) : macros de version/licence,
# cible PIC32MX, et -I../mchp pour smartio_suffix.h.
export CFLAGS='-DSKIP_LICENSE_MANAGER=1 -D_XC32_VERSION_=4450 -DTARGET_MCHP_PIC32MX -DTARGET_IS_PIC32MX -I'"$PWD/../mchp"' -O2'
export CXXFLAGS="$CFLAGS -fpermissive"
../gcc/configure --target=pic32mx --build=x86_64-linux-gnu --host=x86_64-linux-gnu \
  --program-prefix=pic32m- --prefix="$PREFIX" \
  --enable-languages=c --disable-nls --disable-libssp \
  --disable-libstdcxx-pch --with-newlib --with-sysroot="$PREFIX/pic32mx" --without-headers
if ! make -j"$(nproc)" NATIVE_SYSTEM_HEADER_DIR='"/usr/include"' \
  LDFLAGS='-Wl,--defsym=sio_suffix_bit=0 -Wl,--defsym=num_suffixes=0 -Wl,--defsym=sio_map_char=0' \
  SKIP_LICENSE_MANAGER=1; then
  echo "=== make failed; dumping target config.log files for diagnosis ==="
  for f in build/pic32mx/libgcc/config.log pic32mx/libgcc/config.log; do
    if [ -f "$f" ]; then
      echo "--- $f (head) ---"
      head -n 200 "$f"
    fi
  done
  exit 1
fi
sudo make install

# Expose les noms attendus par le Makefile (xc32-gcc, xc32-bin2hex).
sudo ln -sf "$PREFIX/bin/pic32m-gcc" "$PREFIX/bin/xc32-gcc"
sudo ln -sf "$PREFIX/bin/pic32m-bin2hex" "$PREFIX/bin/xc32-bin2hex"

"$PREFIX/bin/xc32-gcc" --version
