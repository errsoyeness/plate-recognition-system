#define NOMINMAX
#include "PlateDetector.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

// Yardımcı Fonksiyonlar


#include <filesystem>

// ... (other includes)

PlateDetector::PlateDetector() {
  // YOLO Modeli Yukle
  loadYoloModel();
  
  // CRNN Modeli Yukle
  loadCRNNModel();
}

void PlateDetector::loadCRNNModel() {
    std::string modelPath = "models/crnn.onnx";
    crnnEnabled = false;

    if (std::filesystem::exists(modelPath)) {
        try {
            crnnNet = cv::dnn::readNetFromONNX(modelPath);
            crnnNet.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
            crnnNet.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
            crnnEnabled = true;
            std::cout << "[INIT] CRNN Modeli yuklendi: " << modelPath << std::endl;
        } catch (const cv::Exception& e) {
            std::cerr << "[HATA] CRNN modeli yuklenirken hata: " << e.what() << std::endl;
        }
    } else {
        std::cout << "[UYARI] CRNN modeli bulunamadi (" << modelPath << "). OCR calismayabilir." << std::endl;
    }
}

std::string PlateDetector::decodeCRNN(const cv::Mat& output) {
    // CRNN Output: [SeqLen, Batch, NumClasses] (e.g. 26x1x37)
    // OpenCV Zoo EN Model: Blank is likely at index 0 or index 36.
    // Based on "garbage" output '0's, trying Blank at 0.
    
    // Mapping: Blank + 0-9 + a-z
    std::string alphabet = "-0123456789abcdefghijklmnopqrstuvwxyz";
    
    // Output dimensions
    int seqLen = output.size[0]; // 26 is standard for 100x32 input
    int batchSize = output.size[1]; // 1
    int numClasses = output.size[2]; // 37
    
    std::string result = "";
    int lastIdx = -1;
    
    for (int t = 0; t < seqLen; ++t) {
        int maxIdx = -1;
        float maxVal = -1e9f;
        
        for (int c = 0; c < numClasses; ++c) {
             // Access 3D tensor: [t, 0, c]
             const float* data = output.ptr<float>(t, 0); 
             float val = data[c];
             
             if (val > maxVal) {
                 maxVal = val;
                 maxIdx = c;
             }
        }
        
        // CTC Greedy Decoding
        // If Blank is at 0:
        if (maxIdx != lastIdx && maxIdx != 0 && maxIdx < alphabet.size()) {
             char c = alphabet[maxIdx];
             if (c != '-') { // Skip blank symbol if in string
                if (c >= 'a' && c <= 'z') c -= 32; // Uppercase
                result += c;
             }
        }
        lastIdx = maxIdx;
    }
    
    return result;
}

void PlateDetector::loadYoloModel() {
    std::string modelPath = "models/best.onnx";
    yoloEnabled = false;

    if (std::filesystem::exists(modelPath)) {
        try {
            net = cv::dnn::readNetFromONNX(modelPath);
            net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
            net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
            
            // Dummy forward to validation
            // cv::Mat blob = cv::dnn::blobFromImage(cv::Mat::zeros(640, 640, CV_8UC3), 1.0/255.0, cv::Size(640, 640), cv::Scalar(), true, false);
            // net.setInput(blob);
            // net.forward();
            
            yoloEnabled = true;
            std::cout << "[INIT] YOLOv8 Modeli yuklendi: " << modelPath << std::endl;
        } catch (const cv::Exception& e) {
            std::cerr << "[HATA] YOLO modeli yuklenirken hata: " << e.what() << std::endl;
        }
    } else {
        std::cout << "[UYARI] YOLO modeli bulunamadi (" << modelPath << "), klasik yontem kullanilacak." << std::endl;
    }
}

