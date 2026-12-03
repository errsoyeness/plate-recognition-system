@echo off
echo ==========================================
echo      DAGITIM PAKETI HAZIRLANIYOR...
echo ==========================================

:: 1. Hedef Klasoru Olustur
if exist "Dagitim_Paketi" rd /s /q "Dagitim_Paketi"
mkdir "Dagitim_Paketi"
mkdir "Dagitim_Paketi\models"
mkdir "Dagitim_Paketi\plaka_resimleri"

:: 2. EXE Dosyasini Kopyala
echo [1/5] Program kopyalaniyor...
if exist "build\Release\camera.exe" (
    copy "build\Release\camera.exe" "Dagitim_Paketi\PlakaOkuma.exe"
) else (
    echo HATA: camera.exe bulunamadi! Once projeyi derleyin.
    pause
    exit
)

:: 3. OpenCV DLL'lerini Kopyala
echo [2/5] Kutuphaneler (DLL) kopyalaniyor...
copy "C:\opencv\opencv\build\x64\vc16\bin\opencv_world490.dll" "Dagitim_Paketi\"
copy "C:\opencv\opencv\build\x64\vc16\bin\opencv_videoio_ffmpeg490_64.dll" "Dagitim_Paketi\"

:: [EK] Sistem DLL'lerini (VCRUNTIME) Kopyala (Baska PC'de calismama sorununu cozer)
echo [2.5/5] Sistem Kutuphanelerini Ekleniyor...
copy "C:\Windows\System32\vcruntime140.dll" "Dagitim_Paketi\"
copy "C:\Windows\System32\vcruntime140_1.dll" "Dagitim_Paketi\"
copy "C:\Windows\System32\msvcp140.dll" "Dagitim_Paketi\"
copy "C:\Windows\System32\concrt140.dll" "Dagitim_Paketi\"

:: 4. Modelleri Kopyala
echo [3/5] Yapay Zeka Modelleri kopyalaniyor...
xcopy "models\*" "Dagitim_Paketi\models\" /E /I /Y

:: 5. Veritabanini Kopyala (Varsa)
echo [4/5] Veritabani kontrol ediliyor...
if exist "ocr.db" (
    copy "ocr.db" "Dagitim_Paketi\"
) else (
    echo UYARI: ocr.db bulunamadi, program ilk acilista olusturacak.
)

:: [EK] Hata Ayiklama Scripti (Program hemen kapaniyorsa bunu calistirsin)
echo [5/5] Baslatma Scripti Olusturuluyor...
(
echo @echo off
echo echo Program baslatiliyor...
echo PlakaOkuma.exe
echo.
echo ==============================================
echo echo Program kapandi. Bir hata varsa yukarida yazar.
echo echo Pencereyi kapatmadan once hatayi okuyun.
echo ==============================================
echo pause
) > "Dagitim_Paketi\HATA_GORMEK_ICIN_BUNU_AC.bat"

echo.
echo ==========================================
echo   PAKETLEME TAMAMLANDI!
echo   'Dagitim_Paketi' klasorunu USB'ye atip verebilirsiniz.
echo   (Kodlar icinde YOKTUR, sadece calisan program vardir)
echo ==========================================
pause
