#include "DatabaseManager.h"
#include <cstring>
#include <iostream>
#include <variant>

namespace {
// Parametreli sorgu yardimcilari (SQL injection'a karsi)
using SqlParam = std::variant<std::string, long long, double>;

sqlite3_stmt *prepareBound(sqlite3 *db, const std::string &sql,
                           const std::vector<SqlParam> &params) {
  sqlite3_stmt *stmt = nullptr;
  if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
    std::cerr << "[DB HATA] Sorgu hazirlanamadi: " << sqlite3_errmsg(db) << std::endl;
    return nullptr;
  }
  for (size_t i = 0; i < params.size(); ++i) {
    int idx = static_cast<int>(i) + 1;
    if (auto *str = std::get_if<std::string>(&params[i])) {
      sqlite3_bind_text(stmt, idx, str->c_str(), -1, SQLITE_TRANSIENT);
    } else if (auto *n = std::get_if<long long>(&params[i])) {
      sqlite3_bind_int64(stmt, idx, *n);
    } else {
      sqlite3_bind_double(stmt, idx, std::get<double>(params[i]));
    }
  }
  return stmt;
}

bool execBound(sqlite3 *db, const std::string &sql,
               const std::vector<SqlParam> &params) {
  sqlite3_stmt *stmt = prepareBound(db, sql, params);
  if (!stmt) return false;
  int rc = sqlite3_step(stmt);
  if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
    std::cerr << "[DB HATA] SQL hatasi: " << sqlite3_errmsg(db) << std::endl;
  }
  sqlite3_finalize(stmt);
  return rc == SQLITE_DONE || rc == SQLITE_ROW;
}
} // namespace

DatabaseManager::DatabaseManager(const std::string &path)
    : db(nullptr), dbPath(path) {}

DatabaseManager::~DatabaseManager() {
  if (db) {
    sqlite3_close(db);
  }
}

