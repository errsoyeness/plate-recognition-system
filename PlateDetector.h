#ifndef PLATE_DETECTOR_H
#define PLATE_DETECTOR_H

#include "Common.h"
#include <opencv2/dnn.hpp>

class PlateDetector {
public:
  PlateDetector();

  // Görüntü ön işleme
  cv::Mat onIsle(const cv::Mat &goruntu);
  cv::Mat onIsleSobel(const cv::Mat &goruntu);

  // Plaka bölgelerini bul
  std::vector<cv::Rect> plakaBolgeleriBul(const cv::Mat &kenar,
                                          const cv::Mat &orijinal,
                                          int frameWidth, int frameHeight,
                                          const cv::Rect &roi);

  // OCR işlemi
  std::string ocrYap(const cv::Mat &plakaGoruntu);

  // Karakter düzeltme
  std::string karakterDuzelt(const std::string &plaka);

  // Plaka doğrulama
  bool gecerliPlaka(const std::string &plaka);

  // Ülke tespiti
  PlakaInfo ulkeTespitEt(const std::string &plaka);

  // Resim kaydetme
  void plakaResmiKaydet(const cv::Mat &tamEkran, const cv::Mat &plakaResim,
                        const std::string &plakaMetni);

private:
  // YOLOv8 Degiskenleri
  cv::dnn::Net net;
  bool yoloEnabled;
  void loadYoloModel();
  std::vector<cv::Rect> detectWithYolo(const cv::Mat& frame, const cv::Rect& roi);

  // CRNN (OCR) Degiskenleri
  cv::dnn::Net crnnNet;
  bool crnnEnabled;
  void loadCRNNModel();
  std::string decodeCRNN(const cv::Mat& output);
};

#endif // PLATE_DETECTOR_H
