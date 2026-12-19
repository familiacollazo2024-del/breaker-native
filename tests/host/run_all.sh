#!/bin/sh
# Host regression suite (GCC). Fast, deterministic, and blind to the target:
# it exercises gameplay, scroll and decode logic on the development machine.
# It CANNOT validate the Amiga build - run BUILD.BAT for that.
#
#   sh tests/host/run_all.sh            run everything
#   sh tests/host/run_all.sh serve      run the tests whose name matches
#   CC=gcc sh tests/host/run_all.sh     choose the compiler
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
CC=${CC:-cc}
OUTDIR=$(mktemp -d 2>/dev/null || echo "${TMPDIR:-/tmp}/bn_host_tests.$$")
mkdir -p "$OUTDIR"
FILTER=${1:-}

INC="-I$ROOT/src/game -I$ROOT/src/aga -I$ROOT/src/amiga -I$ROOT/src/core -I$ROOT/src/data"

# Host-safe translation units. src/amiga is deliberately absent: it needs
# the Amiga libraries and is only ever built by BUILD.BAT.
LIB="$ROOT/src/game/bn_game_core.c
$ROOT/src/game/bn_sound.c
$ROOT/src/game/bn_music.c
$ROOT/src/game/bn_noise.c
$ROOT/src/game/bn_scores.c
$ROOT/src/data/bn_music_data.c
$ROOT/src/data/bn_music_notes.c
$ROOT/tests/host/bn_audio_period_host.c
$ROOT/src/game/bn_game_progression_bn48.c
$ROOT/src/aga/bn_scroll_aga37.c
$ROOT/src/aga/bn_brick_erase.c
$ROOT/src/aga/bn_hud.c
$ROOT/src/aga/bn_text.c
$ROOT/src/aga/bn_game_over_anim.c
$ROOT/src/aga/bn_scores_screen.c
$ROOT/src/aga/bn_loading_screen.c
$ROOT/src/aga/bn_sprites.c
$ROOT/src/aga/bn_sprite_blit_plan.c
$ROOT/src/aga/bn_planar_copy.c
$ROOT/src/aga/bn_bgsprite.c
$ROOT/src/aga/bn_bgsprite_plan.c
$ROOT/src/aga/bn_bg_tint.c
$ROOT/src/core/bn_longdiv.c
$ROOT/src/aga/bn_pen32.c
$ROOT/src/data/bn_font_digits.c
$ROOT/src/data/bn_font_text.c
$ROOT/src/data/bn_rff_data.c
$ROOT/src/aga/bn_scroll_ring_bn38.c
$ROOT/src/aga/bn_line_renderer_bn39.c
$ROOT/src/aga/bn_scroll_pipeline_bn40.c
$ROOT/src/data/bn_map_data.c
$ROOT/src/amiga/bn_input.c"

pass=0
fail=0
failed=''

# bn_audio_period_host.c is a library file, not a test.
for t in "$ROOT"/tests/host/test_*.c; do
    name=$(basename "$t" .c)
    if [ -n "$FILTER" ]; then
        case "$name" in *"$FILTER"*) ;; *) continue ;; esac
    fi
    bin="$OUTDIR/$name"
    if ! $CC -std=c99 -Wall -Wextra -Werror -DBN_HOST_TEST $INC "$t" $LIB -o "$bin" 2>"$bin.cc"; then
        printf '%-32s COMPILE FAIL\n' "$name"
        sed 's/^/    /' "$bin.cc"
        fail=$((fail + 1)); failed="$failed $name"
        continue
    fi
    if "$bin" > "$bin.out" 2>&1; then
        printf '%-32s ok\n' "$name"
        pass=$((pass + 1))
    else
        printf '%-32s FAIL\n' "$name"
        sed 's/^/    /' "$bin.out"
        fail=$((fail + 1)); failed="$failed $name"
    fi
done

# The ADF generator is Python, not C, so it runs here rather than as
# one of the test programs above: build an image from a file of known
# bytes and read it back the long way round. Skipped, not failed, where
# there is no Python - the target build does not need one.
if [ -z "$FILTER" ] || case adf in *"$FILTER"*) true ;; *) false ;; esac; then
    PY=""
    for c in python3 python; do command -v "$c" >/dev/null 2>&1 && { PY="$c"; break; }; done
    if [ -z "$PY" ]; then
        printf '%-32s skip (no python)\n' "test_adf_image"
    else
        # Big enough to need extension blocks: over 72 blocks of 512.
        "$PY" -c "import sys;sys.stdout.buffer.write(bytes([0,0,3,0xf3])+bytes((i*7+i//251)%256 for i in range(60000)))" > "$OUTDIR/adfpayload"
        if "$PY" -I tools/make_adf.py "$OUTDIR/adfpayload" TestVol "$OUTDIR/t.adf" > "$OUTDIR/adf.out" 2>&1 \
           && "$PY" -I tools/verify_adf.py "$OUTDIR/t.adf" "$OUTDIR/adfpayload" >> "$OUTDIR/adf.out" 2>&1; then
            printf '%-32s ok\n' "test_adf_image"
            pass=$((pass + 1))
        else
            printf '%-32s FAIL\n' "test_adf_image"
            sed 's/^/    /' "$OUTDIR/adf.out"
            fail=$((fail + 1)); failed="$failed test_adf_image"
        fi
    fi
fi

rm -rf "$OUTDIR"
echo "----------------------------------------"
echo "host suite: $pass passed, $fail failed"
[ "$fail" -eq 0 ] || { echo "failed:$failed"; exit 1; }