bool DatabaseManager::init() {
  int rc = sqlite3_open(dbPath.c_str(), &db);
  if (rc != SQLITE_OK) {
    std::cerr << "[DB HATA] Veritabani acilamadi: " << sqlite3_errmsg(db)
              << std::endl;
    return false;
  }

  // List tablosu (type: 0=beyaz liste, 1=kara liste)
  // status: 1=aktif, 0=pasif
  // startDate, endDate: geçerlilik tarihleri
  std::string createList = R"(
        CREATE TABLE IF NOT EXISTS list (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            plaka TEXT UNIQUE NOT NULL,
            type INTEGER DEFAULT 0,
            status INTEGER DEFAULT 1,
            startDate TEXT,
            endDate TEXT,
            eklenme_tarihi DATETIME DEFAULT CURRENT_TIMESTAMP
        );
    )";

  // Logs tablosu
  std::string createLogs = R"(
        CREATE TABLE IF NOT EXISTS logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            plaka TEXT NOT NULL,
            ulke TEXT,
            durum TEXT,
            tarih DATETIME DEFAULT CURRENT_TIMESTAMP,
            resim_yolu_1 TEXT,
            resim_yolu_2 TEXT,
            gonderildi INTEGER DEFAULT 0
        );
    )";

  // Settings tablosu
  // okuma_modu: 0=Sıralı, 1=Zamanlı
  std::string createSettings = R"(
        CREATE TABLE IF NOT EXISTS settings (
            id INTEGER PRIMARY KEY CHECK (id = 1),
            ulkeler TEXT DEFAULT 'TR,EU',
            okuma_modu INTEGER DEFAULT 0,
            tekrar_okuma_suresi INTEGER DEFAULT 5,
            max_logs INTEGER DEFAULT 20,
            roi1 TEXT DEFAULT '',
            zoom_level1 REAL DEFAULT 1.0,
            zoom_center1 TEXT DEFAULT '0,0',
            roi2 TEXT DEFAULT '',
            zoom_level2 REAL DEFAULT 1.0,
            zoom_center2 TEXT DEFAULT '0,0',
            roi3 TEXT DEFAULT '',
            zoom_level3 REAL DEFAULT 1.0,
            zoom_center3 TEXT DEFAULT '0,0',
            roi4 TEXT DEFAULT '',
            zoom_level4 REAL DEFAULT 1.0,
            zoom_center4 TEXT DEFAULT '0,0',
            camera1 TEXT DEFAULT '',
            camera2 TEXT DEFAULT '',
            camera3 TEXT DEFAULT '',
            camera4 TEXT DEFAULT '',
            adminPassword TEXT DEFAULT '123',
            guestPassword TEXT DEFAULT '123'
        );
    )";

  // Varsayılan ayarları oluştur
  std::string initSettings = "INSERT OR IGNORE INTO settings (id) VALUES (1);";

  // [GELİŞTİRME] Şema değişikliği için tabloyu sil ve yeniden oluştur
  // Tablo silme kodu kaldirildi - Ayarlar kalici olmali

  if (!executeQuery(createList) || !executeQuery(createLogs) ||
      !executeQuery(createSettings)) {
    return false;
  }

  executeQuery(initSettings);

  // Eski veritabanlari icin migration'lar (tablolar olusturulduktan sonra)
  // Mevcut tabloya gonderildi sütunu ekle (eski veritabanları için)
  std::string addColumn =
      "ALTER TABLE logs ADD COLUMN gonderildi INTEGER DEFAULT 0;";
  sqlite3_exec(db, addColumn.c_str(), nullptr, nullptr,
               nullptr); // Hata olursa yoksay

  // Mevcut tabloya kamera sütunu ekle (hangi kameradan okundu)
  sqlite3_exec(db, "ALTER TABLE logs ADD COLUMN kamera INTEGER DEFAULT 1;",
               nullptr, nullptr, nullptr);

  // Eski whitelist tablosunu sil (artık list tablosu kullanılıyor)
  sqlite3_exec(db, "DROP TABLE IF EXISTS whitelist;", nullptr, nullptr,
               nullptr);

  // Eski list tablosuna yeni sütunlar ekle (varsa)
  sqlite3_exec(db, "ALTER TABLE list ADD COLUMN status INTEGER DEFAULT 1;",
               nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE list ADD COLUMN startDate TEXT;", nullptr,
               nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE list ADD COLUMN endDate TEXT;", nullptr,
               nullptr, nullptr);

  // Eski sütunları temizle (start_date, end_date, aciklama)
  // SQLite 3.35+ DROP COLUMN destekler.
  sqlite3_exec(db, "ALTER TABLE list DROP COLUMN start_date;", nullptr, nullptr,
               nullptr);
  sqlite3_exec(db, "ALTER TABLE list DROP COLUMN end_date;", nullptr, nullptr,
               nullptr);
  sqlite3_exec(db, "ALTER TABLE list DROP COLUMN aciklama;", nullptr, nullptr,
               nullptr);

  
  // Migration: Yeni kamera URL sutunlarini ekle
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN camera1 TEXT DEFAULT '';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN camera2 TEXT DEFAULT '';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN camera3 TEXT DEFAULT '';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN camera4 TEXT DEFAULT '';", nullptr, nullptr, nullptr);

  // Migration: Kamera Isimleri
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN cameraName1 TEXT DEFAULT 'Kamera 1';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN cameraName2 TEXT DEFAULT 'Kamera 2';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN cameraName3 TEXT DEFAULT 'Kamera 3';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN cameraName4 TEXT DEFAULT 'Kamera 4';", nullptr, nullptr, nullptr);

  // Migration: Sifreler
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN adminPassword TEXT DEFAULT '123';", nullptr, nullptr, nullptr);
  sqlite3_exec(db, "ALTER TABLE settings ADD COLUMN guestPassword TEXT DEFAULT '123';", nullptr, nullptr, nullptr);

  // Migration kodları kaldırıldı çünkü tablo şeması güncellendi ve sıfırlandı.

  std::cout << "[DB] Veritabani hazir: " << dbPath << std::endl;
  
  // Ayarlari kontrol et ve yazdir
  Settings s = getSettings();
  std::cout << "[CONFIG] Max Logs: " << s.maxLogs << std::endl;
  std::cout << "[CONFIG] Okuma Modu: " << s.okumaModu << std::endl;
  
  return true;
}

