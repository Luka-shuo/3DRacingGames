#ifndef TIMER_H
#define TIMER_H

#include <GLFW/glfw3.h>
#include <string>
#include <sstream>
#include <iomanip>

class Timer {
public:
    float startTime;
    float currentTime;
    bool isRunning;

    Timer() : startTime(0.0f), currentTime(0.0f), isRunning(false) {}

    void Start() {
        if (!isRunning) {
            startTime = glfwGetTime() - currentTime;
            isRunning = true;
        }
    }

    void Stop() {
        if (isRunning) {
            currentTime = glfwGetTime() - startTime;
            isRunning = false;
        }
    }

    void Reset() {
        startTime = glfwGetTime();
        currentTime = 0.0f;
        isRunning = true; // 重置通常意味着重新开始
    }

    void Update() {
        if (isRunning) {
            currentTime = glfwGetTime() - startTime;
        }
    }

    // 获取格式化字符串 "MM:SS:ms"
    std::string GetTimeStr() {
        int totalSeconds = (int)currentTime;
        int minutes = totalSeconds / 60;
        int seconds = totalSeconds % 60;
        int milliseconds = (int)((currentTime - totalSeconds) * 100);

        std::stringstream ss;
        ss << std::setw(2) << std::setfill('0') << minutes << ":"
            << std::setw(2) << std::setfill('0') << seconds << ":"
            << std::setw(2) << std::setfill('0') << milliseconds;
        return ss.str();
    }
};

#endif