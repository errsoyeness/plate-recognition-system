@echo off
setlocal
title Paketleme Islemi (Dagitim)
color 0B
cls

echo ================================================
echo      PLAKA TANIMA SISTEMI - PAKETLEME
echo ================================================
echo.

set "SOURCE_DIR=%~dp0"
set "BUILD_DIR=%SOURCE_DIR%build\Release"
set "OPENCV_BIN=C:\opencv\opencv\build\x64\vc16\bin"
set "OUTPUT_DIR=%SOURCE_DIR%Plaka_Dagitim"

echo [1/8] Dagitim klasoru temizleniyor...
if exist "%OUTPUT_DIR%" (
    rmdir /s /q "%OUTPUT_DIR%"
)
mkdir "%OUTPUT_DIR%"

echo [2/8] Uygulama dosyalari kopyalaniyor...
copy "%BUILD_DIR%\camera.exe" "%OUTPUT_DIR%\" >nul
copy "%SOURCE_DIR%\ocr.db" "%OUTPUT_DIR%\" >nul

echo [3/8] Web Arayuzu (public) kopyalaniyor...
if exist "%SOURCE_DIR%public" (
    xcopy /E /I /Y "%SOURCE_DIR%public" "%OUTPUT_DIR%\public" >nul
) else (
    echo [UYARI] 'public' klasoru bulunamadi! Web arayuzu calismayabilir.
)

echo [4/8] Modeller kopyalaniyor...
if not exist "%OUTPUT_DIR%\models" mkdir "%OUTPUT_DIR%\models"
if exist "%SOURCE_DIR%\models" (
    copy "%SOURCE_DIR%\models\*" "%OUTPUT_DIR%\models\" >nul
)

if not exist "%OUTPUT_DIR%\plaka_resimleri" mkdir "%OUTPUT_DIR%\plaka_resimleri"

echo [5/8] OpenCV DLL'leri kopyalaniyor...
copy "%OPENCV_BIN%\opencv_world490.dll" "%OUTPUT_DIR%\" >nul
copy "%OPENCV_BIN%\opencv_videoio_ffmpeg490_64.dll" "%OUTPUT_DIR%\" >nul

if errorlevel 1 (
    echo [HATA] OpenCV DLL dosyalari bulunamadi!
    echo Yol: %OPENCV_BIN%
    pause
    exit /b
)

echo [6/8] Sistem DLL'leri (VC Runtime) kopyalaniyor...
:: Cogunlukla System32 altinda bulunur
if exist "C:\Windows\System32\vcruntime140.dll" copy "C:\Windows\System32\vcruntime140.dll" "%OUTPUT_DIR%\" >nul
if exist "C:\Windows\System32\msvcp140.dll" copy "C:\Windows\System32\msvcp140.dll" "%OUTPUT_DIR%\" >nul
if exist "C:\Windows\System32\vcruntime140_1.dll" copy "C:\Windows\System32\vcruntime140_1.dll" "%OUTPUT_DIR%\" >nul

echo [7/8] Baslatma senaryosu (baslat.bat) olusturuluyor...
(
echo @echo off
echo title Plaka Tanima Sistemi
echo color 0A
echo cls
echo.
echo ================================================
echo      PLAKA TANIMA SISTEMI
echo ================================================
echo.
echo Calisma dizini ayarlaniyor: %%~dp0
echo cd /d "%%~dp0"
echo.
echo Uygulama baslatiliyor...
echo camera.exe
echo.
echo Uygulama kapandi.
echo pause
) > "%OUTPUT_DIR%\baslat.bat"

echo [8/8] OKU BENI dosyasi olusturuluyor...
(
echo ========================================================
echo   PLAKA TANIMA SISTEMI - KURULUMSUZ KULLANIM
echo ========================================================
echo.
echo 1. KURULUM:
echo    - Bu klasoru ^(Plaka_Dagitim^) USB ile istediginiz yere tasiyin.
echo    - Hicbir sey kurmaniza gerek yoktur.
echo.
echo 2. CALISTIRMA:
echo    - Klasor icindeki "baslat.bat" dosyasina cift tiklayin.
echo.
echo 3. NOTLAR:
echo    - Web arayuzu icin tarayicidan http://localhost:8080 adresine gidin.
echo    - Kayitlar ve resimler bu klasor icinde tutulur.
) > "%OUTPUT_DIR%\OKU_BENI.txt"

echo.
echo ================================================
echo [BASARILI] PAKETLEME TAMAMLANDI
echo ================================================
echo Hedef: %OUTPUT_DIR%
echo.
echo Test etmek icin bu klasoru baska bir yere tasiyip 'baslat.bat' ile calistirin.
pause