bool DatabaseManager::executeQuery(const std::string &query) {
  char *errMsg = nullptr;
  int rc = sqlite3_exec(db, query.c_str(), nullptr, nullptr, &errMsg);
  if (rc != SQLITE_OK) {
    std::cerr << "[DB HATA] SQL hatasi: " << errMsg << std::endl;
    sqlite3_free(errMsg);
    return false;
  }
  return true;
}

DatabaseManager::Settings DatabaseManager::getSettings() {
  Settings s;
  // Varsayılanlar - Genel Ayarlar
  s.ulkeler = "TR,EU";
  s.okumaModu = 0;
  s.tekrarOkumaSuresi = 5;
  s.maxLogs = 20;
  s.adminPassword = "123";
  s.guestPassword = "123";
  
  // Varsayılanlar - Kamera Ayarları
  s.camera1 = ""; s.cameraName1 = "Kamera 1"; s.roi1 = ""; s.zoomLevel1 = 1.0; s.zoomCenter1 = "0,0";
  s.camera2 = ""; s.cameraName2 = "Kamera 2"; s.roi2 = ""; s.zoomLevel2 = 1.0; s.zoomCenter2 = "0,0";
  s.camera3 = ""; s.cameraName3 = "Kamera 3"; s.roi3 = ""; s.zoomLevel3 = 1.0; s.zoomCenter3 = "0,0";
  s.camera4 = ""; s.cameraName4 = "Kamera 4"; s.roi4 = ""; s.zoomLevel4 = 1.0; s.zoomCenter4 = "0,0";

  std::string query = "SELECT ulkeler, okuma_modu, tekrar_okuma_suresi, max_logs, "
                      "roi1, zoom_level1, zoom_center1, "
                      "roi2, zoom_level2, zoom_center2, "
                      "roi3, zoom_level3, zoom_center3, "
                      "roi4, zoom_level4, zoom_center4, "
                      "camera1, camera2, camera3, camera4, "
                      "cameraName1, cameraName2, cameraName3, cameraName4, "
                      "adminPassword, guestPassword "
                      "FROM settings WHERE id = 1;";
  sqlite3_stmt *stmt;
  if (sqlite3_prepare_v2(db, query.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
    if (sqlite3_step(stmt) == SQLITE_ROW) {
      // Genel Ayarlar
      const char *ulkelerC = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
      s.ulkeler = ulkelerC ? ulkelerC : "";
      s.okumaModu = sqlite3_column_int(stmt, 1);
      s.tekrarOkumaSuresi = sqlite3_column_int(stmt, 2);
      s.maxLogs = sqlite3_column_int(stmt, 3);

      // Kamera 1
      const char *r1 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
      s.roi1 = r1 ? r1 : "";
      double z1 = sqlite3_column_double(stmt, 5);
      s.zoomLevel1 = (z1 < 1.0) ? 1.0 : z1;
      const char *zc1 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 6));
      s.zoomCenter1 = zc1 ? zc1 : "0,0";

      // Kamera 2
      const char *r2 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 7));
      s.roi2 = r2 ? r2 : "";
      double z2 = sqlite3_column_double(stmt, 8);
      s.zoomLevel2 = (z2 < 1.0) ? 1.0 : z2;
      const char *zc2 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 9));
      s.zoomCenter2 = zc2 ? zc2 : "0,0";

      // Kamera 3
      const char *r3 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 10));
      s.roi3 = r3 ? r3 : "";
      double z3 = sqlite3_column_double(stmt, 11);
      s.zoomLevel3 = (z3 < 1.0) ? 1.0 : z3;
      const char *zc3 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 12));
      s.zoomCenter3 = zc3 ? zc3 : "0,0";

      // Kamera 4
      const char *r4 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 13));
      s.roi4 = r4 ? r4 : "";
      double z4 = sqlite3_column_double(stmt, 14);
      s.zoomLevel4 = (z4 < 1.0) ? 1.0 : z4;
      const char *zc4 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 15));
      s.zoomCenter4 = zc4 ? zc4 : "0,0";

      // Camera URLs (Indices 16-19)
      const char *c1 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 16));
      s.camera1 = c1 ? c1 : "";
      const char *c2 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 17));
      s.camera2 = c2 ? c2 : "";
      const char *c3 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 18));
      s.camera3 = c3 ? c3 : "";
      const char *c4 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 19));
      s.camera4 = c4 ? c4 : "";

      // Camera Names (Indices 20-23)
      const char *cn1 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 20));
      s.cameraName1 = cn1 ? cn1 : "Kamera 1";
      const char *cn2 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 21));
      s.cameraName2 = cn2 ? cn2 : "Kamera 2";
      const char *cn3 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 22));
      s.cameraName3 = cn3 ? cn3 : "Kamera 3";
      const char *cn4 = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 23));
      s.cameraName4 = cn4 ? cn4 : "Kamera 4";

      // Passwords (Indices 24-25)
      const char *ap = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 24));
      s.adminPassword = ap ? ap : "123";
      const char *gp = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 25));
      s.guestPassword = gp ? gp : "123";
    }
    sqlite3_finalize(stmt);
  }
  return s;
}

