/* Out-of-line definitions for the `extern inline` functions of
 * pic32libs/peripheral/system.h.
 *
 * Why: the prebuilt libmchp_peripheral_32MX360F256L.a (vendored in pic32libs/)
 * was compiled with an old GCC/binutils; its system.o triggers
 * "additional relocation overflows" when linked with XC32 v6 (binutils 2.41+).
 * Defining these functions here means the linker never pulls system.o from
 * the archive, while every other plib object is still used as-is.
 *
 * With -fgnu89-inline, `#define inline` (empty) turns the header's
 * `extern inline` into real external definitions in this TU.
 */
#define inline
#include <peripheral/system.h>
