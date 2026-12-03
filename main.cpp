#define NOMINMAX
#include "Common.h"
#include "DatabaseManager.h"
#include "HttpServer.h"
#include "PlateDetector.h"
#include "ROIManager.h"
#include "VotingSystem.h" // [YENI]
#include "LogQueue.h"   // [YENI] Explicit include
#include "CameraStream.h" // [YENI] Threaded Capture


// Debug modu
bool DEBUG_MODE = true;

// RTSP Linkleri artik veritabanindan okunuyor
// const std::string RTSP_URL_1 = ...

// Plaka geçmişi
std::deque<PlakaInfo> plakaGecmisi;
const int MAX_PLAKA_GECMISI = 10;

int main(int argc, char **argv) {
    // Force RTSP to use TCP globally to prevent packet loss / artifacting
    _putenv_s("OPENCV_FFMPEG_CAPTURE_OPTIONS", "rtsp_transport;tcp");
    // Suppress FFmpeg/OpenCV warnings (h264 errors during startup)
    _putenv_s("OPENCV_LOG_LEVEL", "ERROR");

  std::cout << "========================================" << std::endl;
  std::cout << "   PLAKA TANIMA SISTEMI v2.5" << std::endl;
  std::cout << "========================================" << std::endl;

  // 1. Veritabanı başlatma
  DatabaseManager dbManager("ocr.db");
  if (!dbManager.init()) {
    std::cerr << "HATA: Veritabani baslatilamadi!" << std::endl;
    return -1;
  }

  // 2. Siniflari Baslat (HEADLESS MOD)
  PlateDetector plateDetector;
  VotingSystem votingSystem1; // Kamera 1 icin
  VotingSystem votingSystem2; // Kamera 2 icin
  VotingSystem votingSystem3; // Kamera 3 icin
  VotingSystem votingSystem4; // Kamera 4 icin
  
  ROIManager roiManager1;
  ROIManager roiManager2;
  ROIManager roiManager3; // Kamera 3 (simdilik placeholder)
  ROIManager roiManager4; // Kamera 4 (simdilik placeholder)

  std::cout << "[HEADLESS] GUI devre disi. Web uzerinden erisim: http://localhost:3461/" << std::endl;

  // ---------------- MIGRATION & SETUP ----------------
  auto settings = dbManager.getSettings();

  // param.txt Migration (Eski kod, kalabilir)
  std::ifstream paramFile("param.txt");
  if (paramFile.good()) {
    std::cout << "[MIGRATION] param.txt bulundu, veritabanina tasiniyor..." << std::endl;
    std::string line1, line2;
    std::getline(paramFile, line1);
    std::getline(paramFile, line2);
    paramFile.close();
    if (!line1.empty() && line1.back() == '\r') line1.pop_back();
    if (!line2.empty() && line2.back() == '\r') line2.pop_back();
    settings.roi1 = line1;
    settings.ulkeler = line2;
    dbManager.updateSettings(settings);
    std::remove("param.txt");
  }

  // ROI Manager 1 Setup
  roiManager1.setROI(settings.roi1);
  roiManager1.setSaveCallback([&](std::string roiStr) {
    auto s = dbManager.getSettings();
    s.roi1 = roiStr;
    dbManager.updateSettings(s);
  });
  
  // Zoom Manager 1 Setup
  {
      int zx = 0, zy = 0;
      size_t commaPos = settings.zoomCenter1.find(',');
      if (commaPos != std::string::npos) {
          try {
              zx = std::stoi(settings.zoomCenter1.substr(0, commaPos));
              zy = std::stoi(settings.zoomCenter1.substr(commaPos + 1));
          } catch (...) {}
      }
      roiManager1.setZoom(settings.zoomLevel1, cv::Point(zx, zy));
      roiManager1.setZoomSaveCallback([&](double level, cv::Point center) {
          auto s = dbManager.getSettings();
          s.zoomLevel1 = level;
          s.zoomCenter1 = std::to_string(center.x) + "," + std::to_string(center.y);
          dbManager.updateSettings(s);
      });
  }

  // ROI Manager 2 Setup
  roiManager2.setROI(settings.roi2);
  roiManager2.setSaveCallback([&](std::string roiStr) {
    auto s = dbManager.getSettings();
    s.roi2 = roiStr;
    dbManager.updateSettings(s);
  });

  // Zoom Manager 2 Setup
  {
      int zx = 0, zy = 0;
      size_t commaPos = settings.zoomCenter2.find(',');
      if (commaPos != std::string::npos) {
          try {
              zx = std::stoi(settings.zoomCenter2.substr(0, commaPos));
              zy = std::stoi(settings.zoomCenter2.substr(commaPos + 1));
          } catch (...) {}
      }
      roiManager2.setZoom(settings.zoomLevel2, cv::Point(zx, zy));
      roiManager2.setZoomSaveCallback([&](double level, cv::Point center) {
          auto s = dbManager.getSettings();
          s.zoomLevel2 = level;
          s.zoomCenter2 = std::to_string(center.x) + "," + std::to_string(center.y);
          dbManager.updateSettings(s);
      });
  }

  // ROI Manager 3 Setup (Placeholder)
  roiManager3.setROI(settings.roi3);
  roiManager3.setSaveCallback([&](std::string roiStr) {
    auto s = dbManager.getSettings();
    s.roi3 = roiStr;
    dbManager.updateSettings(s);
  });
  {
      int zx = 0, zy = 0;
      size_t commaPos = settings.zoomCenter3.find(',');
      if (commaPos != std::string::npos) {
          try { zx = std::stoi(settings.zoomCenter3.substr(0, commaPos)); zy = std::stoi(settings.zoomCenter3.substr(commaPos + 1)); } catch (...) {}
      }
      roiManager3.setZoom(settings.zoomLevel3, cv::Point(zx, zy));
      roiManager3.setZoomSaveCallback([&](double level, cv::Point center) {
          auto s = dbManager.getSettings();
          s.zoomLevel3 = level;
          s.zoomCenter3 = std::to_string(center.x) + "," + std::to_string(center.y);
          dbManager.updateSettings(s);
      });
  }

  // ROI Manager 4 Setup (Placeholder)
  roiManager4.setROI(settings.roi4);
  roiManager4.setSaveCallback([&](std::string roiStr) {
    auto s = dbManager.getSettings();
    s.roi4 = roiStr;
    dbManager.updateSettings(s);
  });
  {
      int zx = 0, zy = 0;
      size_t commaPos = settings.zoomCenter4.find(',');
      if (commaPos != std::string::npos) {
          try { zx = std::stoi(settings.zoomCenter4.substr(0, commaPos)); zy = std::stoi(settings.zoomCenter4.substr(commaPos + 1)); } catch (...) {}
      }
      roiManager4.setZoom(settings.zoomLevel4, cv::Point(zx, zy));
      roiManager4.setZoomSaveCallback([&](double level, cv::Point center) {
          auto s = dbManager.getSettings();
          s.zoomLevel4 = level;
          s.zoomCenter4 = std::to_string(center.x) + "," + std::to_string(center.y);
          dbManager.updateSettings(s);
      });
  }

  // HTTP Server (Pass ROI Managers for 4 cameras)
  HttpServer httpServer(3461, dbManager, &roiManager1, &roiManager2, &roiManager3, &roiManager4);
  httpServer.start();

  // Logging
  LogQueue logQueue;
  std::thread workerThread([&logQueue, &dbManager]() {
      LogTask task;
      while (logQueue.pop(task)) {
          std::string resimYolu1 = "plaka_resimleri/" + task.timestamp + "_" + task.plaka + "_full.jpg";
          std::string resimYolu2 = "plaka_resimleri/" + task.timestamp + "_" + task.plaka + "_plate.jpg";
          if (!task.fullImage.empty()) cv::imwrite(resimYolu1, task.fullImage);
          if (!task.plateImage.empty()) cv::imwrite(resimYolu2, task.plateImage);
          dbManager.logPlate(task.plaka, task.ulke, task.durum, resimYolu1, resimYolu2, task.kamera);
      }
  });

  // Ülke Filtresi
  std::vector<std::string> izinliUlkeler;
  {
    std::stringstream ss(settings.ulkeler);
    std::string segment;
    while (std::getline(ss, segment, ',')) {
      if (!segment.empty()) izinliUlkeler.push_back(segment);
    }
  }

  // 3. KAMERA SETUP & LOOP (THREADED)
  CameraStream cam1(1);
  CameraStream cam2(2);
  CameraStream cam3(3);
  CameraStream cam4(4);
  
  // Kamera 1: RTSP (DB'den veya Fallback)
  // Kamera 1: RTSP (DB'den veya Fallback)
  if (!settings.camera1.empty()) cam1.connect(settings.camera1);
  else cam1.connect(0); // USB fallback

  // Kamera 2: RTSP
  if (!settings.camera2.empty()) cam2.connect(settings.camera2);
  else cam2.connect(1);

  // Kamera 3: RTSP
  if (!settings.camera3.empty()) cam3.connect(settings.camera3);

  // Kamera 4: RTSP
  if (!settings.camera4.empty()) cam4.connect(settings.camera4);

  cv::Mat frame1, frame2, frame3, frame4;
  long long lastId1 = -1, lastId2 = -1, lastId3 = -1, lastId4 = -1;
  int sayac = 0;
  std::map<std::string, std::chrono::steady_clock::time_point> lastReadTimes;
  
  std::cout << "Sistem baslatildi. 4 kamera modu aktif." << std::endl;

  while (true) {
    bool frame1Ready = false;
    bool frame2Ready = false;
    // frame3Ready ve 4Ready simdilik kullanilmiyor ama eklenebilir

    // --- KAMERA 1 ISLEME ---
    if (cam1.getFrame(frame1, lastId1) && !frame1.empty()) {
        { // Block scope for frame1 processing
            frame1Ready = true;

            // 2. Zoom Uygula
            double zoomLevel = roiManager1.getZoomLevel();
            if (zoomLevel > 1.0) {
                int fw = frame1.cols; fw = (fw == 0) ? 1 : fw;
                int fh = frame1.rows; fh = (fh == 0) ? 1 : fh;
                int cropW = (int)(fw / zoomLevel); int cropH = (int)(fh / zoomLevel);
                cv::Point center = roiManager1.getZoomCenter();
                if (center.x == 0 && center.y == 0) center = cv::Point(fw / 2, fh / 2); // default center
                
                int x = center.x - cropW / 2;
                int y = center.y - cropH / 2;
                if (x < 0) x = 0; if (y < 0) y = 0;
                if (x + cropW > fw) x = fw - cropW;
                if (y + cropH > fh) y = fh - cropH;
                
                cv::Rect cropRect(x, y, cropW, cropH);
                cv::Mat zoomed;
                cv::resize(frame1(cropRect), zoomed, cv::Size(fw, fh), 0, 0, cv::INTER_LANCZOS4);
                // Geliştirilmiş Keskinleştirme (Sharpen) - Zoom OCR kalitesi için
                if (zoomLevel >= 1.2) {
                    cv::Mat sharpened;
                    double sigma = 2.0 + (zoomLevel - 1.0); // Zoom artınca sigma da artar
                    cv::GaussianBlur(zoomed, sharpened, cv::Size(0, 0), sigma);
                    double alpha = 1.3 + (zoomLevel - 1.0) * 0.3; // Zoom artınca keskinleştirme de artar
                    cv::addWeighted(zoomed, alpha, sharpened, -(alpha - 1.0), 0, zoomed);
                }
                frame1 = zoomed;
                if (DEBUG_MODE) {
                    std::string zoomText = "ZOOM1: " + std::to_string(zoomLevel).substr(0, 3) + "x";
                    cv::putText(frame1, zoomText, cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
                }
            }

            // 3. Plaka Tespiti (Her frame)
            if (sayac % 1 == 0) {
                cv::Rect roi = roiManager1.hesapla(frame1.cols, frame1.rows);
                
                // ROI Cizimi (Gorsellestirme) - Web arayüzünden görüntüleniyor, burada kapatıldı
                // if (roiManager1.isTanimli()) cv::rectangle(frame1, roi, cv::Scalar(0, 255, 255), 2);

                cv::Mat kenar = plateDetector.onIsle(frame1); // ROI ile islemiyor mu? Hayir, detect icinde roi kullaniyor
                auto plakaBolgeleri = plateDetector.plakaBolgeleriBul(kenar, frame1, frame1.cols, frame1.rows, roi);
                
                for (const auto &bolge : plakaBolgeleri) {
                    cv::rectangle(frame1, bolge, cv::Scalar(255, 0, 0), 2);
                    cv::Mat plakaGoruntu = frame1(bolge);
                    std::string plakaRaw = plateDetector.ocrYap(plakaGoruntu);
                    std::string plaka = plateDetector.karakterDuzelt(plakaRaw);
                    
                    if (plateDetector.gecerliPlaka(plaka)) {
                        cv::rectangle(frame1, bolge, cv::Scalar(0, 255, 0), 2);
                        cv::putText(frame1, plaka, cv::Point(bolge.x, bolge.y - 10), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);
                        
                        VotingResult result = votingSystem1.addVote(plaka);
                        if (result.accepted) {
                            std::cout << "[CAM1 KABUL] " << result.plate << std::endl;
                            // LOGLAMA MANTIGI (Common)
                            bool logla = true; // SUREKLI OKU (User Request)
                            // if (settings.okumaModu == 1) { // Zamanli
                            //    auto now = std::chrono::steady_clock::now();
                            //    if (lastReadTimes.find(plaka) == lastReadTimes.end()) logla = true;
                            //    else if (std::chrono::duration_cast<std::chrono::seconds>(now - lastReadTimes[plaka]).count() >= settings.tekrarOkumaSuresi) logla = true;
                            // } else logla = true;

                            if (logla) {
                                PlakaInfo info = plateDetector.ulkeTespitEt(result.plate);
                                if (UlkeFiltresiniGec(info.sembol, izinliUlkeler)) {
                                    // if (settings.okumaModu == 1) lastReadTimes[plaka] = std::chrono::steady_clock::now();
                                    
                                    LogTask task;
                                    task.plaka = result.plate;
                                    task.ulke = info.sembol;
                                    task.durum = dbManager.canPass(result.plate) ? "1" : "0";
                                    
                                    auto now_sys = std::chrono::system_clock::now();
                                    std::time_t simdi = std::chrono::system_clock::to_time_t(now_sys);
                                    char tampon[80];
                                    std::strftime(tampon, 80, "%Y%m%d_%H%M%S", std::localtime(&simdi));
                                    task.timestamp = std::string(tampon);
                                    task.fullImage = frame1.clone();
                                    task.plateImage = plakaGoruntu.clone();
                                    task.kamera = 1; // Kamera 1'den okundu
                                    logQueue.push(task);
                                    
                                    plakaGecmisi.push_front(info);
                                    if (plakaGecmisi.size() > MAX_PLAKA_GECMISI) plakaGecmisi.pop_back();
                                    std::cout << "[CAM1 LOG] " << result.plate << std::endl;
                                    votingSystem1.reset();
                                }
                            }
                        }
                    } else {
                         // DEBUG: Log valid olmayan plaka okumalari
                         if (!plaka.empty()) { // sadece bos olmayanlari yaz
                             std::cout << "[DEBUG OCR FAIL] Raw: " << plakaRaw << " -> Corr: " << plaka << " (Len: " << plaka.length() << ")" << std::endl;
                         }
                    }
                }
            } // End Detect Cam1

        httpServer.setCurrentFrame1(frame1);
    } // End frame1 block
    } // End getFrame check

    // --- KAMERA 2 ISLEME ---
    if (cam2.getFrame(frame2, lastId2) && !frame2.empty()) {
        { // Block scope for frame2 processing
            frame2Ready = true;

            // Zoom Cam2
            double zoomLevel = roiManager2.getZoomLevel();
            if (zoomLevel > 1.0) {
                int fw = frame2.cols; fw = (fw == 0) ? 1 : fw;
                int fh = frame2.rows; fh = (fh == 0) ? 1 : fh;
                int cropW = (int)(fw / zoomLevel); int cropH = (int)(fh / zoomLevel);
                cv::Point center = roiManager2.getZoomCenter();
                if (center.x == 0 && center.y == 0) center = cv::Point(fw / 2, fh / 2);
                int x = std::max(0, std::min(center.x - cropW/2, fw - cropW));
                int y = std::max(0, std::min(center.y - cropH/2, fh - cropH));
                
                cv::Rect cropRect(x, y, cropW, cropH);
                cv::Mat zoomed;
                cv::resize(frame2(cropRect), zoomed, cv::Size(fw, fh), 0, 0, cv::INTER_LANCZOS4);
                // Geliştirilmiş Keskinleştirme (Sharpen) - Zoom OCR kalitesi için
                if (zoomLevel >= 1.2) {
                   cv::Mat sharpened;
                   double sigma = 2.0 + (zoomLevel - 1.0);
                   cv::GaussianBlur(zoomed, sharpened, cv::Size(0,0), sigma);
                   double alpha = 1.3 + (zoomLevel - 1.0) * 0.3;
                   cv::addWeighted(zoomed, alpha, sharpened, -(alpha - 1.0), 0, zoomed);
                }
                frame2 = zoomed;
                if(DEBUG_MODE) cv::putText(frame2, "ZOOM2: " + std::to_string(zoomLevel).substr(0, 3) + "x", cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
            }

             // Detect Cam2
            if (sayac % 5 == 0) {
                 cv::Rect roi = roiManager2.hesapla(frame2.cols, frame2.rows);
                 // ROI Cizimi - Web arayüzünden görüntüleniyor, burada kapatıldı
                 // if (roiManager2.isTanimli()) cv::rectangle(frame2, roi, cv::Scalar(0, 255, 255), 2);

                 cv::Mat kenar = plateDetector.onIsle(frame2);
                 auto plakaBolgeleri = plateDetector.plakaBolgeleriBul(kenar, frame2, frame2.cols, frame2.rows, roi);
                 
                 for (const auto &bolge : plakaBolgeleri) {
                    cv::rectangle(frame2, bolge, cv::Scalar(255, 0, 0), 2);
                    cv::Mat plakaGoruntu = frame2(bolge);
                    std::string plakaRaw = plateDetector.ocrYap(plakaGoruntu);
                    std::string plaka = plateDetector.karakterDuzelt(plakaRaw);
                    
                    // DEBUG LOGGING
                    if (!plaka.empty()) {
                        std::cout << "[OCR RAW] " << plakaRaw << " -> [CORR] " << plaka << std::endl;
                    }
                    
                    if (plateDetector.gecerliPlaka(plaka)) {
                        cv::rectangle(frame2, bolge, cv::Scalar(0, 255, 0), 2);
                        cv::putText(frame2, plaka, cv::Point(bolge.x, bolge.y - 10), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);
                        
                        VotingResult result = votingSystem2.addVote(plaka);
                        if (result.accepted) {
                            std::cout << "[CAM2 KABUL] " << result.plate << std::endl;
                            bool logla = false;
                             if (settings.okumaModu == 1) { 
                                auto now = std::chrono::steady_clock::now();
                                if (lastReadTimes.find(plaka) == lastReadTimes.end()) logla = true;
                                else if (std::chrono::duration_cast<std::chrono::seconds>(now - lastReadTimes[plaka]).count() >= settings.tekrarOkumaSuresi) logla = true;
                            } else logla = true;
                            
                            if (logla) {
                                PlakaInfo info = plateDetector.ulkeTespitEt(result.plate);
                                if (UlkeFiltresiniGec(info.sembol, izinliUlkeler)) {
                                    if (settings.okumaModu == 1) lastReadTimes[plaka] = std::chrono::steady_clock::now();
                                    LogTask task;
                                    task.plaka = result.plate;
                                    task.ulke = info.sembol;
                                    task.durum = dbManager.canPass(result.plate) ? "1" : "0";
                                    auto now_sys = std::chrono::system_clock::now();
                                    std::time_t simdi = std::chrono::system_clock::to_time_t(now_sys);
                                    char tampon[80];
                                    std::strftime(tampon, 80, "%Y%m%d_%H%M%S", std::localtime(&simdi));
                                    task.timestamp = std::string(tampon);
                                    task.fullImage = frame2.clone();
                                    task.plateImage = plakaGoruntu.clone();
                                    task.kamera = 2; // Kamera 2'den okundu
                                    logQueue.push(task);
                                    plakaGecmisi.push_front(info);
                                    if (plakaGecmisi.size() > MAX_PLAKA_GECMISI) plakaGecmisi.pop_back();
                                    std::cout << "[CAM2 LOG] " << result.plate << std::endl;
                                    votingSystem2.reset();
                                }
                            }
                        }
                    }
                 }
            } // End Detect Cam2

        httpServer.setCurrentFrame2(frame2);
    } // End frame2 block
    } // End getFrame check

    // --- KAMERA 3 ISLEME ---
    if (cam3.getFrame(frame3, lastId3) && !frame3.empty()) {
        { // Block scope for frame3 processing
            // Zoom Cam3
            double zoomLevel = roiManager3.getZoomLevel();
            if (zoomLevel > 1.0) {
                int fw = frame3.cols; fw = (fw == 0) ? 1 : fw;
                int fh = frame3.rows; fh = (fh == 0) ? 1 : fh;
                int cropW = (int)(fw / zoomLevel); int cropH = (int)(fh / zoomLevel);
                cv::Point center = roiManager3.getZoomCenter();
                if (center.x == 0 && center.y == 0) center = cv::Point(fw / 2, fh / 2);
                int x = std::max(0, std::min(center.x - cropW/2, fw - cropW));
                int y = std::max(0, std::min(center.y - cropH/2, fh - cropH));
                cv::Rect cropRect(x, y, cropW, cropH);
                cv::Mat zoomed;
                cv::resize(frame3(cropRect), zoomed, cv::Size(fw, fh), 0, 0, cv::INTER_LANCZOS4);
                if (zoomLevel >= 1.2) {
                   cv::Mat sharpened;
                   double sigma = 2.0 + (zoomLevel - 1.0);
                   cv::GaussianBlur(zoomed, sharpened, cv::Size(0,0), sigma);
                   double alpha = 1.3 + (zoomLevel - 1.0) * 0.3;
                   cv::addWeighted(zoomed, alpha, sharpened, -(alpha - 1.0), 0, zoomed);
                }
                frame3 = zoomed;
                if(DEBUG_MODE) cv::putText(frame3, "ZOOM3: " + std::to_string(zoomLevel).substr(0, 3) + "x", cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
            }

             // Detect Cam3
            if (sayac % 5 == 0) {
                 cv::Rect roi = roiManager3.hesapla(frame3.cols, frame3.rows);
                 cv::Mat kenar = plateDetector.onIsle(frame3);
                 auto plakaBolgeleri = plateDetector.plakaBolgeleriBul(kenar, frame3, frame3.cols, frame3.rows, roi);
                 
                 for (const auto &bolge : plakaBolgeleri) {
                    cv::rectangle(frame3, bolge, cv::Scalar(255, 0, 0), 2);
                    cv::Mat plakaGoruntu = frame3(bolge);
                    std::string plakaRaw = plateDetector.ocrYap(plakaGoruntu);
                    std::string plaka = plateDetector.karakterDuzelt(plakaRaw);
                    
                    if (plateDetector.gecerliPlaka(plaka)) {
                        cv::rectangle(frame3, bolge, cv::Scalar(0, 255, 0), 2);
                        cv::putText(frame3, plaka, cv::Point(bolge.x, bolge.y - 10), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);
                        
                        VotingResult result = votingSystem3.addVote(plaka);
                        if (result.accepted) {
                            std::cout << "[CAM3 KABUL] " << result.plate << std::endl;
                            bool logla = false;
                             if (settings.okumaModu == 1) { 
                                auto now = std::chrono::steady_clock::now();
                                if (lastReadTimes.find(plaka) == lastReadTimes.end()) logla = true;
                                else if (std::chrono::duration_cast<std::chrono::seconds>(now - lastReadTimes[plaka]).count() >= settings.tekrarOkumaSuresi) logla = true;
                            } else logla = true;
                            
                            if (logla) {
                                PlakaInfo info = plateDetector.ulkeTespitEt(result.plate);
                                if (UlkeFiltresiniGec(info.sembol, izinliUlkeler)) {
                                    if (settings.okumaModu == 1) lastReadTimes[plaka] = std::chrono::steady_clock::now();
                                    LogTask task;
                                    task.plaka = result.plate;
                                    task.ulke = info.sembol;
                                    task.durum = dbManager.canPass(result.plate) ? "1" : "0";
                                    auto now_sys = std::chrono::system_clock::now();
                                    std::time_t simdi = std::chrono::system_clock::to_time_t(now_sys);
                                    char tampon[80];
                                    std::strftime(tampon, 80, "%Y%m%d_%H%M%S", std::localtime(&simdi));
                                    task.timestamp = std::string(tampon);
                                    task.fullImage = frame3.clone();
                                    task.plateImage = plakaGoruntu.clone();
                                    task.kamera = 3; // Kamera 3
                                    logQueue.push(task);
                                    plakaGecmisi.push_front(info);
                                    if (plakaGecmisi.size() > MAX_PLAKA_GECMISI) plakaGecmisi.pop_back();
                                    std::cout << "[CAM3 LOG] " << result.plate << std::endl;
                                    votingSystem3.reset();
                                }
                            }
                        }
                    }
                 }
            } // End Detect Cam3

        httpServer.setCurrentFrame3(frame3);
    } // End frame3 block
    } // End getFrame check

    // --- KAMERA 4 ISLEME ---
    if (cam4.getFrame(frame4, lastId4) && !frame4.empty()) {
        { // Block scope for frame4 processing
            // Zoom Cam4
            double zoomLevel = roiManager4.getZoomLevel();
            if (zoomLevel > 1.0) {
                int fw = frame4.cols; fw = (fw == 0) ? 1 : fw;
                int fh = frame4.rows; fh = (fh == 0) ? 1 : fh;
                int cropW = (int)(fw / zoomLevel); int cropH = (int)(fh / zoomLevel);
                cv::Point center = roiManager4.getZoomCenter();
                if (center.x == 0 && center.y == 0) center = cv::Point(fw / 2, fh / 2);
                int x = std::max(0, std::min(center.x - cropW/2, fw - cropW));
                int y = std::max(0, std::min(center.y - cropH/2, fh - cropH));
                cv::Rect cropRect(x, y, cropW, cropH);
                cv::Mat zoomed;
                cv::resize(frame4(cropRect), zoomed, cv::Size(fw, fh), 0, 0, cv::INTER_LANCZOS4);
                if (zoomLevel >= 1.2) {
                   cv::Mat sharpened;
                   double sigma = 2.0 + (zoomLevel - 1.0);
                   cv::GaussianBlur(zoomed, sharpened, cv::Size(0,0), sigma);
                   double alpha = 1.3 + (zoomLevel - 1.0) * 0.3;
                   cv::addWeighted(zoomed, alpha, sharpened, -(alpha - 1.0), 0, zoomed);
                }
                frame4 = zoomed;
                if(DEBUG_MODE) cv::putText(frame4, "ZOOM4: " + std::to_string(zoomLevel).substr(0, 3) + "x", cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
            }

             // Detect Cam4
            if (sayac % 5 == 0) {
                 cv::Rect roi = roiManager4.hesapla(frame4.cols, frame4.rows);
                 cv::Mat kenar = plateDetector.onIsle(frame4);
                 auto plakaBolgeleri = plateDetector.plakaBolgeleriBul(kenar, frame4, frame4.cols, frame4.rows, roi);
                 
                 for (const auto &bolge : plakaBolgeleri) {
                    cv::rectangle(frame4, bolge, cv::Scalar(255, 0, 0), 2);
                    cv::Mat plakaGoruntu = frame4(bolge);
                    std::string plakaRaw = plateDetector.ocrYap(plakaGoruntu);
                    std::string plaka = plateDetector.karakterDuzelt(plakaRaw);
                    
                    if (plateDetector.gecerliPlaka(plaka)) {
                        cv::rectangle(frame4, bolge, cv::Scalar(0, 255, 0), 2);
                        cv::putText(frame4, plaka, cv::Point(bolge.x, bolge.y - 10), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);
                        
                        VotingResult result = votingSystem4.addVote(plaka);
                        if (result.accepted) {
                            std::cout << "[CAM4 KABUL] " << result.plate << std::endl;
                            bool logla = false;
                             if (settings.okumaModu == 1) { 
                                auto now = std::chrono::steady_clock::now();
                                if (lastReadTimes.find(plaka) == lastReadTimes.end()) logla = true;
                                else if (std::chrono::duration_cast<std::chrono::seconds>(now - lastReadTimes[plaka]).count() >= settings.tekrarOkumaSuresi) logla = true;
                            } else logla = true;
                            
                            if (logla) {
                                PlakaInfo info = plateDetector.ulkeTespitEt(result.plate);
                                if (UlkeFiltresiniGec(info.sembol, izinliUlkeler)) {
                                    if (settings.okumaModu == 1) lastReadTimes[plaka] = std::chrono::steady_clock::now();
                                    LogTask task;
                                    task.plaka = result.plate;
                                    task.ulke = info.sembol;
                                    task.durum = dbManager.canPass(result.plate) ? "1" : "0";
                                    auto now_sys = std::chrono::system_clock::now();
                                    std::time_t simdi = std::chrono::system_clock::to_time_t(now_sys);
                                    char tampon[80];
                                    std::strftime(tampon, 80, "%Y%m%d_%H%M%S", std::localtime(&simdi));
                                    task.timestamp = std::string(tampon);
                                    task.fullImage = frame4.clone();
                                    task.plateImage = plakaGoruntu.clone();
                                    task.kamera = 4; // Kamera 4
                                    logQueue.push(task);
                                    plakaGecmisi.push_front(info);
                                    if (plakaGecmisi.size() > MAX_PLAKA_GECMISI) plakaGecmisi.pop_back();
                                    std::cout << "[CAM4 LOG] " << result.plate << std::endl;
                                    votingSystem4.reset();
                                }
                            }
                        }
                    }
                 }
            } // End Detect Cam4

        httpServer.setCurrentFrame4(frame4);
    } // End frame4 block
    } // End getFrame check

    sayac++;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  
  // CameraStreams destruct automatically

  // HTTP Server durdur
  httpServer.stop();
  
  // Worker Thread durdur
  logQueue.stop();
  if (workerThread.joinable()) {
      workerThread.join();
  }

  std::cout << "Program sonlandi." << std::endl;
  return 0;
}