bool DatabaseManager::updateSettings(const Settings &settings) {
  const std::string query =
      "UPDATE settings SET "
      "ulkeler = ?, okuma_modu = ?, tekrar_okuma_suresi = ?, max_logs = ?, "
      "roi1 = ?, zoom_level1 = ?, zoom_center1 = ?, "
      "roi2 = ?, zoom_level2 = ?, zoom_center2 = ?, "
      "roi3 = ?, zoom_level3 = ?, zoom_center3 = ?, "
      "roi4 = ?, zoom_level4 = ?, zoom_center4 = ?, "
      "camera1 = ?, camera2 = ?, camera3 = ?, camera4 = ?, "
      "cameraName1 = ?, cameraName2 = ?, cameraName3 = ?, cameraName4 = ?, "
      "adminPassword = ?, guestPassword = ? "
      "WHERE id = 1;";
  return execBound(db, query, {
      settings.ulkeler, (long long)settings.okumaModu,
      (long long)settings.tekrarOkumaSuresi, (long long)settings.maxLogs,
      settings.roi1, settings.zoomLevel1, settings.zoomCenter1,
      settings.roi2, settings.zoomLevel2, settings.zoomCenter2,
      settings.roi3, settings.zoomLevel3, settings.zoomCenter3,
      settings.roi4, settings.zoomLevel4, settings.zoomCenter4,
      settings.camera1, settings.camera2, settings.camera3, settings.camera4,
      settings.cameraName1, settings.cameraName2, settings.cameraName3,
      settings.cameraName4, settings.adminPassword, settings.guestPassword});
}

bool DatabaseManager::addToList(const std::string &plaka, int type) {
  // Bu fonksiyon artık kullanılmıyor, addToListFull kullanılmalı
  return addToListFull(plaka, type, 1, "", "");
}

bool DatabaseManager::addToListFull(const std::string &plaka, int type,
                                    int status, const std::string &startDate,
                                    const std::string &endDate) {
  // Upsert (Varsa güncelle, yoksa ekle) - ID değişmez
  const std::string query =
      "INSERT INTO list (plaka, type, status, startDate, endDate) "
      "VALUES (?, ?, ?, ?, ?) "
      "ON CONFLICT(plaka) DO UPDATE SET "
      "type=excluded.type, "
      "status=excluded.status, "
      "startDate=excluded.startDate, "
      "endDate=excluded.endDate;";
  return execBound(db, query,
                   {plaka, (long long)type, (long long)status, startDate, endDate});
}

