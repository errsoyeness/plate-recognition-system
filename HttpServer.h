#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include "DatabaseManager.h"
#include <atomic>
#include <string>
#include <thread>
#include <mutex>
#include <vector>
#include <opencv2/opencv.hpp>

class ROIManager; // Forward declaration

class HttpServer {
public:
  HttpServer(int port, DatabaseManager &dbManager, ROIManager* roi1, ROIManager* roi2, ROIManager* roi3, ROIManager* roi4);
  ~HttpServer();

  // Server'ı başlat (arka planda çalışır)
  void start();

  // Server'ı durdur
  void stop();
  
  // Frame guncelleme (Kamera 1-4)
  void setCurrentFrame1(const cv::Mat& frame);
  void setCurrentFrame2(const cv::Mat& frame);
  void setCurrentFrame3(const cv::Mat& frame);
  void setCurrentFrame4(const cv::Mat& frame);

private:
  int port;
  DatabaseManager &db;
  ROIManager* roiManager1;
  ROIManager* roiManager2;
  ROIManager* roiManager3;
  ROIManager* roiManager4;
  
  std::thread serverThread;
  std::atomic<bool> running;
  
  // Video streaming için (Kamera 1-4)
  cv::Mat currentFrame1;
  std::mutex frameMutex1;
  cv::Mat currentFrame2;
  std::mutex frameMutex2;
  cv::Mat currentFrame3;
  std::mutex frameMutex3;
  cv::Mat currentFrame4;
  std::mutex frameMutex4;

  void run();
};

#endif // HTTP_SERVER_H
