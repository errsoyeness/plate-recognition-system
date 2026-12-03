#ifndef UI_MANAGER_H
#define UI_MANAGER_H

#include "Common.h"
#include "ROIManager.h"

class UIManager {
public:
  UIManager();

  // Bölünmüş ekran oluştur
  cv::Mat bolunmusEkranOlustur(const cv::Mat &kameraGoruntu,
                               const std::deque<PlakaInfo> &plakalar,
                               const std::vector<cv::Rect> &adaylar,
                               bool debugMode);

private:
  int genislik;
  int yukseklik;
  int sagPanelGenislik;
};

#endif // UI_MANAGER_H