bool DatabaseManager::removeFromList(const std::string &plaka) {
  return execBound(db, "DELETE FROM list WHERE plaka = ?;", {plaka});
}

bool DatabaseManager::isInList(const std::string &plaka, int type) {
  sqlite3_stmt *stmt = prepareBound(
      db, "SELECT 1 FROM list WHERE plaka = ? AND type = ? LIMIT 1;",
      {plaka, (long long)type});
  if (!stmt) {
    return false;
  }

  bool found = (sqlite3_step(stmt) == SQLITE_ROW);
  sqlite3_finalize(stmt);
  return found;
}

int DatabaseManager::getListType(const std::string &plaka) {
  sqlite3_stmt *stmt =
      prepareBound(db, "SELECT type FROM list WHERE plaka = ? LIMIT 1;", {plaka});
  if (!stmt) {
    return -1;
  }

  int type = -1;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    type = sqlite3_column_int(stmt, 0);
  }
  sqlite3_finalize(stmt);
  return type;
}

bool DatabaseManager::canPass(const std::string &plaka) {
  sqlite3_stmt *stmt = prepareBound(
      db,
      "SELECT type, status, startDate, endDate FROM list WHERE plaka = ? LIMIT 1;",
      {plaka});
  if (!stmt) {
    return false;
  }

  bool pass = false;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    int type = sqlite3_column_int(stmt, 0);
    int status = sqlite3_column_int(stmt, 1);
    const char *startDateC =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
    const char *endDateC =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
    std::string startDate = startDateC ? startDateC : "";
    std::string endDate = endDateC ? endDateC : "";

    // Sadece beyaz listede (type=0) ve aktif (status=1) olanlar geçebilir
    if (type == 0 && status == 1) {
      // Tarih kontrolü
      if (startDate.empty() && endDate.empty()) {
        // Tarih yoksa her zaman geçerli
        pass = true;
      } else {
        // Şu anki tarihi ve saati al (YYYY-MM-DD HH:MM:SS formatında)
        time_t now = time(nullptr);
        struct tm *tm_info = localtime(&now);
        char nowStr[20];
        strftime(nowStr, 20, "%Y-%m-%d %H:%M:%S", tm_info);
        std::string currentDateTime(nowStr);

        // String karşılaştırması (format aynı olduğu sürece çalışır)
        bool afterStart = startDate.empty() || currentDateTime >= startDate;
        bool beforeEnd = endDate.empty() || currentDateTime <= endDate;
        pass = afterStart && beforeEnd;
      }
    }
  }
  sqlite3_finalize(stmt);
  return pass;
}

