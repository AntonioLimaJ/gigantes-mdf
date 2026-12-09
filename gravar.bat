@echo off
rem Dois cliques: compila o firmware e grava no Arduino Uno, achando a porta sozinho.
rem Opcoes:  gravar.bat -Portas      (so lista as portas)
rem          gravar.bat -Porta COM5  (forca uma porta)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0gravar.ps1" %*
