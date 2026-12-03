#ifndef COMMON_H
#define COMMON_H

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <direct.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <opencv2/opencv.hpp>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>

// Plaka bilgisi yapısı
struct PlakaInfo {
  std::string plaka;
  std::string ulke;
  std::string sembol;
};

// Arka planda sessiz komut çalıştırma (Popup pencere açmaz)
inline void RunSilentCommand(std::string command) {
  std::string fullCmd = "cmd.exe /C " + command;
  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;
  ZeroMemory(&pi, sizeof(pi));

  std::vector<char> buf(fullCmd.begin(), fullCmd.end());
  buf.push_back(0);

  if (CreateProcessA(NULL, buf.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW,
                     NULL, NULL, &si, &pi)) {
    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
  }
}

// param.txt'den izin verilen ülkeleri oku (2. satır)
inline std::vector<std::string> IzinliUlkeleriOku() {
  std::vector<std::string> ulkeler;
  std::ifstream dosya("param.txt");
  if (dosya.is_open()) {
    std::string satir;
    // İlk satırı atla (ROI bilgisi)
    std::getline(dosya, satir);
    // İkinci satırı oku (ülke kodları)
    if (std::getline(dosya, satir) && !satir.empty()) {
      std::stringstream ss(satir);
      std::string ulke;
      while (std::getline(ss, ulke, ',')) {
        // Boşlukları temizle
        ulke.erase(0, ulke.find_first_not_of(" \t\r\n"));
        ulke.erase(ulke.find_last_not_of(" \t\r\n") + 1);
        if (!ulke.empty()) {
          ulkeler.push_back(ulke);
        }
      }
    }
    dosya.close();
  }
  return ulkeler;
}

// Ülke filtresini kontrol et
inline bool UlkeFiltresiniGec(const std::string &ulkeSembolu,
                              const std::vector<std::string> &izinliUlkeler) {
  // Eğer filtre boşsa tüm ülkeler geçer
  if (izinliUlkeler.empty()) {
    return true;
  }
  // İzin verilen ülkelerde mi kontrol et
  for (const auto &u : izinliUlkeler) {
    if (u == ulkeSembolu) {
      return true;
    }
  }
  return false;
}

// Abone Kontrolü (plakalar.txt dosyasında var mı?)
inline std::string AboneKontrol(const std::string &plaka) {
  std::ifstream dosya("plakalar.txt");
  if (dosya.is_open()) {
    std::string satir;
    while (std::getline(dosya, satir)) {
      // Satır sonundaki boşlukları temizle
      satir.erase(satir.find_last_not_of(" \t\r\n") + 1);
      if (satir == plaka) {
        dosya.close();
        return "ABONE";
      }
    }
    dosya.close();
  }
  return "MISAFIR";
}

// Günlük Log Kaydı
inline void PlakaKaydet(const std::string &plaka, const std::string &ulke) {
  // Tarih bilgisini al
  auto now = std::chrono::system_clock::now();
  std::time_t simdi = std::chrono::system_clock::to_time_t(now);
  struct tm zaman;
#ifdef _WIN32
  localtime_s(&zaman, &simdi);
#else
  localtime_r(&simdi, &zaman);
#endif

  char tarihTampon[20];
  std::strftime(tarihTampon, 20, "%d.%m.%Y", &zaman);
  std::string tarihStr(tarihTampon);

  char saatTampon[20];
  std::strftime(saatTampon, 20, "%H:%M:%S", &zaman);
  std::string saatStr(saatTampon);

  // Klasör kontrolü (zaten main'de oluşturuldu ama garanti olsun)
#ifdef _WIN32
  _mkdir("Kayitlar");
#endif

  // Dosya yolu: Kayitlar/DD.MM.YYYY.txt
  std::string dosyaYolu = "Kayitlar/" + tarihStr + ".txt";

  // Abone durumunu kontrol et
  std::string durum = AboneKontrol(plaka);

  // Dosyaya ekle (Append modu)
  std::ofstream dosya(dosyaYolu, std::ios::app);
  if (dosya.is_open()) {
    dosya << plaka << " | " << ulke << " | " << saatStr << " | " << durum
          << std::endl;
    dosya.close();
    std::cout << "[KAYIT] " << plaka << " -> " << dosyaYolu << " (" << durum
              << ")" << std::endl;
  } else {
    std::cerr << "[HATA] Kayit dosyasi acilamadi: " << dosyaYolu << std::endl;
  }
}

#endif // COMMON_H