std::vector<DatabaseManager::ListEntry> DatabaseManager::getListFull() {
  std::vector<ListEntry> result;
  std::string query =
      "SELECT plaka, type, status, startDate, endDate FROM list ORDER BY "
      "plaka;";
  sqlite3_stmt *stmt;

  if (sqlite3_prepare_v2(db, query.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
    while (sqlite3_step(stmt) == SQLITE_ROW) {
      ListEntry entry;
      const char *plaka =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
      entry.plaka = plaka ? plaka : "";
      entry.type = sqlite3_column_int(stmt, 1);
      entry.status = sqlite3_column_int(stmt, 2);
      const char *startDate =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
      entry.startDate = startDate ? startDate : "";
      const char *endDate =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
      entry.endDate = endDate ? endDate : "";
      result.push_back(entry);
    }
    sqlite3_finalize(stmt);
  }
  return result;
}

#include <cstdio> // std::remove icin

bool DatabaseManager::logPlate(const std::string &plaka,
                               const std::string &ulke,
                               const std::string &durum,
                               const std::string &resimYolu1,
                               const std::string &resimYolu2,
                               int kamera) {
  // 1. Ayarlari al
  Settings settings = getSettings();
  int maxLogs = (settings.maxLogs > 0) ? settings.maxLogs : 20; // Guvenlik icin min 20 varsayalim

  // 2. Toplam kayit sayisini kontrol et
  sqlite3_stmt *stmt;
  std::string countQuery = "SELECT count(*) FROM logs;";
  int count = 0;
  
  if (sqlite3_prepare_v2(db, countQuery.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
    if (sqlite3_step(stmt) == SQLITE_ROW) {
      count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
  }

  // 3. Eger limit veya daha fazlaysa, eski kayitlari sil (HER ZAMAN 1 TANE SIL - 19 KALSIN)
  // Kullanici istegi: Hep 1 tane silsin. Yani count >= maxLogs ise, count'u maxLogs-1'e indirmeliyiz
  if (count >= maxLogs) {
    // Ornegin count=20, maxLogs=20 ise, hedef=19 (1 tane sil)
    int hedefSayi = maxLogs - 1;
    if (hedefSayi < 0) hedefSayi = 0;
    
    int silinecekMiktar = count - hedefSayi;
    
    // Oncelik: gonderildi=1 (DESC) olanlari sil, sonra eski olani (id ASC)
    std::string selectOld = "SELECT id, resim_yolu_1, resim_yolu_2 FROM logs ORDER BY gonderildi DESC, id ASC LIMIT " + 
                            std::to_string(silinecekMiktar) + ";";
    
    std::vector<int> silinecekIdler;
    if (sqlite3_prepare_v2(db, selectOld.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
      while (sqlite3_step(stmt) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        const char* r1 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        const char* r2 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        
        // Resimleri diskten sil
        if (r1 && std::strlen(r1) > 0) std::remove(r1);
        if (r2 && std::strlen(r2) > 0) std::remove(r2);
        
        silinecekIdler.push_back(id);
        std::cout << "[TEMIZLIK] Log ve resimler silindi (ID: " << id << ")" << std::endl;
      }
      sqlite3_finalize(stmt);
    }

    // Veritabanindan sil
    if (!silinecekIdler.empty()) {
      std::string idList = "";
      for (size_t i = 0; i < silinecekIdler.size(); i++) {
        idList += std::to_string(silinecekIdler[i]);
        if (i < silinecekIdler.size() - 1) idList += ",";
      }
      std::string deleteQuery = "DELETE FROM logs WHERE id IN (" + idList + ");";
      executeQuery(deleteQuery);
    }
  }

  // 3. Yeni kaydi ekle
  return execBound(db,
                   "INSERT INTO logs (plaka, ulke, durum, resim_yolu_1, "
                   "resim_yolu_2, kamera) VALUES (?, ?, ?, ?, ?, ?);",
                   {plaka, ulke, durum, resimYolu1, resimYolu2, (long long)kamera});
}

std::vector<LogEntry> DatabaseManager::getLogs(int limit) {
  std::vector<LogEntry> logs;
  std::string query =
      "SELECT id, plaka, ulke, durum, tarih, resim_yolu_1, resim_yolu_2, kamera FROM "
      "logs ORDER BY id DESC LIMIT " +
      std::to_string(limit) + ";";
  sqlite3_stmt *stmt;

  if (sqlite3_prepare_v2(db, query.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
    while (sqlite3_step(stmt) == SQLITE_ROW) {
      LogEntry entry;
      entry.id = sqlite3_column_int(stmt, 0);

      const char *p =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
      entry.plaka = p ? p : "";

      const char *u =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
      entry.ulke = u ? u : "";

      const char *d =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
      entry.durum = d ? d : "";

      const char *t =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
      entry.tarih = t ? t : "";

      const char *r1 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5));
      entry.resimYolu1 = r1 ? r1 : "";

      const char *r2 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 6));
      entry.resimYolu2 = r2 ? r2 : "";

      entry.kamera = sqlite3_column_int(stmt, 7); // Hangi kameradan okundu
      if (entry.kamera == 0) entry.kamera = 1; // Default to cam 1 for old logs

      logs.push_back(entry);
    }
    sqlite3_finalize(stmt);
  }
  return logs;
}

std::vector<LogEntry>
DatabaseManager::getLogsByPlate(const std::string &plaka) {
  std::vector<LogEntry> logs;
  std::string query =
      "SELECT id, plaka, ulke, durum, tarih, resim_yolu_1, resim_yolu_2 FROM "
      "logs WHERE plaka = ? ORDER BY id DESC;";
  sqlite3_stmt *stmt = prepareBound(db, query, {plaka});

  if (stmt) {
    while (sqlite3_step(stmt) == SQLITE_ROW) {
      LogEntry entry;
      entry.id = sqlite3_column_int(stmt, 0);
      entry.plaka =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
      entry.ulke = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
      entry.durum =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
      entry.tarih =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
      const char *r1 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5));
      entry.resimYolu1 = r1 ? r1 : "";
      const char *r2 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 6));
      entry.resimYolu2 = r2 ? r2 : "";
      logs.push_back(entry);
    }
    sqlite3_finalize(stmt);
  }
  return logs;
}

