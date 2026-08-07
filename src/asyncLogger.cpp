#include <queue>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <iostream>
#include <fstream>

class AsyncLogger {
    std::queue<std::string> m_queue;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::thread m_worker;
    bool m_running = true;

public:
    AsyncLogger() : m_worker(&AsyncLogger::workerFunc, this) {}

    void log(const std::string& msg) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push(msg);
        m_cv.notify_one();
    } // void log

    ~AsyncLogger() {
        m_running = false;
        m_cv.notify_one();
        m_worker.join();
    } // ~AsyncLogger

private:
    void workerFunc() {
        while (m_running) {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return !m_queue.empty() || !m_running; });
            while (!m_queue.empty()) {
                auto msg = std::move(m_queue.front());
                m_queue.pop();
                lock.unlock();
                // Тяжёлая работа: запись в файл
                std::ofstream file("log.txt", std::ios::app);
                file << msg << std::endl;
                lock.lock();
            }
        }
    } // void workerFunc
}; // class AsyncLogger