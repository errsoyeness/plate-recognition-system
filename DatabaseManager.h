#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include "libs/sqlite/sqlite3.h"
#include <string>
#include <vector>

struct LogEntry {
  int id;
  std::string plaka;
  std::string ulke;
  std::string durum; // 0=MISAFIR, 1=ABONE
  std::string tarih;
  std::string resimYolu1; // Tam kare resmi
  std::string resimYolu2; // Plaka kesiti
  int gonderildi;         // 0=yeni, 1=gonderildi
  int kamera;             // Hangi kameradan okundu (1-4)
};

class DatabaseManager {
public:
  DatabaseManager(const std::string &dbPath = "ocr.db");
  ~DatabaseManager();

  // Veritabanını başlat (tabloları oluştur)
  bool init();

  // Liste İşlemleri (type: 0=beyaz liste, 1=kara liste)
  // status: 1=aktif, 0=pasif
  bool addToList(const std::string &plaka, int type);
  bool addToListFull(const std::string &plaka, int type, int status,
                     const std::string &startDate, const std::string &endDate);
  bool removeFromList(const std::string &plaka);
  bool isInList(const std::string &plaka, int type);
  int getListType(const std::string &plaka); // -1=yok, 0=beyaz, 1=kara
  bool canPass(const std::string &plaka);    // Geçebilir mi kontrolü

  // Struct for list entry
  struct ListEntry {
    std::string plaka;
    int type;
    int status;
    std::string startDate;
    std::string endDate;
  };
  std::vector<ListEntry> getListFull();

  // Ayar İşlemleri
  struct Settings {
    // === GENEL AYARLAR ===
    std::string ulkeler;       // İzin verilen ülkeler (TR,EU,...)
    int okumaModu;             // 0=Sıralı/Seri, 1=Zamanlı
    int tekrarOkumaSuresi;     // Saniye (Zamanlı modda)
    int maxLogs;               // Maksimum log sayısı
    std::string adminPassword; // Admin Sifresi
    std::string guestPassword; // Misafir Sifresi

    // === KAMERA 1 AYARLARI ===
    std::string camera1;       // RTSP URL
    std::string cameraName1;   // Kamera Ismi
    std::string roi1;          // ROI koordinatları "x1,y1,x2,y2"
    double zoomLevel1;         // 1.0 = No zoom, > 1.0 = Zoom in
    std::string zoomCenter1;   // "x,y" formatında

    // === KAMERA 2 AYARLARI ===
    std::string camera2;
    std::string cameraName2;
    std::string roi2;
    double zoomLevel2;
    std::string zoomCenter2;

    // === KAMERA 3 AYARLARI ===
    std::string camera3;
    std::string cameraName3;
    std::string roi3;
    double zoomLevel3;
    std::string zoomCenter3;

    // === KAMERA 4 AYARLARI ===
    std::string camera4;
    std::string cameraName4;
    std::string roi4;
    double zoomLevel4;
    std::string zoomCenter4;
  };
  Settings getSettings();
  bool updateSettings(const Settings &settings);

  // Log İşlemleri
  bool logPlate(const std::string &plaka, const std::string &ulke,
                const std::string &durum, const std::string &resimYolu1 = "",
                const std::string &resimYolu2 = "", int kamera = 1);
  std::vector<LogEntry> getLogs(int limit = 100);
  std::vector<LogEntry> getLogsByPlate(const std::string &plaka);
  std::vector<LogEntry> getLogsByDate(const std::string &date); // "YYYY-MM-DD"
  std::vector<LogEntry> getUnsentLogs();                        // gonderildi=0
  bool markLogsAsSent(const std::vector<int> &ids); // gonderildi=1 yap

private:
  sqlite3 *db;
  std::string dbPath;
  bool executeQuery(const std::string &query);
};

#endif // DATABASE_MANAGER_H
