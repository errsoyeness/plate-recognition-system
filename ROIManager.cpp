#include "ROIManager.h"

#include "ROIManager.h"

// Buton tanımları (Bunlar global/static kalabilir)
const cv::Rect ROIManager::btnKaydetRect(795, 600, 130, 40);
const cv::Rect ROIManager::btnIptalRect(945, 600, 130, 40);

ROIManager::ROIManager() 
    : activeROI(0, 0, 0, 0),
      taslakROI(0, 0, 0, 0),
      roiBaslangic(-1, -1),
      roiSeciliyor(false),
      roiTanimli(false),
      taslakVar(false),
      olcekX(1.0),
      olcekY(1.0),
      saveCallback(nullptr),
      zoomLevel(1.0),
      zoomCenter(0, 0),
      zoomSaveCallback(nullptr) 
{
}

void ROIManager::setSaveCallback(std::function<void(std::string)> callback) {
  saveCallback = callback;
}

void ROIManager::setZoomSaveCallback(std::function<void(double, cv::Point)> callback) {
    zoomSaveCallback = callback;
}

void ROIManager::kaydetZoom() {
    if (zoomSaveCallback) {
        zoomSaveCallback(zoomLevel, zoomCenter);
        // std::cout << "[ZOOM] Zoom ayarlari kaydediliyor..." << std::endl;
    }
}

void ROIManager::setROI(const std::string &roiStr) {
  if (roiStr.empty()) {
    roiTanimli = false;
    activeROI = cv::Rect(0, 0, 0, 0);
    return;
  }
  std::istringstream ss(roiStr);
  int x, y, w, h;
  char c1, c2, c3;
  if (ss >> x >> c1 >> y >> c2 >> w >> c3 >> h) {
    if (w > 0 && h > 0) {
      activeROI = cv::Rect(x, y, w, h);
      roiTanimli = true;
      taslakVar = false;
    }
  }
}

void ROIManager::kaydet() {
  if (saveCallback && roiTanimli) {
    std::stringstream ss;
    ss << activeROI.x << "," << activeROI.y << "/" << activeROI.width << ","
       << activeROI.height;
    saveCallback(ss.str());
    std::cout << "[ROI] Ayarlar veritabanina kaydediliyor..." << std::endl;
  } else {
    std::cout << "[ROI] Kayit basarisiz: Callback yok veya ROI tanimsiz."
              << std::endl;
  }
}

void ROIManager::sil() {
  roiTanimli = false;
  taslakVar = false;
  activeROI = cv::Rect(0, 0, 0, 0);
  if (saveCallback) {
    saveCallback(""); // Boş string gönder
  }
  std::cout << "[ROI] Parametreler silindi." << std::endl;
}

void ROIManager::taslakKaydet() {
  if (taslakVar) {
    activeROI = taslakROI;
    roiTanimli = true;
    taslakVar = false;
    kaydet(); // Dosyaya yaz
    std::cout << "[ROI] Taslak kaydedildi ve aktif edildi." << std::endl;
  }
}

void ROIManager::taslakIptal() {
  taslakVar = false;
  taslakROI = cv::Rect(0, 0, 0, 0);
  std::cout << "[ROI] Taslak iptal edildi. Eski ROI kullaniliyor." << std::endl;
}

cv::Rect ROIManager::hesapla(int frameWidth, int frameHeight) {
  if (roiTanimli) {
    return activeROI;
  }
  return cv::Rect(0, 0, frameWidth, frameHeight);
}

void ROIManager::mouseCallback(int event, int x, int y, int flags,
                               void *userdata) {
  ROIManager* manager = static_cast<ROIManager*>(userdata);
  if (!manager) return;
  
  // Instance uzerinden erisim
  if (event == cv::EVENT_LBUTTONDOWN) {
    // std::cout << "[DEBUG] Click at: (" << x << ", " << y << ")" << std::endl;
  }

  // 1. Durum: Butonlara tıklama kontrolü (Sadece taslak varsa)
  if (manager->taslakVar && event == cv::EVENT_LBUTTONDOWN) {
    if (btnKaydetRect.contains(cv::Point(x, y))) {
      manager->taslakKaydet();
      return;
    } else if (btnIptalRect.contains(cv::Point(x, y))) {
      manager->taslakIptal();
      return;
    }
  }

  // 2. Durum: Kamera alanında ROI çizimi
  if (x < 780) {
    int kameraX = (int)(x * manager->olcekX);
    int kameraY = (int)(y * manager->olcekY);

    if (event == cv::EVENT_LBUTTONDOWN) {
      manager->roiBaslangic = cv::Point(kameraX, kameraY);
      manager->roiSeciliyor = true;
    } else if (event == cv::EVENT_MOUSEMOVE && manager->roiSeciliyor) {
      int w = kameraX - manager->roiBaslangic.x;
      int h = kameraY - manager->roiBaslangic.y;
      if (w > 0 && h > 0) {
        manager->taslakROI = cv::Rect(manager->roiBaslangic.x, manager->roiBaslangic.y, w, h);
        manager->taslakVar = true; 
      }
    } else if (event == cv::EVENT_LBUTTONUP && manager->roiSeciliyor) {
      manager->roiSeciliyor = false;
      int w = kameraX - manager->roiBaslangic.x;
      int h = kameraY - manager->roiBaslangic.y;
      if (w > 20 && h > 20) {
        manager->taslakROI = cv::Rect(manager->roiBaslangic.x, manager->roiBaslangic.y, w, h);
        manager->taslakVar = true;
        std::cout << "[ROI] Taslak cizildi. KAYDET veya VAZGEC seciniz."
                  << std::endl;
      } else {
        manager->taslakVar = false;
        std::cout << "[ROI] Bolge cok kucuk!" << std::endl;
      }
    }
  }
}