std::vector<LogEntry> DatabaseManager::getLogsByDate(const std::string &date) {
  std::vector<LogEntry> logs;
  std::string query =
      "SELECT id, plaka, ulke, durum, tarih, resim_yolu_1, resim_yolu_2 FROM "
      "logs WHERE DATE(tarih) = ? ORDER BY id DESC;";
  sqlite3_stmt *stmt = prepareBound(db, query, {date});

  if (stmt) {
    while (sqlite3_step(stmt) == SQLITE_ROW) {
      LogEntry entry;
      entry.id = sqlite3_column_int(stmt, 0);
      entry.plaka =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
      entry.ulke = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
      entry.durum =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
      entry.tarih =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
      const char *r1 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5));
      entry.resimYolu1 = r1 ? r1 : "";
      const char *r2 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 6));
      entry.resimYolu2 = r2 ? r2 : "";
      entry.gonderildi = sqlite3_column_int(stmt, 7);
      logs.push_back(entry);
    }
    sqlite3_finalize(stmt);
  }
  return logs;
}

std::vector<LogEntry> DatabaseManager::getUnsentLogs() {
  std::vector<LogEntry> logs;
  std::string query =
      "SELECT id, plaka, ulke, durum, tarih, resim_yolu_1, resim_yolu_2, "
      "gonderildi FROM logs WHERE gonderildi = 0 ORDER BY id ASC;";
  sqlite3_stmt *stmt;

  if (sqlite3_prepare_v2(db, query.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
    while (sqlite3_step(stmt) == SQLITE_ROW) {
      LogEntry entry;
      entry.id = sqlite3_column_int(stmt, 0);

      const char *p =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
      entry.plaka = p ? p : "";

      const char *u =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
      entry.ulke = u ? u : "";

      const char *d =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
      entry.durum = d ? d : "";

      const char *t =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
      entry.tarih = t ? t : "";

      const char *r1 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5));
      entry.resimYolu1 = r1 ? r1 : "";

      const char *r2 =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 6));
      entry.resimYolu2 = r2 ? r2 : "";

      entry.gonderildi = 0;
      logs.push_back(entry);
    }
    sqlite3_finalize(stmt);
  }
  return logs;
}

bool DatabaseManager::markLogsAsSent(const std::vector<int> &ids) {
  if (ids.empty())
    return true;

  std::string idList = "";
  for (size_t i = 0; i < ids.size(); i++) {
    idList += std::to_string(ids[i]);
    if (i < ids.size() - 1)
      idList += ", ";
  }

  std::string query =
      "UPDATE logs SET gonderildi = 1 WHERE id IN (" + idList + ");";
  return executeQuery(query);
}
