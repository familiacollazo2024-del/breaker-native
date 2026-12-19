/* The 68000's long division, checked against the host's own operators.
 *
 * These routines only ever run on a 68000, which this suite is not, so
 * nothing else would catch them going wrong - and a wrong quotient on a
 * cold path is the kind of fault that surfaces months later as a bad
 * score or a misplaced tile. The host divides correctly by definition,
 * so it is the reference.
 *
 * Division by zero is checked too: it must return zero rather than
 * trap, which is the one place these deliberately differ from hardware.
 */
#include <assert.h>
#include <stdio.h>

unsigned long _ldivu(unsigned long a, unsigned long b);
unsigned long _lmodu(unsigned long a, unsigned long b);
long _ldivs(long a, long b);
long _lmods(long a, long b);

int main(void)
{
    static const unsigned long au[] = {
        0UL, 1UL, 2UL, 7UL, 100UL, 255UL, 65535UL, 65536UL,
        1000000UL, 4000000000UL, 0xFFFFFFFFUL, 123456789UL
    };
    static const unsigned long bu[] = {
        1UL, 2UL, 3UL, 7UL, 10UL, 256UL, 999983UL, 0xFFFFUL,
        1000UL, 0xFFFFFFFFUL
    };
    static const long as[] = {
        0L, 1L, -1L, 7L, -7L, 100L, -100L, 65536L, -65536L,
        2147483647L, -2147483647L, 123456789L, -123456789L
    };
    static const long bs[] = {
        1L, -1L, 3L, -3L, 7L, -7L, 10L, -10L, 1000L, -1000L
    };
    unsigned i, j, cases = 0;

    for (i = 0; i < sizeof au / sizeof au[0]; ++i)
        for (j = 0; j < sizeof bu / sizeof bu[0]; ++j) {
            assert(_ldivu(au[i], bu[j]) == au[i] / bu[j]);
            assert(_lmodu(au[i], bu[j]) == au[i] % bu[j]);
            ++cases;
        }

    for (i = 0; i < sizeof as / sizeof as[0]; ++i)
        for (j = 0; j < sizeof bs / sizeof bs[0]; ++j) {
            assert(_ldivs(as[i], bs[j]) == as[i] / bs[j]);
            assert(_lmods(as[i], bs[j]) == as[i] % bs[j]);
            ++cases;
        }

    /* The deliberate departure from the hardware. */
    assert(_ldivu(12345UL, 0UL) == 0UL);
    assert(_lmodu(12345UL, 0UL) == 0UL);
    assert(_ldivs(-12345L, 0L) == 0L);
    assert(_lmods(-12345L, 0L) == 0L);

    printf("longdiv: %u cases against the host's own operators\n", cases);
    return 0;
}