std::vector<cv::Rect> PlateDetector::detectWithYolo(const cv::Mat& frame, const cv::Rect& roi) {
    std::vector<cv::Rect> detections;
    
    cv::Mat blob;
    cv::dnn::blobFromImage(frame, blob, 1.0/255.0, cv::Size(640, 640), cv::Scalar(), true, false);
    net.setInput(blob);
    
    std::vector<cv::Mat> outputs;
    net.forward(outputs, net.getUnconnectedOutLayersNames());
    
    // YOLOv8 Output Shape: [1, 5, 8400] (for 1 class)
    // 5 rows: center_x, center_y, width, height, confidence
    
    float* data = (float*)outputs[0].data;
    int rows = outputs[0].size[2]; // 8400
    int dimensions = outputs[0].size[1]; // 5

    // Eger boyutlar ters gelirse (bazen versiyona gore degisir)
    if (dimensions > rows) {
        rows = dimensions;
        dimensions = outputs[0].size[2];
        // Bu durumda data layout farkli olabilir, ama standart ONNX export genelde [1, Ch, Anchors] verir.
    }

    float x_factor = (float)frame.cols / 640.0;
    float y_factor = (float)frame.rows / 640.0;

    std::vector<float> confidences;
    std::vector<cv::Rect> boxes;
    
    for (int i = 0; i < rows; ++i) {
        // [1, 5, 8400] layout varsayimiyla:
        // Her 8400 atlamada bir diger ozellige gecilir
        float confidence = data[4 * rows + i];
        
        if (confidence >= 0.25) { // Guven esigi
            float x = data[0 * rows + i];
            float y = data[1 * rows + i];
            float w = data[2 * rows + i];
            float h = data[3 * rows + i];
            
            int left = int((x - 0.5 * w) * x_factor);
            int top = int((y - 0.5 * h) * y_factor);
            int width = int(w * x_factor);
            int height = int(h * y_factor);
            
            boxes.push_back(cv::Rect(left, top, width, height));
            confidences.push_back(confidence);
        }
    }
    
    std::vector<int> nms_result;
    cv::dnn::NMSBoxes(boxes, confidences, 0.25, 0.45, nms_result);
    
    for (int idx : nms_result) {
        cv::Rect box = boxes[idx];
        
        // ROI Checking - Kutunun merkezi ROI icinde mi?
        int cx = box.x + box.width / 2;
        int cy = box.y + box.height / 2;
        
        if (roi.contains(cv::Point(cx, cy))) {
             // Sinir kontrolleri
             if (box.x < 0) box.x = 0;
             if (box.y < 0) box.y = 0;
             if (box.x + box.width > frame.cols) box.width = frame.cols - box.x;
             if (box.y + box.height > frame.rows) box.height = frame.rows - box.y;
             
             detections.push_back(box);
        }
    }
    
    return detections;
}

cv::Mat PlateDetector::onIsle(const cv::Mat &goruntu) {
  cv::Mat gri, blur, kenar;
  cv::cvtColor(goruntu, gri, cv::COLOR_BGR2GRAY);
  cv::GaussianBlur(gri, blur, cv::Size(3, 3), 0);

  cv::Mat thresh;
  double otsu_thresh_val =
      cv::threshold(blur, thresh, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);

  double lower = otsu_thresh_val * 0.5;
  double upper = otsu_thresh_val;
  cv::Canny(blur, kenar, lower, upper);

  cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3));
  cv::dilate(kenar, kenar, kernel);
  cv::morphologyEx(kenar, kenar, cv::MORPH_CLOSE, kernel);

  return kenar;
}

cv::Mat PlateDetector::onIsleSobel(const cv::Mat &goruntu) {
  cv::Mat gri, blur, sobel;
  cv::cvtColor(goruntu, gri, cv::COLOR_BGR2GRAY);
  cv::GaussianBlur(gri, blur, cv::Size(5, 5), 0);
  cv::Sobel(blur, sobel, CV_8U, 1, 0, 3, 1, 0, cv::BORDER_DEFAULT);

  cv::Mat thresh;
  cv::threshold(sobel, thresh, 0, 255, cv::THRESH_BINARY + cv::THRESH_OTSU);

  cv::Mat element = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(17, 3));
  cv::morphologyEx(thresh, thresh, cv::MORPH_CLOSE, element);

  return thresh;
}

