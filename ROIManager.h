#ifndef ROI_MANAGER_H
#define ROI_MANAGER_H

#include "Common.h"
#include <functional>
#include <string>

class ROIManager {
public:
  ROIManager();

  // ROI işlemleri
  void kaydet(); // Callback çalıştırır
  void setROI(const std::string &roiStr);
  void setSaveCallback(std::function<void(std::string)> callback);
  void sil(); // Callback ile boş kaydeder

  // Draft işlemleri
  void taslakKaydet();
  void taslakIptal();

  cv::Rect hesapla(int frameWidth, int frameHeight);

  // Mouse callback wrapper (statik olmasi gerekir, ama instance pointer alir)
  static void mouseCallback(int event, int x, int y, int flags, void *userdata);

  // Getter'lar
  bool isTanimli() { return roiTanimli; }
  bool isSeciliyor() { return roiSeciliyor; }
  bool hasTaslak() { return taslakVar; }
  cv::Rect getROI() { return activeROI; }
  cv::Rect getTaslakROI() { return taslakROI; }

  // Ölçek ayarları
  void setOlcek(double x, double y) {
    olcekX = x;
    olcekY = y;
  }

  // Zoom Ayarlari
  double getZoomLevel() { return zoomLevel; }
  cv::Point getZoomCenter() { return zoomCenter; }
  void setZoom(double level, cv::Point center) {
      zoomLevel = level;
      zoomCenter = center;
  }
  void setZoomSaveCallback(std::function<void(double, cv::Point)> callback);
  void kaydetZoom();
  
  // Buton Dikdörtgenleri
  static const cv::Rect btnKaydetRect;
  static const cv::Rect btnIptalRect;

private:
  cv::Rect activeROI;
  cv::Rect taslakROI;
  cv::Point roiBaslangic;
  bool roiSeciliyor;
  bool roiTanimli;
  bool taslakVar;
  double olcekX;
  double olcekY;
  std::function<void(std::string)> saveCallback;
  
  // Zoom
  double zoomLevel;
  cv::Point zoomCenter;
  std::function<void(double, cv::Point)> zoomSaveCallback;
};

#endif // ROI_MANAGER_H
