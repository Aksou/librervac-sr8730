/* Out-of-line replacements for the plib system.h functions used by the
 * firmware (SYSTEMConfigPerformance et al.).
 *
 * Why: the `extern inline` bodies in pic32libs/peripheral/system.h trigger
 * "additional relocation overflows" when compiled/linked with XC32 v6
 * (binutils 2.41), and the prebuilt libmchp_peripheral .a (old GCC) does
 * too. Plain register-level code below avoids both.
 */
#include <xc.h>

static unsigned int sys_lock(void) {
    unsigned int s;
    __asm__ volatile("mfc0 %0, $12, 0" : "=r"(s));
    __asm__ volatile("di");
    SYSKEY = 0xAA996655; SYSKEY = 0x556699AA; SYSKEY = 0x33;
    return s;
}

static void sys_unlock_restore(unsigned int s) {
    SYSKEY = 0;
    if (s & 1) __asm__ volatile("ei");
}

unsigned int SYSTEMConfigPB(unsigned int sys_clock) {
    unsigned int s = sys_lock();
    OSCCONCLR = _OSCCON_PBDIV_MASK;   /* PBDIV = 0 → PB = sys_clock / 1 */
    sys_unlock_restore(s);
    return sys_clock;
}

void SYSTEMConfigWaitStates(unsigned int sys_clock) {
    unsigned int ws = 0;
    while (sys_clock > 30000000UL) { ws++; sys_clock -= 30000000UL; }
    unsigned int s = sys_lock();
    CHECON = ws;                     /* PFMWS = wait states, PREFEN = 0 */
    sys_unlock_restore(s);
}

unsigned int SYSTEMConfigWaitStatesAndPB(unsigned int sys_clock) {
    SYSTEMConfigWaitStates(sys_clock);
    return SYSTEMConfigPB(sys_clock);
}

unsigned int SYSTEMConfigPerformance(unsigned int sys_clock) {
    return SYSTEMConfigWaitStatesAndPB(sys_clock);
}

unsigned int SYSTEMConfig(unsigned int sys_clock, unsigned int flags) {
    (void)flags;
    return SYSTEMConfigWaitStatesAndPB(sys_clock);
}
