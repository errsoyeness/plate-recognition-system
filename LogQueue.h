#ifndef LOG_QUEUE_H
#define LOG_QUEUE_H

#include <queue>
#include <mutex>
#include <condition_variable>
#include <opencv2/opencv.hpp>
#include <string>

// Kuyrukta bekleyecek is paketi
struct LogTask {
    std::string plaka;
    std::string ulke;
    std::string durum; // "0" veya "1"
    cv::Mat fullImage; // Tam resim
    cv::Mat plateImage; // Plaka kesiti
    std::string timestamp; // Log zamani (capture ani)
    int kamera = 1; // Hangi kamera (1-4)
};

class LogQueue {
public:
    void push(const LogTask& task) {
        std::unique_lock<std::mutex> lock(mutex_);
        queue_.push(task);
        cond_.notify_one(); // Bekleyen thread'i uyandir
    }

    // Bloklayan pop: Kuyruk bossa bekler
    bool pop(LogTask& task) {
        std::unique_lock<std::mutex> lock(mutex_);
        
        // Kuyruk bosken ve durdurulmadiysa bekle
        cond_.wait(lock, [this]{ return !queue_.empty() || stopped_; });

        if (stopped_ && queue_.empty()) {
            return false;
        }

        task = queue_.front();
        queue_.pop();
        return true;
    }

    void stop() {
        std::unique_lock<std::mutex> lock(mutex_);
        stopped_ = true;
        cond_.notify_all();
    }

    size_t size() {
        std::unique_lock<std::mutex> lock(mutex_);
        return queue_.size();
    }

private:
    std::queue<LogTask> queue_;
    std::mutex mutex_;
    std::condition_variable cond_;
    bool stopped_ = false;
};

#endif // LOG_QUEUE_H
