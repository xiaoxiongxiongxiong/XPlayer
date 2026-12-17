#include "xplayer_log.h"
#include "xplayer_utils.h"

#include <filesystem>

bool CXPlayerLog::open(const std::string & path, const XPLAYER_LOG_LEVEL & level)
{
    if (_running.load())
        return true;

    if (path.empty())
    {
        _err = "Empty path";
        return false;
    }

    auto tmp = std::filesystem::path(path).parent_path();
    if (!std::filesystem::exists(tmp) && !std::filesystem::create_directories(tmp))
    {
        _err = "Create directory failed";
        return false;
    }

    _level = level;
    _fp = std::ofstream(path, std::ios::binary | std::ios::app);

    try
    {
        _running.store(true);
        _thr = std::thread{ &CXPlayerLog::processThr, this };
    }
    catch (const std::exception & e)
    {
        _err = e.what();
        _running.store(false);
        return false;
    }

    return true;
}

void CXPlayerLog::close()
{
    if (!_running.load())
        return;

    _running.store(false);
    if (_thr.joinable())
        _thr.join();

    _fp.close();
}

void CXPlayerLog::write(XPLAYER_LOG_LEVEL level, const char * file, int line, const char * func, const char * fmt, ...)
{
    va_list vl;
    va_start(vl, fmt);
    write(level, file, line, func, fmt, vl);
    va_end(vl);
}

void CXPlayerLog::write(XPLAYER_LOG_LEVEL level, const char * file, int line, const char * func, const char * fmt, va_list vl)
{
    if (!_running.load() || level < _level)
        return;

    xplayer_log_node_t node{};

    std::ostringstream oss;
    oss << std::this_thread::get_id();
    node.tid = oss.str();
    node.ts = xpu_time_ms();
    node.level = level;
    auto path = std::filesystem::path(file);
    node.file = path.filename().string();
    node.line = line;
    node.func = func;
    node.msg = xpu_format_string(fmt, vl);

    _nodes.push(node);
    _cond.notify_one();
}

const char * CXPlayerLog::err() const
{
    return _err.c_str();
}

void CXPlayerLog::processThr()
{
    const char * log_level_str[] = { "DEBUG", "INFO", "WARN", "ERROR", "FATAL" };
    while (_running.load())
    {
        while (_running.load() && _nodes.empty())
        {
            std::unique_lock<std::mutex> lck(_mtx);
            _cond.wait_for(lck, std::chrono::microseconds(10));
        }

        xplayer_log_node_t node{};
        while (!_nodes.empty() && _nodes.pop(node))
        {
            auto ts = xpu_ms2str(node.ts);
            std::string msg = xpu_format_string(
                "[%s][%s][%s][%s:%d][%s] %s\n",
                ts.c_str(), 
                log_level_str[static_cast<int>(node.level)],
                node.tid.c_str(), node.file.c_str(),
                node.line, node.func.c_str(), node.msg.c_str()
            );
            _fp.write(msg.c_str(), msg.length());
            _fp.flush();
        }
    }

    xplayer_log_node_t node{};
    while (!_nodes.empty() && _nodes.pop(node))
    {
        auto ts = xpu_ms2str(node.ts);
        std::string msg = xpu_format_string(
            "[%s][%s][%s][%s:%d][%s] %s\n",
            ts.c_str(),
            log_level_str[static_cast<int>(node.level)],
            node.tid.c_str(), node.file.c_str(),
            node.line, node.func.c_str(), node.msg.c_str()
        );
        _fp.write(msg.c_str(), msg.length());
        _fp.flush();
    }
}
