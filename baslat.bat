@echo off
title Plaka Tanima Sistemi
color 0A
cls

echo ================================================
echo      PLAKA TANIMA SISTEMI BASLATICI
echo ================================================

:: Calisma dizinini bu dosyanin oldugu yer yap
cd /d "%~dp0"

:: Exe kontrolu
if not exist "build\Release\camera.exe" (
    echo [HATA] Uygulama dosyasi bulunamadi: build\Release\camera.exe
    echo Lutfen once projeyi derleyin.
    echo.
    echo Derlemek icin:
    echo cd build
    echo cmake --build . --config Release
    echo.
    pause
    exit /b
)

echo Uygulama baslatiliyor...
echo.

:: Uygulamayi calistir
"build\Release\camera.exe"

:: Uygulama kapaninca
echo.
echo Uygulama sonlandi.
pause
