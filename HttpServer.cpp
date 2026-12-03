#include "HttpServer.h"
#include "httplib.h"
#include "ROIManager.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

// Basic Auth ayarlari
// Basic Auth ayarlari - Defaults (DB'den alinacak)
const std::string AUTH_USERNAME = "admin";
const std::string GUEST_USERNAME = "guest";

// Base64 decode fonksiyonu
std::string base64Decode(const std::string &encoded) {
  const std::string chars =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string decoded;
  std::vector<int> T(256, -1);
  for (int i = 0; i < 64; i++)
    T[chars[i]] = i;

  int val = 0, valb = -8;
  for (unsigned char c : encoded) {
    if (T[c] == -1)
      break;
    val = (val << 6) + T[c];
    valb += 6;
    if (valb >= 0) {
      decoded.push_back(char((val >> valb) & 0xFF));
      valb -= 8;
    }
  }
  return decoded;
}

// Base64 encode fonksiyonu
std::string base64Encode(const std::vector<unsigned char> &data) {
  const std::string chars =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string encoded;
  int val = 0, valb = -6;
  for (unsigned char c : data) {
    val = (val << 8) + c;
    valb += 8;
    while (valb >= 0) {
      encoded.push_back(chars[(val >> valb) & 0x3F]);
      valb -= 6;
    }
  }
  if (valb > -6)
    encoded.push_back(chars[((val << 8) >> (valb + 8)) & 0x3F]);
  while (encoded.size() % 4)
    encoded.push_back('=');
  return encoded;
}

// Dosyayı oku ve base64'e çevir
std::string fileToBase64(const std::string &filePath) {
  std::ifstream file(filePath, std::ios::binary);
  if (!file.is_open())
    return "";
  std::vector<unsigned char> buffer((std::istreambuf_iterator<char>(file)),
                                    std::istreambuf_iterator<char>());
  file.close();
  return base64Encode(buffer);
}

// Extract functionality for checking credentials
// Extract functionality for checking credentials
// "rtsp://user:pass@host/..." -> "rtsp://***@host/..."
std::string maskUrlCredentials(const std::string& url) {
  size_t scheme = url.find("://");
  size_t at = url.find('@');
  if (scheme == std::string::npos || at == std::string::npos || at < scheme) return url;
  return url.substr(0, scheme + 3) + "***" + url.substr(at);
}

std::string getRoleFromCredentials(const std::string& username, const std::string& password, DatabaseManager& db) {
    auto settings = db.getSettings();
    if (username == AUTH_USERNAME && password == settings.adminPassword) return "admin";
    if (username == GUEST_USERNAME && password == settings.guestPassword) return "guest";
    return "";
}

// Basic Auth dogrulama fonksiyonu: Checks if USER is VALID (Admin OR Guest)
bool checkBasicAuth(const httplib::Request &req, httplib::Response &res, DatabaseManager& db) {
  auto auth = req.get_header_value("Authorization");
  if (auth.empty() || auth.substr(0, 6) != "Basic ") {
    res.status = 401;
    res.set_header("WWW-Authenticate", "Basic realm=\"Plaka API\"");
    res.set_content("{\"error\": \"Yetkilendirme gerekli\"}", "application/json");
    return false;
  }

  std::string credentials = base64Decode(auth.substr(6));
  size_t colonPos = credentials.find(':');
  if (colonPos == std::string::npos) {
    res.status = 401;
    res.set_header("WWW-Authenticate", "Basic realm=\"Plaka API\"");
    res.set_content("{\"error\": \"Gecersiz kimlik bilgileri\"}", "application/json");
    return false;
  }

  std::string username = credentials.substr(0, colonPos);
  std::string password = credentials.substr(colonPos + 1);

  if (getRoleFromCredentials(username, password, db).empty()) {
    res.status = 401;
    res.set_header("WWW-Authenticate", "Basic realm=\"Plaka API\"");
    res.set_content("{\"error\": \"Yanlis kullanici adi veya sifre\"}", "application/json");
    std::cout << "[HTTP] Basarisiz giris denemesi: " << username << std::endl;
    return false;
  }

  return true;
}

