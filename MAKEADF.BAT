@echo off
rem ===================================================================
rem  Breaker Native - bootable 880K floppy image
rem
rem  Wraps the executable BUILD.BAT produced in an FFS disk that boots
rem  on a stock A1200: Kickstart 2.0 and up carry FFS in ROM.
rem
rem  Run BUILD.BAT first - this packs whatever Breaker is on disk and
rem  does not build it.
rem ===================================================================
setlocal

if not exist Breaker (
  echo ERROR: Breaker not found. Run BUILD.BAT first.
  exit /b 1
)

set BN_PY=
for %%p in (python.exe python3.exe) do if not defined BN_PY set BN_PY=%%~$PATH:p
if not defined BN_PY (
  echo ERROR: python not found on PATH.
  exit /b 1
)

"%BN_PY%" -I tools/make_adf.py Breaker Breaker Breaker.adf
if errorlevel 1 exit /b 1
"%BN_PY%" -I tools/verify_adf.py Breaker.adf Breaker
if errorlevel 1 exit /b 1

echo.
echo Breaker.adf is ready. In WinUAE insert it in DF0: and boot.