std::vector<cv::Rect> PlateDetector::plakaBolgeleriBul(const cv::Mat &kenar,
                                                       const cv::Mat &orijinal,
                                                       int frameWidth,
                                                       int frameHeight,
                                                       const cv::Rect &roi) {
  std::vector<cv::Rect> plakalar;

  // Eger YOLO aktifse, derin ogrenme kullan
  if (yoloEnabled) {
      return detectWithYolo(orijinal, roi);
  }

  // Klasik Yontem (Fallback)
  std::vector<std::vector<cv::Point>> konturlar;
  cv::findContours(kenar.clone(), konturlar, cv::RETR_EXTERNAL,
                   cv::CHAIN_APPROX_SIMPLE);

  for (const auto &kontur : konturlar) {
    double konturAlani = cv::contourArea(kontur);
    if (konturAlani < 2000)
      continue;

    cv::Rect rect = cv::boundingRect(kontur);
    float oran = (float)rect.width / (float)rect.height;
    int rectAlan = rect.width * rect.height;
    double doluluk = konturAlani / (double)rectAlan;

    if (oran > 1.5 && oran < 8.0 && rect.width > 60 &&
        rect.width < (frameWidth - 20) && rect.height > 15 &&
        rect.height < (frameHeight / 2) && rectAlan > 1000 && doluluk > 0.20) {

      int marginX = 5; // Margin düşürüldü
      int marginY = 5;

      if (rect.x > marginX && rect.y > marginY &&
          rect.x + rect.width < frameWidth - marginX &&
          rect.y + rect.height < frameHeight - marginY) {

        cv::Mat roiMat = orijinal(rect);
        cv::Scalar ortalama = cv::mean(roiMat);
        double parlaklik = (ortalama[0] + ortalama[1] + ortalama[2]) / 3.0;

        if (parlaklik > 40) {
          int rectCenterX = rect.x + rect.width / 2;
          int rectCenterY = rect.y + rect.height / 2;
          if (rectCenterX >= roi.x && rectCenterX <= roi.x + roi.width &&
              rectCenterY >= roi.y && rectCenterY <= roi.y + roi.height) {
            plakalar.push_back(rect);
          }
        }
      }
    }
  }

  std::sort(
      plakalar.begin(), plakalar.end(),
      [](const cv::Rect &a, const cv::Rect &b) { return a.area() > b.area(); });

  if (plakalar.size() > 5) {
    plakalar.resize(5);
  }

  return plakalar;
}

std::string PlateDetector::ocrYap(const cv::Mat &plakaGoruntu) {
  if (plakaGoruntu.empty() || !crnnEnabled) {
    return "";
  }
  
  // Mavi Serit (TR/EU) Kesme
  // Sadece gercekten MAVI bir alan varsa kes!
  cv::Mat islenecekGoruntu = plakaGoruntu.clone();
  float aspect_ratio = (float)plakaGoruntu.cols / (float)plakaGoruntu.rows;
  
  if (aspect_ratio > 3.0) { 
      // 3. YAKLASIM: "BEYAZ MASKELEME" (White Masking)
      // Kesmek yerine, mavi alani beyaza boyayalim. Boylece harf kenarlari kesilmez.
      
      int maxScanWidth = (int)(plakaGoruntu.cols * 0.25); // Biraz genis bakalim
      if (maxScanWidth > 0 && maxScanWidth < plakaGoruntu.cols / 2) {
          cv::Rect scanRoi(0, 0, maxScanWidth, plakaGoruntu.rows);
          cv::Mat scanStrip = plakaGoruntu(scanRoi);
          
          cv::Mat hsv;
          cv::cvtColor(scanStrip, hsv, cv::COLOR_BGR2HSV);
          
          cv::Mat mask;
          // Mavi toleransini biraz actik
          cv::inRange(hsv, cv::Scalar(80, 40, 40), cv::Scalar(150, 255, 255), mask); 
          
          int totalBlue = cv::countNonZero(mask);
          double totalRatio = (double)totalBlue / (mask.cols * mask.rows);
          
          if (totalRatio > 0.15) {
              // En son MAVI sutunu bul (TR yazisina takilmamak icin First White degil, Last Blue)
              int lastBlueX = 0;
              for (int x = 0; x < mask.cols; x++) {
                  int colBlue = cv::countNonZero(mask.col(x));
                  double colRatio = (double)colBlue / mask.rows;
                  
                  // Sutunda %15 mavi varsa serittir
                  if (colRatio > 0.15) {
                      lastBlueX = x;
                  }
              }
              
              if (lastBlueX > 0) {
                   // Dikey cizgiyi de kapsayacak marj
                   int paintWidth = lastBlueX + 5;
                   
                   // Guvenlik siniri
                   if (paintWidth < plakaGoruntu.cols / 2) {
                       // KESME YOK! BOYAMA VAR.
                       // ROI uzerinde dikdortgen ciziyoruz (beyaz)
                       cv::rectangle(islenecekGoruntu, cv::Rect(0, 0, paintWidth, plakaGoruntu.rows), cv::Scalar(255, 255, 255), -1);
                       std::cout << "[MASKELEME] BlueStrip Painted White -> Width: " << paintWidth << "px" << std::endl;
                   }
              }
          }
      }
  }

  // CRNN Preprocessing...
  // ... (Standard Preprocessing code remains same) ...
  
  // 1. Grayscale
  cv::Mat gray;
  if (islenecekGoruntu.channels() == 3) {
      cv::cvtColor(islenecekGoruntu, gray, cv::COLOR_BGR2GRAY);
  } else {
      gray = islenecekGoruntu.clone();
  }
  
  // ... (Rest of preprocessing unchanged) ...
  cv::Mat upscaled;
  if (gray.cols < 200 || gray.rows < 50) {
      double scale = std::max(200.0 / gray.cols, 50.0 / gray.rows);
      cv::resize(gray, upscaled, cv::Size(), scale, scale, cv::INTER_CUBIC);
  } else {
      upscaled = gray;
  }
  
  cv::Mat denoised;
  cv::bilateralFilter(upscaled, denoised, 5, 50, 50);
  
  cv::Ptr<cv::CLAHE> clahe = cv::createCLAHE(2.0, cv::Size(8, 8));
  cv::Mat enhanced;
  clahe->apply(denoised, enhanced);
  
  cv::Mat sharpened;
  cv::Mat kernel = (cv::Mat_<float>(3, 3) << 
      0, -1, 0,
      -1, 5, -1,
      0, -1, 0);
  cv::filter2D(enhanced, sharpened, -1, kernel);
  
  cv::Mat blob = cv::dnn::blobFromImage(sharpened, 1.0/127.5, cv::Size(100, 32), cv::Scalar(127.5), false, false);
  
  crnnNet.setInput(blob);
  cv::Mat output = crnnNet.forward();
  
  std::string sonuc = decodeCRNN(output);
  return sonuc;
}