// Check if the current authenticated user is ADMIN
bool isAdmin(const httplib::Request &req, DatabaseManager& db) {
  auto auth = req.get_header_value("Authorization");
  if (auth.empty() || auth.substr(0, 6) != "Basic ") return false;
  
  std::string credentials = base64Decode(auth.substr(6));
  size_t colonPos = credentials.find(':');
  if (colonPos == std::string::npos) return false;

  std::string username = credentials.substr(0, colonPos);
  std::string password = credentials.substr(colonPos + 1);
  
  return (getRoleFromCredentials(username, password, db) == "admin");
}

// JSON'dan string değer al
std::string getJsonString(const std::string &json, const std::string &key) {
  size_t keyPos = json.find("\"" + key + "\"");
  if (keyPos == std::string::npos)
    return "";
  size_t colonPos = json.find(":", keyPos);
  if (colonPos == std::string::npos)
    return "";
  size_t startQuote = json.find("\"", colonPos);
  if (startQuote == std::string::npos)
    return "";
  size_t endQuote = json.find("\"", startQuote + 1);
  if (endQuote == std::string::npos)
    return "";
  return json.substr(startQuote + 1, endQuote - startQuote - 1);
}

// JSON'dan integer değer al (-1 = bulunamadı)
int getJsonInt(const std::string &json, const std::string &key) {
  size_t keyPos = json.find("\"" + key + "\"");
  if (keyPos == std::string::npos)
    return -1;
  size_t colonPos = json.find(":", keyPos);
  if (colonPos == std::string::npos)
    return -1;
  // Sayının başlangıcını bul (boşlukları atla)
  size_t numStart = colonPos + 1;
  while (numStart < json.size() && (json[numStart] == ' ' || json[numStart] == '\t'))
    numStart++;
  if (numStart >= json.size())
    return -1;
  // Sayıyı oku
  std::string numStr;
  while (numStart < json.size() && (isdigit(json[numStart]) || json[numStart] == '-')) {
    numStr += json[numStart];
    numStart++;
  }
  if (numStr.empty())
    return -1;
  return std::stoi(numStr);
}

HttpServer::HttpServer(int port, DatabaseManager &dbManager, ROIManager* roi1, ROIManager* roi2, ROIManager* roi3, ROIManager* roi4)
    : port(port), db(dbManager), roiManager1(roi1), roiManager2(roi2), roiManager3(roi3), roiManager4(roi4), running(false) {}

HttpServer::~HttpServer() { stop(); }

void HttpServer::start() {
  if (running)
    return;
  running = true;
  serverThread = std::thread(&HttpServer::run, this);
  std::cout << "[HTTP] Server baslatildi: http://localhost:" << port
            << std::endl;
  std::cout << "[HTTP] Basic Auth aktif - Kullanici: " << AUTH_USERNAME
            << std::endl;
}

void HttpServer::stop() {
  running = false;
  if (serverThread.joinable()) {
    serverThread.join();
  }
  std::cout << "[HTTP] Server durduruldu." << std::endl;
}

// Kamera 1 Frame Guncelle
void HttpServer::setCurrentFrame1(const cv::Mat& frame) {
  std::lock_guard<std::mutex> lock(frameMutex1);
  frame.copyTo(currentFrame1);
}

// Kamera 2 Frame Guncelle
void HttpServer::setCurrentFrame2(const cv::Mat& frame) {
  std::lock_guard<std::mutex> lock(frameMutex2);
  frame.copyTo(currentFrame2);
}

// Kamera 3 Frame Guncelle
void HttpServer::setCurrentFrame3(const cv::Mat& frame) {
  std::lock_guard<std::mutex> lock(frameMutex3);
  frame.copyTo(currentFrame3);
}

// Kamera 4 Frame Guncelle
void HttpServer::setCurrentFrame4(const cv::Mat& frame) {
  std::lock_guard<std::mutex> lock(frameMutex4);
  frame.copyTo(currentFrame4);
}

