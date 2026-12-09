@echo off
rem Dois cliques: compila o firmware e grava no Arduino Uno, achando a porta sozinho.
rem Opcoes:  gravar.bat -Portas      (so lista as portas)
rem          gravar.bat -Porta COM5  (forca uma porta)
setlocal
if not exist "%~dp0gravar.ps1" (
  echo ERRO: gravar.ps1 nao esta na mesma pasta do gravar.bat.
  echo Se voce baixou o ZIP, EXTRAIA tudo para uma pasta antes de dar dois cliques.
  pause
  exit /b 1
)
echo Iniciando gravador...
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0gravar.ps1" %*
if errorlevel 1 (
  echo.
  echo O gravador terminou com erro ^(codigo %errorlevel%^).
  pause
)
endlocal