// --------------------------------------------------------------------------
// SADECE TR MODU - Ozel Karakter Duzeltme (REVİZE EDİLDİ)
// --------------------------------------------------------------------------
std::string PlateDetector::karakterDuzelt(const std::string &plaka) {
  if (plaka.length() < 5) return plaka;

  std::string hamInput = plaka;

  // Mapping Tablolari
  std::map<char, char> rakamToHarf = {
      {'0', 'O'}, {'1', 'I'}, {'2', 'Z'}, {'5', 'S'}, 
      {'6', 'G'}, {'8', 'B'}, {'4', 'A'}, {'7', 'T'}, 
      {'3', 'E'}
  };

  std::map<char, char> harfToRakam = {
      {'O', '0'}, {'I', '1'}, {'L', '1'}, {'Z', '2'}, 
      {'S', '5'}, {'G', '6'}, {'B', '8'}, {'A', '4'}, 
      {'T', '7'}, {'Q', '0'}, {'J', '1'}, {'E', '3'}, {'D', '0'}
  };

  // ADIM 1: COP TEMIZLIGI (Prefix Cleaning)
  // String icinde "01-81" arasinda olan ILK 2'li blok nerede basliyor?
  int bestStartIndex = -1;
  
  for (int i = 0; i < (int)hamInput.length() - 1; i++) {
      char c1 = hamInput[i];
      char c2 = hamInput[i+1];
      
      // Harfleri rakama cevirerek bakalim (O1 -> 01)
      if (harfToRakam.count(c1)) c1 = harfToRakam[c1];
      if (harfToRakam.count(c2)) c2 = harfToRakam[c2];
      
      if (std::isdigit(c1) && std::isdigit(c2)) {
          std::string sub = {c1, c2};
          try {
              int val = std::stoi(sub);
              if (val >= 1 && val <= 81) {
                  bestStartIndex = i;
                  break; // Ilk buldugumuz gecerlidir
              }
          } catch(...) {}
      }
  }

  if (bestStartIndex == -1) {
      // Hic sehir kodu bulamadik, oldugu gibi dondur
      return hamInput;
  }

  // Copu at, temiz kismi al
  std::string islenecek = hamInput.substr(bestStartIndex);
  if (islenecek.length() < 5) return islenecek; 

  // ADIM 2: BOLGE BAZLI ZORLAMA (Zone Enforcement)
  
  // A) IL KODU (Ilk 2 hane) -> ZORLA RAKAM YAP
  for (int i = 0; i < 2; i++) {
      char c = islenecek[i];
      if (harfToRakam.count(c)) {
          islenecek[i] = harfToRakam[c];
      }
  }
  
  // B) HARF GRUBU (2. indexten itibaren rakam gorene kadar) -> ZORLA HARF YAP
  // Genelde 1, 2 veya 3 harf olur. (Index 2, 3, 4)
  int harfSayaci = 0;
  int harfBitisi = 2; // Index olarak
  
  for (size_t i = 2; i < islenecek.length(); i++) {
      char c = islenecek[i];
      
      // Eger rakamsa
      if (std::isdigit(c)) {
           // Eger henuz hic harf gormediysek veya az harf gordysek ve bu rakamin harf karsiligi varsa
           // (Ornek: 34 1K... -> 1 aslinda I olabilir)
           // Ama cok agresif olmayalim. Ilk 1-2 karakter harf olmali kesin.
           if (harfSayaci < 1) { // 3. karakter kesin harf olmali
                if (rakamToHarf.count(c)) {
                    islenecek[i] = rakamToHarf[c];
                    harfSayaci++;
                } else {
                    // Rakam ama harf karsiligi yok (mesela 9). Demek ki harf grubu bitti (veya yok)
                    harfBitisi = static_cast<int>(i);
                    break;
                }
           } else {
               // Daha once harf gorduk, simdi rakam geldi.
               // Eger bu rakamin harf karsiligi varsa (5->S) ve hala 2. veya 3. harfteysek cevirebiliriz.
               if (harfSayaci < 3 && rakamToHarf.count(c)) {
                    // Tercih meselesi: 34 KT 1... buradaki 1->I mi degil mi?
                    // Genelde harf grubu bitince rakam gelir. 
                    // Ancak 7, 5, 8 gibi harfe cok benzeyenleri harf yapalim.
                    char potChar = rakamToHarf[c];
                    if (potChar == 'T' || potChar == 'S' || potChar == 'B' || potChar == 'Z') {
                         islenecek[i] = potChar;
                         harfSayaci++;
                    } else {
                        harfBitisi = static_cast<int>(i);
                        break;
                    }
               } else {
                   harfBitisi = static_cast<int>(i);
                   break;
               }
           }
      } else {
          // Zaten harf
          harfSayaci++;
      }
      
      if (harfSayaci >= 4) { // En fazla 4 harf olsun (abartmayalim)
          harfBitisi = static_cast<int>(i) + 1;
          break;
      }
  }
  
  if (harfBitisi == 2) harfBitisi = 3; // En az 1 karakter harf varsayalim (guvenlik)

  // C) SAYI GRUBU (Harf bitisinden sonrasi) -> ZORLA RAKAM YAP
  for (size_t i = harfBitisi; i < islenecek.length(); i++) {
        char c = islenecek[i];
        if (harfToRakam.count(c)) {
            islenecek[i] = harfToRakam[c];
        }
  }

  return islenecek;
}