void HttpServer::run() {
  httplib::Server svr;

  // ==================== VIDEO STREAMING ====================
  
  // POST /login - Form tabanlı giriş
  svr.Post("/login", [this](const httplib::Request &req, httplib::Response &res) {
    std::string username = getJsonString(req.body, "username");
    std::string password = getJsonString(req.body, "password");
    
    std::string role = getRoleFromCredentials(username, password, db);
    
    if (!role.empty()) {
      res.set_content("{\"success\": true, \"role\": \"" + role + "\"}", "application/json");
    } else {
      res.status = 401;
      res.set_content("{\"success\": false, \"error\": \"Kullanici adi veya sifre hatali\"}", "application/json");
    }
  });
  
  // Helper lambda to wrap checkBasicAuth with member db
  auto checkAuth = [this](const httplib::Request &req, httplib::Response &res) {
      return checkBasicAuth(req, res, db);
  };
  
  // GET / - Ana sayfa
  svr.Get("/", [this](const httplib::Request &req, httplib::Response &res) {
    std::ifstream file("public/index.html");
    if (file.good()) {
      std::stringstream buffer;
      buffer << file.rdbuf();
      res.set_content(buffer.str(), "text/html");
    } else {
      res.set_content("<h1>Plaka Tanima Sistemi</h1><p>public/index.html bulunamadi.</p>", "text/html");
    }
  });
  
  // GET /video1 - Kamera 1 Akisi (veya /video alias)
  auto videoHandler1 = [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    cv::Mat frameCopy;
    {
      std::lock_guard<std::mutex> lock(frameMutex1);
      if (currentFrame1.empty()) { res.status = 503; res.set_content("No frame 1", "text/plain"); return; }
      currentFrame1.copyTo(frameCopy);
    }
    std::vector<uchar> buf;
    // Balanced Quality (80)
    std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 80};
    cv::imencode(".jpg", frameCopy, buf, params);
    res.set_content(reinterpret_cast<char*>(buf.data()), buf.size(), "image/jpeg");
  };
  svr.Get("/video", videoHandler1);
  svr.Get("/video1", videoHandler1);

  // GET /video2 - Kamera 2 Akisi
  svr.Get("/video2", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    cv::Mat frameCopy;
    {
      std::lock_guard<std::mutex> lock(frameMutex2);
      if (currentFrame2.empty()) { res.status = 503; res.set_content("No frame 2", "text/plain"); return; }
      currentFrame2.copyTo(frameCopy);
    }
    std::vector<uchar> buf;
    std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 80};
    cv::imencode(".jpg", frameCopy, buf, params);
    res.set_content(reinterpret_cast<char*>(buf.data()), buf.size(), "image/jpeg");
  });
  
  // GET /video3 - Kamera 3 Akisi
  svr.Get("/video3", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    cv::Mat frameCopy;
    {
      std::lock_guard<std::mutex> lock(frameMutex3);
      if (currentFrame3.empty()) { res.status = 503; res.set_content("No frame 3", "text/plain"); return; }
      currentFrame3.copyTo(frameCopy);
    }
    std::vector<uchar> buf;
    std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 80};
    cv::imencode(".jpg", frameCopy, buf, params);
    res.set_content(reinterpret_cast<char*>(buf.data()), buf.size(), "image/jpeg");
  });

  // GET /video4 - Kamera 4 Akisi
  svr.Get("/video4", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    cv::Mat frameCopy;
    {
      std::lock_guard<std::mutex> lock(frameMutex4);
      if (currentFrame4.empty()) { res.status = 503; res.set_content("No frame 4", "text/plain"); return; }
      currentFrame4.copyTo(frameCopy);
    }
    std::vector<uchar> buf;
    std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 80};
    cv::imencode(".jpg", frameCopy, buf, params);
    res.set_content(reinterpret_cast<char*>(buf.data()), buf.size(), "image/jpeg");
  });

  // GET /frame1 (veya /frame)
  auto frameHandler1 = [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    cv::Mat frameCopy;
    {
      std::lock_guard<std::mutex> lock(frameMutex1);
      if (currentFrame1.empty()) { res.status = 503; res.set_content("No frame 1", "text/plain"); return; }
      currentFrame1.copyTo(frameCopy);
    }
    std::vector<uchar> buf;
    cv::imencode(".jpg", frameCopy, buf);
    res.set_content(reinterpret_cast<char*>(buf.data()), buf.size(), "image/jpeg");
  };
  svr.Get("/frame", frameHandler1);
  svr.Get("/frame1", frameHandler1);

  // GET /frame2
  svr.Get("/frame2", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    cv::Mat frameCopy;
    {
      std::lock_guard<std::mutex> lock(frameMutex2);
      if (currentFrame2.empty()) { res.status = 503; res.set_content("No frame 2", "text/plain"); return; }
      currentFrame2.copyTo(frameCopy);
    }
    std::vector<uchar> buf;
    cv::imencode(".jpg", frameCopy, buf);
    res.set_content(reinterpret_cast<char*>(buf.data()), buf.size(), "image/jpeg");
  });
  
  // GET /roi1 - Kamera 1 ROI (veya /roi)
  auto roiHandler1 = [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    auto settings = db.getSettings();
    res.set_content("{\"roi\": \"" + settings.roi1 + "\"}", "application/json"); 
  };
  svr.Get("/roi", roiHandler1);
  svr.Get("/roi1", roiHandler1);

  // GET /roi2 - Kamera 2 ROI
  svr.Get("/roi2", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    auto settings = db.getSettings();
    res.set_content("{\"roi\": \"" + settings.roi2 + "\"}", "application/json");
  });

  // GET /roi3 - Kamera 3 ROI
  svr.Get("/roi3", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    auto settings = db.getSettings();
    res.set_content("{\"roi\": \"" + settings.roi3 + "\"}", "application/json");
  });

  // GET /roi4 - Kamera 4 ROI
  svr.Get("/roi4", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    auto settings = db.getSettings();
    res.set_content("{\"roi\": \"" + settings.roi4 + "\"}", "application/json");
  });
  
  // Helper macro for Admin check
  #define REQUIRE_ADMIN(req, res) \
    if (!isAdmin(req, db)) { \
      res.status = 403; \
      res.set_content("{\"success\": false, \"error\": \"Yetkisiz islem (Admin gerekli)\"}", "application/json"); \
      return; \
    }

  // POST /roi1 - Kamera 1 ROI Guncelle
  auto postRoiHandler1 = [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    REQUIRE_ADMIN(req, res); 

    int x1 = getJsonInt(req.body, "x1");
    int y1 = getJsonInt(req.body, "y1");
    int x2 = getJsonInt(req.body, "x2");
    int y2 = getJsonInt(req.body, "y2");
    if (x1 >= 0 && y1 >= 0 && x2 > x1 && y2 > y1) {
      std::string roiStr = std::to_string(x1) + "," + std::to_string(y1) + "," + std::to_string(x2) + "," + std::to_string(y2);
      auto settings = db.getSettings();
      settings.roi1 = roiStr;
      db.updateSettings(settings);
      if (roiManager1) roiManager1->setROI(roiStr);
      res.set_content("{\"success\": true, \"roi\": \"" + roiStr + "\"}", "application/json");
    } else {
      res.status = 400;
      res.set_content("{\"success\": false}", "application/json");
    }
  };
  svr.Post("/roi", postRoiHandler1);
  svr.Post("/roi1", postRoiHandler1);

  // POST /roi2
  svr.Post("/roi2", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    REQUIRE_ADMIN(req, res);

    int x1 = getJsonInt(req.body, "x1");
    int y1 = getJsonInt(req.body, "y1");
    int x2 = getJsonInt(req.body, "x2");
    int y2 = getJsonInt(req.body, "y2");
    if (x1 >= 0 && y1 >= 0 && x2 > x1 && y2 > y1) {
      std::string roiStr = std::to_string(x1) + "," + std::to_string(y1) + "," + std::to_string(x2) + "," + std::to_string(y2);
      auto settings = db.getSettings();
      settings.roi2 = roiStr;
      db.updateSettings(settings);
      if (roiManager2) roiManager2->setROI(roiStr);
      res.set_content("{\"success\": true, \"roi\": \"" + roiStr + "\"}", "application/json");
    } else {
      res.status = 400;
      res.set_content("{\"success\": false}", "application/json");
    }
  });
  
  // POST /roi3
  svr.Post("/roi3", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    REQUIRE_ADMIN(req, res);

    int x1 = getJsonInt(req.body, "x1");
    int y1 = getJsonInt(req.body, "y1");
    int x2 = getJsonInt(req.body, "x2");
    int y2 = getJsonInt(req.body, "y2");
    if (x1 >= 0 && y1 >= 0 && x2 > x1 && y2 > y1) {
      std::string roiStr = std::to_string(x1) + "," + std::to_string(y1) + "," + std::to_string(x2) + "," + std::to_string(y2);
      auto settings = db.getSettings();
      settings.roi3 = roiStr;
      db.updateSettings(settings);
      if (roiManager3) roiManager3->setROI(roiStr);
      res.set_content("{\"success\": true, \"roi\": \"" + roiStr + "\"}", "application/json");
    } else {
      res.status = 400;
      res.set_content("{\"success\": false}", "application/json");
    }
  });

  // POST /roi4
  svr.Post("/roi4", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    REQUIRE_ADMIN(req, res);

    int x1 = getJsonInt(req.body, "x1");
    int y1 = getJsonInt(req.body, "y1");
    int x2 = getJsonInt(req.body, "x2");
    int y2 = getJsonInt(req.body, "y2");
    if (x1 >= 0 && y1 >= 0 && x2 > x1 && y2 > y1) {
      std::string roiStr = std::to_string(x1) + "," + std::to_string(y1) + "," + std::to_string(x2) + "," + std::to_string(y2);
      auto settings = db.getSettings();
      settings.roi4 = roiStr;
      db.updateSettings(settings);
      if (roiManager4) roiManager4->setROI(roiStr);
      res.set_content("{\"success\": true, \"roi\": \"" + roiStr + "\"}", "application/json");
    } else {
      res.status = 400;
      res.set_content("{\"success\": false}", "application/json");
    }
  });
  
  // GET /plates - Son okunan plakalar
  svr.Get("/plates", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    
    // Son 20 plaka kaydını getir
    auto logs = db.getLogs(20);
    
    std::ostringstream json;
    json << "{\"plates\": [";
    for (size_t i = 0; i < logs.size(); i++) {
      json << "{\"plaka\": \"" << logs[i].plaka << "\", ";
      json << "\"ulke\": \"" << logs[i].ulke << "\", ";
      json << "\"durum\": \"" << logs[i].durum << "\", ";
      json << "\"tarih\": \"" << logs[i].tarih << "\", ";
      json << "\"kamera\": " << logs[i].kamera << "}";
      if (i < logs.size() - 1) json << ", ";
    }
    json << "]}";
    
    res.set_content(json.str(), "application/json");
  });

  // POST /members
  svr.Post("/members", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    REQUIRE_ADMIN(req, res);
    
    std::string plaka = getJsonString(req.body, "plaka");
    std::string keyStr = getJsonString(req.body, "key");
    std::string typeStr = getJsonString(req.body, "type");
    std::string statusStr = getJsonString(req.body, "status");
    std::string startDate = getJsonString(req.body, "startdate");
    std::string endDate = getJsonString(req.body, "enddate");

    if (plaka.empty()) {
      res.status = 400;
      res.set_content("{\"success\": false, \"error\": \"plaka gerekli\"}", "application/json");
      return;
    }

    bool success = false;
    if (keyStr == "0") {
      // EKLE
      int type = (typeStr == "1") ? 1 : 0;
      int status = (statusStr == "0") ? 0 : 1;
      success = db.addToListFull(plaka, type, status, startDate, endDate);
      if (success) {
        std::cout << "[HTTP] Listeye eklendi: " << plaka << " (type=" << type
                  << ", status=" << status << ", start=" << startDate
                  << ", end=" << endDate << ")" << std::endl;
      }
    } else if (keyStr == "1") {
      // SIL
      success = db.removeFromList(plaka);
      if (success) {
        std::cout << "[HTTP] Listeden silindi: " << plaka << std::endl;
      }
    } else {
      res.status = 400;
      res.set_content("{\"success\": false, \"error\": \"key 0 veya 1 olmali\"}", "application/json");
      return;
    }

    res.set_content(success ? "{\"success\": true}" : "{\"success\": false}", "application/json");
  });

  // GET /members - Listeyi getir
  svr.Get("/members", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;

    auto list = db.getListFull();

    std::ostringstream json;
    json << "{\"members\": [";
    for (size_t i = 0; i < list.size(); i++) {
      json << "{\"plaka\": \"" << list[i].plaka << "\", ";
      json << "\"type\": " << list[i].type << ", ";
      json << "\"status\": " << list[i].status << ", ";
      json << "\"startdate\": \"" << list[i].startDate << "\", ";
      json << "\"enddate\": \"" << list[i].endDate << "\"}";
      if (i < list.size() - 1)
        json << ", ";
    }
    json << "], \"toplam\": " << list.size() << "}";

    res.set_content(json.str(), "application/json");
  });

  // GET /settings - Mevcut ayarlari getir
  svr.Get("/settings", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;

    auto settings = db.getSettings();

    // Misafir kullanicilar kamera URL'lerindeki kullanici adi/sifreyi goremez
    if (!isAdmin(req, db)) {
      for (std::string* cam : {&settings.camera1, &settings.camera2, &settings.camera3, &settings.camera4}) {
        *cam = maskUrlCredentials(*cam);
      }
    }

    std::ostringstream json;
    json << "{";
    // Genel Ayarlar
    json << "\"ulkeler\": \"" << (settings.ulkeler.empty() ? "all" : settings.ulkeler) << "\", ";
    json << "\"okuma_modu\": " << settings.okumaModu << ", ";
    json << "\"tekrar_okuma_suresi\": " << settings.tekrarOkumaSuresi << ", ";
    json << "\"max_logs\": " << settings.maxLogs << ", ";
    
    // Kamera 1 Ayarları
    json << "\"roi-1\": \"" << settings.roi1 << "\", ";
    json << "\"zoom_level-1\": " << settings.zoomLevel1 << ", ";
    json << "\"zoom_center-1\": \"" << settings.zoomCenter1 << "\", ";
    
    // Kamera 2 Ayarları
    json << "\"roi-2\": \"" << settings.roi2 << "\", ";
    json << "\"zoom_level-2\": " << settings.zoomLevel2 << ", ";
    json << "\"zoom_center-2\": \"" << settings.zoomCenter2 << "\", ";
    
    // Kamera 3 Ayarları
    json << "\"roi-3\": \"" << settings.roi3 << "\", ";
    json << "\"zoom_level-3\": " << settings.zoomLevel3 << ", ";
    json << "\"zoom_center-3\": \"" << settings.zoomCenter3 << "\", ";
    
    // Kamera 4 Ayarları
    json << "\"roi-4\": \"" << settings.roi4 << "\", ";
    json << "\"zoom_level-4\": " << settings.zoomLevel4 << ", ";
    json << "\"zoom_center-4\": \"" << settings.zoomCenter4 << "\", ";

    // Kamera URL'leri
    json << "\"camera1\": \"" << settings.camera1 << "\", ";
    json << "\"camera2\": \"" << settings.camera2 << "\", ";
    json << "\"camera3\": \"" << settings.camera3 << "\", ";
    json << "\"camera4\": \"" << settings.camera4 << "\", ";

    // Kamera Isimleri
    json << "\"cameraName1\": \"" << settings.cameraName1 << "\", ";
    json << "\"cameraName2\": \"" << settings.cameraName2 << "\", ";
    json << "\"cameraName3\": \"" << settings.cameraName3 << "\", ";
    json << "\"cameraName4\": \"" << settings.cameraName4 << "\", ";

    // Sifreler hicbir zaman API uzerinden dondurulmez (sadece guncellenebilir)
    json << "\"password_set\": true";
    
    json << "}";
    
    res.set_content(json.str(), "application/json");
  });

  // POST /settings - Ayarlari guncelle
  svr.Post("/settings", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res)) return;
    REQUIRE_ADMIN(req, res);

    std::string country = getJsonString(req.body, "ulkeler");
    int readmode = getJsonInt(req.body, "okuma_modu");
    int readtime = getJsonInt(req.body, "tekrar_okuma_suresi");
    int max_logs = getJsonInt(req.body, "max_logs");

    std::string cam1 = getJsonString(req.body, "camera1");
    std::string cam2 = getJsonString(req.body, "camera2");
    std::string cam3 = getJsonString(req.body, "camera3");
    std::string cam4 = getJsonString(req.body, "camera4");

    std::string camName1 = getJsonString(req.body, "cameraName1");
    std::string camName2 = getJsonString(req.body, "cameraName2");
    std::string camName3 = getJsonString(req.body, "cameraName3");
    std::string camName4 = getJsonString(req.body, "cameraName4");

    std::string adminPw = getJsonString(req.body, "admin_password");
    std::string guestPw = getJsonString(req.body, "guest_password");

    auto updateZoomSettings = [&](std::string suffix, double& settingsLevel, std::string& settingsCenter, ROIManager* roiManager) {
        std::string levelStr = getJsonString(req.body, "zoom_level" + suffix);
        std::string centerStr = getJsonString(req.body, "zoom_center" + suffix);
        bool localUpdated = false;

        if (!levelStr.empty()) {
            try {
                double zLevel = std::stod(levelStr);
                if (zLevel >= 1.0) {
                    settingsLevel = zLevel;
                    localUpdated = true;
                    if (roiManager) roiManager->setZoom(settingsLevel, roiManager->getZoomCenter());
                }
            } catch (...) {}
        }
        if (!centerStr.empty()) {
            if (centerStr.find(',') != std::string::npos) {
                settingsCenter = centerStr;
                localUpdated = true;
                int zx = 0, zy = 0;
                try {
                    size_t c = centerStr.find(',');
                    zx = std::stoi(centerStr.substr(0, c));
                    zy = std::stoi(centerStr.substr(c+1));
                    if (roiManager) roiManager->setZoom(roiManager->getZoomLevel(), cv::Point(zx, zy));
                } catch (...) {}
            }
        }
        return localUpdated;
    };

    auto settings = db.getSettings();
    bool updated = false;

    if (!country.empty()) { settings.ulkeler = (country == "all" || country == "ALL") ? "" : country; updated = true; }
    if (readmode >= 0) { settings.okumaModu = (readmode == 1) ? 1 : 0; updated = true; }
    if (readtime >= 0) { settings.tekrarOkumaSuresi = readtime; updated = true; }
    if (max_logs >= 5) { settings.maxLogs = max_logs; updated = true; }

    if (!cam1.empty()) { settings.camera1 = cam1; updated = true; }
    if (!cam2.empty()) { settings.camera2 = cam2; updated = true; }
    if (!cam3.empty()) { settings.camera3 = cam3; updated = true; }
    if (!cam4.empty()) { settings.camera4 = cam4; updated = true; }

    if (!camName1.empty()) { settings.cameraName1 = camName1; updated = true; }
    if (!camName2.empty()) { settings.cameraName2 = camName2; updated = true; }
    if (!camName3.empty()) { settings.cameraName3 = camName3; updated = true; }
    if (!camName4.empty()) { settings.cameraName4 = camName4; updated = true; }

    if (!adminPw.empty()) { settings.adminPassword = adminPw; updated = true; }
    if (!guestPw.empty()) { settings.guestPassword = guestPw; updated = true; }

    if (updateZoomSettings("-1", settings.zoomLevel1, settings.zoomCenter1, roiManager1)) updated = true;
    if (updateZoomSettings("-2", settings.zoomLevel2, settings.zoomCenter2, roiManager2)) updated = true;
    if (updateZoomSettings("-3", settings.zoomLevel3, settings.zoomCenter3, roiManager3)) updated = true;
    if (updateZoomSettings("-4", settings.zoomLevel4, settings.zoomCenter4, roiManager4)) updated = true;

    if (updated) {
      if (db.updateSettings(settings)) {
        res.set_content("{\"success\": true}", "application/json");
      } else {
        res.status = 500;
        res.set_content("{\"success\": false}", "application/json");
      }
    } else {
      res.status = 400;
      res.set_content("{\"success\": false}", "application/json");
    }
  });

  // GET /logs - Gonderilmemis loglari getir ve isaretle
  svr.Get("/logs", [this, &checkAuth](const httplib::Request &req, httplib::Response &res) {
    if (!checkAuth(req, res))
      return;

    std::vector<LogEntry> logs = db.getUnsentLogs();

    std::ostringstream json;
    json << "{\"logs\": [";
    std::vector<int> ids;
    for (size_t i = 0; i < logs.size(); i++) {
      const LogEntry &log = logs[i];
      ids.push_back(log.id);

      json << "{";
      json << "\"id\": " << log.id << ", ";
      json << "\"plaka\": \"" << log.plaka << "\", ";
      json << "\"ulke\": \"" << log.ulke << "\", ";
      json << "\"durum\": \"" << log.durum << "\", ";
      json << "\"tarih\": \"" << log.tarih << "\", ";
      json << "\"resim1\": \"" << fileToBase64(log.resimYolu1) << "\", ";
      json << "\"resim2\": \"" << fileToBase64(log.resimYolu2) << "\"";
      json << "}";

      if (i < logs.size() - 1)
        json << ", ";
    }
    json << "], \"toplam\": " << logs.size() << "}";

    if (!ids.empty()) {
      db.markLogsAsSent(ids);
      std::cout << "[HTTP] " << ids.size()
                << " log gonderildi olarak isaretlendi." << std::endl;
    }

    res.set_content(json.str(), "application/json");
  });

  svr.listen("0.0.0.0", port);
}
