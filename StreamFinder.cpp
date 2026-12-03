#include <iostream>
#include <string>
#include <vector>
#include <opencv2/opencv.hpp>

#include <cstdlib>

static std::string envOr(const char* name, const char* fallback) {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : std::string(fallback);
}

// Usage: set CAMERA_IP, CAMERA_PORT, CAMERA_USER, CAMERA_PASS env vars
// (or pass the IP as the first argument).
int main(int argc, char** argv) {
    std::string ip   = argc > 1 ? argv[1] : envOr("CAMERA_IP", "");
    std::string port = envOr("CAMERA_PORT", "554");
    std::string user = envOr("CAMERA_USER", "");
    std::string pass = envOr("CAMERA_PASS", "");
    if (ip.empty()) {
        std::cerr << "Usage: stream_finder <camera-ip>  (or set CAMERA_IP)" << std::endl;
        return 2;
    }

    std::vector<std::string> paths = {
        "",
        "11",
        "12",
        "live/ch0",
        "live/ch1",
        "h264Preview_01_main",
        "h264Preview_01_sub",
        "stream1",
        "stream2",
        "live",
        "main",
        "video.mjpg",
        "axis-media/media.amp",
        "videostream.cgi",
        "ucast/11",
        "media/video1",
        "onvif-media/media.amp",
        "snl/live/1/1",
        "live/main",
        "live/sub",
        "cam/realmonitor?channel=1&subtype=0",
        "0"
    };

    std::cout << "Starting Stream Discovery for " << ip << "..." << std::endl;

    for (const auto& path : paths) {
        std::string url = "rtsp://" + user + ":" + pass + "@" + ip + ":" + port + "/" + path;
        
        // Remove trailing slash if path is empty
        if (path.empty()) {
            url = "rtsp://" + user + ":" + pass + "@" + ip + ":" + port;
        }

        std::cout << "Testing: " << url << " ... ";
        
        cv::VideoCapture cap;
        // Set short timeout if possible (OpenCV doesn't always support this easily via API, but backend might)
        // For ffmpeg backend, we can try to set OPEN_TIMEOUT_MSEC in env or URL params, but let's just try opening.
        
        try {
            // Check quickly
            cap.open(url, cv::CAP_FFMPEG);
            
            if (cap.isOpened()) {
                std::cout << "SUCCESS!" << std::endl;
                std::cout << "----------------------------------------" << std::endl;
                std::cout << "FOUND WORKING STREAM: " << url << std::endl;
                std::cout << "----------------------------------------" << std::endl;
                return 0;
            } else {
                std::cout << "Failed." << std::endl;
            }
        } catch (...) {
            std::cout << "Error." << std::endl;
        }
    }

    std::cout << "No working stream found in common paths." << std::endl;
    return 1;
}