bool PlateDetector::gecerliPlaka(const std::string &plaka) {
  if (plaka.length() < 6 || plaka.length() > 8)
    return false;

  int rakamSayisi = 0;
  int harfSayisi = 0;
  for (unsigned char c : plaka) {
    if (std::isdigit(c))
      rakamSayisi++;
    if (std::isalpha(c))
      harfSayisi++;
  }

  return rakamSayisi >= 1 && harfSayisi >= 1;
}

PlakaInfo PlateDetector::ulkeTespitEt(const std::string &plaka) {
  PlakaInfo info;
  info.plaka = plaka;
  // SADECE TR MODU
  info.ulke = "Turkiye";
  info.sembol = "TR";
  return info;
}

void PlateDetector::plakaResmiKaydet(const cv::Mat &tamEkran,
                                     const cv::Mat &plakaResim,
                                     const std::string &plakaMetni) {
  std::string klasorAdi = "plaka_resimleri";

#ifdef _WIN32
  _mkdir(klasorAdi.c_str());
#endif

  auto now = std::chrono::system_clock::now();
  std::time_t simdi = std::chrono::system_clock::to_time_t(now);
  struct tm zamanBilgisi;
#ifdef _WIN32
  localtime_s(&zamanBilgisi, &simdi);
#else
  localtime_r(&simdi, &zamanBilgisi);
#endif

  char tampon[80];
  std::strftime(tampon, 80, "%Y%m%d_%H%M%S", &zamanBilgisi);
  std::string tarihSaat(tampon);

  std::string dosyaAdiFull =
      klasorAdi + "/" + tarihSaat + "_" + plakaMetni + "_full.jpg";
  std::string dosyaAdiPlaka =
      klasorAdi + "/" + tarihSaat + "_" + plakaMetni + "_plate.jpg";

  cv::imwrite(dosyaAdiFull, tamEkran);
  cv::imwrite(dosyaAdiPlaka, plakaResim);

  std::cout << "[KAYIT] Resimler kaydedildi: " << plakaMetni << std::endl;
}
