#ifndef CAMERA_STREAM_H
#define CAMERA_STREAM_H

#include <opencv2/opencv.hpp>
#include <thread>
#include <mutex>
#include <atomic>
#include <string>
#include <iostream>
#include <chrono>

class CameraStream {
public:
    CameraStream(int id) : cameraId(id), stopRef(false), isConnected(false) {
        // Start worker thread
        workerThread = std::thread(&CameraStream::worker, this);
    }

    ~CameraStream() {
        stopRef = true;
        if (workerThread.joinable()) {
            workerThread.join();
        }
    }

    // Connect to source (RTSP URL or Index)
    void connect(const std::string& url) {
        std::lock_guard<std::mutex> lock(configMutex);
        sourceUrl = url;
        useUrl = true;
        reconnectRequested = true;
        retryCount = 0; // Reset retries on new config
    }

    void connect(int index) {
        std::lock_guard<std::mutex> lock(configMutex);
        sourceIndex = index;
        useUrl = false;
        reconnectRequested = true;
        retryCount = 0;
    }

    // Non-blocking frame retrieval
    // Returns true if a new frame was retrieved (based on lastFrameId)
    bool getFrame(cv::Mat& outFrame, long long& lastFrameId) {
        std::lock_guard<std::mutex> lock(frameMutex);
        if (latestFrame.empty() || frameIdx == lastFrameId) return false;
        
        latestFrame.copyTo(outFrame);
        lastFrameId = frameIdx;
        return true;
    }

    bool isOpened() const {
        return isConnected;
    }

private:
    int cameraId;
    std::thread workerThread;
    std::atomic<bool> stopRef;
    std::atomic<bool> isConnected;
    std::atomic<bool> reconnectRequested{false};
    long long frameIdx = 0;
    int retryCount = 0;
    const int MAX_RETRIES = 5; // En basta dener, sonra birakir

    std::mutex frameMutex;
    cv::Mat latestFrame;

    std::mutex configMutex;
    std::string sourceUrl;
    int sourceIndex = -1;
    bool useUrl = false;
    
    // Internal worker logic
    void worker() {
        cv::VideoCapture cap;
        cv::Mat tempFrame;
        
        while (!stopRef) {
            bool currentReconnect = reconnectRequested.exchange(false);
            
            // Handle connection request
            if (currentReconnect) {
                if (cap.isOpened()) cap.release();
                
                std::string url;
                int idx;
                bool isUrlMode;
                
                {
                    std::lock_guard<std::mutex> lock(configMutex);
                    url = sourceUrl;
                    idx = sourceIndex;
                    isUrlMode = useUrl;
                }
                
                bool result = false;
                if (isUrlMode && !url.empty()) {
                    std::cout << "[THREAD " << cameraId << "] Baglaniyor (RTSP): " << url << std::endl;
                    
                    // Force TCP to avoid packet loss (solves 'non-existing PPS' errors)
                    // Note: setenv/putenv is not standard cross-platform, but this is Windows specific user.
                    // OpenCV FFmpeg wrapper reads this env var.
                    _putenv_s("OPENCV_FFMPEG_CAPTURE_OPTIONS", "rtsp_transport;tcp");
                    
                    result = cap.open(url, cv::CAP_FFMPEG);
                } else {
                    std::cout << "[THREAD " << cameraId << "] Baglaniyor (USB): " << idx << std::endl;
                    result = cap.open(idx);
                }
                
                isConnected = result;
                if (result) {
                    std::cout << "[THREAD " << cameraId << "] Baglanti BASARILI!" << std::endl;
                    cap.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
                    cap.set(cv::CAP_PROP_FRAME_HEIGHT, 720);
                } else {
                    std::cerr << "[THREAD " << cameraId << "] Baglanti BASARISIZ!" << std::endl;
                }
            }

            // Read frame if connected
            if (cap.isOpened()) {
                if (cap.read(tempFrame)) {
                    if (!tempFrame.empty()) {
                        std::lock_guard<std::mutex> lock(frameMutex);
                        tempFrame.copyTo(latestFrame);
                        frameIdx++;
                    }
                } else {
                    // Read failed (stream/camera disconnected)
                    std::cerr << "[THREAD " << cameraId << "] Okuma hatasi! (Baglanti koptu)" << std::endl;
                    cap.release();
                    isConnected = false;
                    
                    // Auto-reconnect logic will trigger next loop via periodic check
                    // or we can wait a bit here
                }
            } else {
                // Not connected, wait a bit before retrying current config
                // If user hasn't provided config yet, just wait
                std::string url;
                {
                    std::lock_guard<std::mutex> lock(configMutex);
                    url = sourceUrl;
                }
                
                // If we have a config but not connected, try reconnecting periodically
                // If we have a config but not connected, try reconnecting periodically
                if ((!url.empty() || !useUrl) && retryCount < MAX_RETRIES) {
                     // Retry every 2 seconds
                     std::this_thread::sleep_for(std::chrono::seconds(2));
                     retryCount++;
                     reconnectRequested = true; // Trigger reconnect logic above
                     continue; 
                } else if (retryCount >= MAX_RETRIES) {
                    // Stop trying to save CPU
                    std::this_thread::sleep_for(std::chrono::seconds(2));
                }
            }
            
            // Limit loop speed slightly to avoid 100% CPU on empty loops
            // BUT for video stream we want max speed. 
            // Only sleep if reading was fast? No, cap.read blocks usually.
            // If cap.read is NOT blocking (e.g. error state), we need sleep.
            if (!cap.isOpened()) {
                 std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    }
};

#endif // CAMERA_STREAM_H
