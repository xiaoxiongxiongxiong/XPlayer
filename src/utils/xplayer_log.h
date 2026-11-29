#ifndef __XPLAYER_LOG_H__
#define __XPLAYER_LOG_H__

#include <string>
#include <cstdarg>
#include <atomic>
#include <fstream>
#include <deque>
#include <mutex>
#include <thread>
#include <condition_variable>

#include "xplayer_queue.h"

enum class XPLAYER_LOG_LEVEL
{
    XPLAYER_LOG_DEBUG,
    XPLAYER_LOG_INFO,
    XPLAYER_LOG_WARN,
    XPLAYER_LOG_ERROR,
    XPLAYER_LOG_FATAL,
};

typedef struct _xplayer_log_node_t
{
    int64_t ts;
    int line;                 // 行号
    XPLAYER_LOG_LEVEL level;  // 日志级别
    std::string tid;          // 线程id
    std::string file;         // 文件名称
    std::string func;         // 函数名称
    std::string msg;          // 日志信息
} xplayer_log_node_t;

class CXPlayerLog final
{
public:
    CXPlayerLog(const CXPlayerLog &) = delete;
    CXPlayerLog & operator=(const CXPlayerLog &) = delete;
    CXPlayerLog(const CXPlayerLog &&) = delete;
    CXPlayerLog & operator=(const CXPlayerLog &&) = delete;

    static CXPlayerLog & uniqueInstance()
    {
        static CXPlayerLog instance;
        return instance;
    }

    // 打开日志文件
    bool open(const std::string & path, const XPLAYER_LOG_LEVEL & level);
    // 关闭
    void close();

    // 写入日志
    void write(XPLAYER_LOG_LEVEL level, const char * file, int line, const char * func, const char * fmt, ...);
    void write(XPLAYER_LOG_LEVEL level, const char * file, int line, const char * func, const char * fmt, va_list vl);

    // 获取错误信息
    const char * err() const;

private:
    // 处理线程
    void processThr();

private:
    CXPlayerLog() = default;
    ~CXPlayerLog() = default;

    std::atomic_bool _running = { false };

    std::thread _thr;
    std::mutex _mtx;
    std::condition_variable _cond;
    std::ofstream _fp;

    CXPlayerQueue<xplayer_log_node_t> _nodes;

    XPLAYER_LOG_LEVEL _level = XPLAYER_LOG_LEVEL::XPLAYER_LOG_INFO;

    // 错误信息
    std::string _err;
};

#define xplayer_log_debug(...) do{CXPlayerLog::uniqueInstance().write(XPLAYER_LOG_LEVEL::XPLAYER_LOG_DEBUG, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__);}while (0)
#define xplayer_log_info(...) do{CXPlayerLog::uniqueInstance().write(XPLAYER_LOG_LEVEL::XPLAYER_LOG_INFO, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__);}while (0)
#define xplayer_log_warn(...) do{CXPlayerLog::uniqueInstance().write(XPLAYER_LOG_LEVEL::XPLAYER_LOG_WARN, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__);}while (0)
#define xplayer_log_error(...) do{CXPlayerLog::uniqueInstance().write(XPLAYER_LOG_LEVEL::XPLAYER_LOG_ERROR, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__);}while (0)
#define xplayer_log_fatal(...) do{CXPlayerLog::uniqueInstance().write(XPLAYER_LOG_LEVEL::XPLAYER_LOG_FATAL, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__);}while (0)


#endif