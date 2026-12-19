@echo off
rem ===================================================================
rem  Breaker Native - target build (Amiga AGA, VBCC, 68020)
rem
rem  Produces one executable: Breaker
rem
rem  This is the only build that matters. Run it before packaging or
rem  reporting anything as working: the host suite in tests/host uses
rem  GCC and cannot see VBCC include resolution, runtime-helper or
rem  code generation problems.
rem ===================================================================
setlocal

where vc >nul 2>nul
if errorlevel 1 (
  echo ERROR: vc.exe not found. Add the VBCC bin directory to PATH.
  echo        Example: set PATH=C:\amiga-dev\bin;%%PATH%%
  exit /b 1
)

rem Every project header is included by bare filename and found through
rem these paths. VBCC does not resolve "../dir/file.h" relative to the
rem including file the way GCC does, so relative includes must never
rem come back into src/.
set BN_INC=-Isrc/game -Isrc/aga -Isrc/amiga -Isrc/core -Isrc/data

set BN_SRC=src/amiga/bn_main.c src/amiga/bn_frontend.c src/amiga/bn_audio.c

set BN_SRC=%BN_SRC% src/amiga/bn_input.c
set BN_SRC=%BN_SRC% src/game/bn_game_core.c src/game/bn_game_progression_bn48.c
set BN_SRC=%BN_SRC% src/game/bn_sound.c src/game/bn_music.c src/game/bn_noise.c
set BN_SRC=%BN_SRC% src/game/bn_scores.c
set BN_SRC=%BN_SRC% src/aga/bn_scroll_pipeline_bn40.c src/aga/bn_line_renderer_bn39.c
set BN_SRC=%BN_SRC% src/aga/bn_scroll_ring_bn38.c
set BN_SRC=%BN_SRC% src/aga/bn_brick_erase.c
set BN_SRC=%BN_SRC% src/aga/bn_hud.c
set BN_SRC=%BN_SRC% src/aga/bn_text.c
set BN_SRC=%BN_SRC% src/aga/bn_game_over_anim.c
set BN_SRC=%BN_SRC% src/aga/bn_scores_screen.c
set BN_SRC=%BN_SRC% src/aga/bn_loading_screen.c
set BN_SRC=%BN_SRC% src/aga/bn_sprites.c src/aga/bn_planar_copy.c
set BN_SRC=%BN_SRC% src/aga/bn_sprite_blit_plan.c src/amiga/bn_sprite_blit.c
set BN_SRC=%BN_SRC% src/aga/bn_bgsprite.c src/aga/bn_bgsprite_plan.c src/amiga/bn_bgsprite_hw.c
set BN_SRC=%BN_SRC% src/aga/bn_bg_tint.c
set BN_SRC=%BN_SRC% src/data/bn_font_digits.c src/data/bn_font_text.c
set BN_SRC=%BN_SRC% src/data/bn_music_notes.c src/data/bn_music_data.c
set BN_SRC=%BN_SRC% src/data/bn_map_data.c
set BN_SRC=%BN_SRC% src/data/bn_rff_data.c

echo Building Breaker ...
vc +aos68k -cpu=68020 -O2 %BN_INC% -o Breaker %BN_SRC% > build.log 2>&1
set BN_RC=%ERRORLEVEL%

rem VBCC's own stdint.h emits 56 "warning 47" lines for its long long
rem typedefs. That noise is filtered so real diagnostics stay visible.
findstr /V /C:"warning 47" /C:"double type-specifier" /C:"included from file" /C:">typedef" build.log

if not "%BN_RC%"=="0" (
  echo.
  echo BUILD FAILED. Nothing is packaged and nothing is reported as done.
  echo Full compiler output: build.log
  exit /b 1
)

echo.
echo Build complete: Breaker
echo Copy it to the Amiga volume in WinUAE and run it from a Shell.
endlocal
