@echo off
rem Empacota o projeto - e se recusa a empacotar se o alvo nao compilar.
rem Essa recusa e o ponto: nenhum pacote deve sair sem build verde.
setlocal

call BUILD.BAT
if errorlevel 1 (
  echo.
  echo PACOTE CANCELADO: o alvo nao compila.
  exit /b 1
)

echo.
echo Rode tambem a suite do host antes de empacotar:
echo     CC=gcc sh tests/host/run_all.sh
echo.
echo Depois use uma tag do Git em vez de um ZIP com nome de versao:
echo     git tag -a v0.2 -m "descricao"
echo     git archive --format=zip --prefix=breaker-native/ -o breaker-native-v0.2.zip v0.2
endlocal
