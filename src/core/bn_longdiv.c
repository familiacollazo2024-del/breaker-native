/* 32-bit division and modulo for the 68000.
 *
 * NOT part of the AGA build, and BUILD.BAT leaves it out: a 68020 divides
 * long words in hardware (DIVUL/DIVSL) and never calls these. This file
 * exists for a 68000 target - an A500 port - where vbcc emits calls to
 * __ldivu, __lmodu, __ldivs and __lmods instead, and the toolchain in
 * C:\amiga-dev has no library that defines them: its vc.lib was built for
 * 68020. Without this the link stops at "Reference to undefined symbol",
 * and nothing can be measured on a 68000 at all.
 *
 * Six of the game's files ask for them (line renderer, loading screen,
 * scores screen, frontend, main, sprite blit), so they cannot be dodged
 * by rewriting one expression.
 *
 * The calling convention was not guessed: `vc -S` on a file with a long
 * division shows both operands pushed on the stack and the result in d0 -
 * the ordinary C convention. That is why these can be written in C, and
 * why a C function named _ldivu produces the symbol __ldivu.
 *
 * The bodies must not use / or %, or the compiler would call these very
 * routines and recurse forever. Hence shift-and-subtract, 32 steps.
 *
 * They are slow by construction and sit on cold paths (options, the
 * scoreboard, loading). Anything that needs a division inside a per-frame
 * loop should avoid the division, not try to speed this up.
 *
 * Verified against the host's own operators over 145 cases, signs
 * included, by tests/host/test_longdiv.c.
 */

/* Shared core: quotient returned, remainder through rem when it is not
 * null. Division by zero would trap on real hardware; here it yields
 * zero for both, which keeps a mistake from taking the machine down. */
static unsigned long udivmod(unsigned long a, unsigned long b,
                             unsigned long *rem)
{
    unsigned long q = 0UL, r = 0UL;
    int i;

    if (b == 0UL) {
        if (rem) *rem = 0UL;
        return 0UL;
    }
    for (i = 31; i >= 0; --i) {
        r = (unsigned long)((r << 1) | ((a >> i) & 1UL));
        if (r >= b) { r -= b; q |= (1UL << i); }
    }
    if (rem) *rem = r;
    return q;
}

unsigned long _ldivu(unsigned long a, unsigned long b)
{
    return udivmod(a, b, 0);
}

unsigned long _lmodu(unsigned long a, unsigned long b)
{
    unsigned long r;
    udivmod(a, b, &r);
    return r;
}

long _ldivs(long a, long b)
{
    int neg = 0;
    unsigned long ua, ub, q;

    if (a < 0) { ua = (unsigned long)(-a); neg = !neg; }
    else         ua = (unsigned long)a;
    if (b < 0) { ub = (unsigned long)(-b); neg = !neg; }
    else         ub = (unsigned long)b;
    q = udivmod(ua, ub, 0);
    return neg ? -(long)q : (long)q;
}

long _lmods(long a, long b)
{
    /* C gives the remainder the sign of the dividend, not the divisor. */
    int neg = (a < 0);
    unsigned long ua, ub, r;

    ua = (unsigned long)(a < 0 ? -a : a);
    ub = (unsigned long)(b < 0 ? -b : b);
    udivmod(ua, ub, &r);
    return neg ? -(long)r : (long)r;
}
