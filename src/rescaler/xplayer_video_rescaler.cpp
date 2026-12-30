#include "xplayer_video_rescaler.h"

#include "utils/xplayer_utils.h"
#include "utils/xplayer_log.h"

CXPlayerVideoInfo::CXPlayerVideoInfo(enum AVPixelFormat fmt, int width, int height):
    _fmt(fmt),
    _width(width),
    _height(height)
{
}

bool CXPlayerVideoInfo::operator==(const CXPlayerVideoInfo & other) const
{
    if (_fmt != other._fmt)
        return false;

    if (_width != other._width)
        return false;

    if (_height != other._height)
        return false;

    return true;
}

bool CXPlayerVideoRescaler::create(const CXPlayerVideoInfo & src, const CXPlayerVideoInfo & dst)
{
    if (_rescaler)
    {
        xplayer_log_warn("Already opened rescaler");
        return false;
    }

    // 判断像素格式是否支持
    if (!sws_isSupportedInput(src._fmt))
    {
        xplayer_log_warn("Input pixel:%d format is not supported", src._fmt);
        return false;
    }
    if (!sws_isSupportedOutput(dst._fmt))
    {
        xplayer_log_warn("Output pixel:%d format is not supported.", dst._fmt);
        return false;
    }

    _src = src;
    _dst = dst;

    // 完全相同，不需要转换
    if (dst == src)
    {
        _need_rescale = false;
        return true;
    }

    _rescaler = sws_getContext(src._width, src._height, src._fmt, 
                               dst._width, dst._height, dst._fmt, 
                               0, nullptr, nullptr, nullptr);
    if (nullptr == _rescaler)
    {
        xplayer_log_error("sws_alloc_context failed!");
        return false;
    }

    _need_rescale = true;

    return true;
}

void CXPlayerVideoRescaler::destroy()
{
    if (nullptr != _rescaler)
    {
        sws_freeContext(_rescaler);
        _rescaler = nullptr;
    }

    _need_rescale = true;
}

bool CXPlayerVideoRescaler::updateParameters(const CXPlayerVideoInfo & dst, const bool & flag)
{
    if (flag && _src == dst)
        return true;

    if (!flag && _dst == dst)
        return true;

    // 输入变更后跟输出一样或输出变更后跟输入一样
    if ((flag && dst == _dst) || (!flag && dst == _src))
    {
        if (nullptr != _rescaler)
        {
            sws_freeContext(_rescaler);
            _rescaler = nullptr;
        }
        _need_rescale = false;
        return true;
    }

    auto & tmp = flag ? _src : _dst;
    tmp = dst;

    _rescaler = sws_getCachedContext(_rescaler,
                                     _src._width, _src._height, _src._fmt,
                                     _dst._width, _dst._height, _dst._fmt,
                                     0, nullptr, nullptr, nullptr);
    if (nullptr == _rescaler)
    {
        xplayer_log_error("Cannot initialize the conversion context");
        return false;
    }

    _need_rescale = true;

    return true;
}

bool CXPlayerVideoRescaler::rescale(const AVFrame * src, AVFrame * dst)
{
    if (nullptr == src || nullptr == dst)
    {
        xplayer_log_warn("Input param is invalid");
        return false;
    }

    if (src->width != _src._width || src->height != _src._height || src->format != static_cast<int>(_src._fmt))
    {
        CXPlayerVideoInfo pvi(static_cast<AVPixelFormat>(src->format), src->width, src->height);
        if (!updateParameters(pvi))
        {
            xplayer_log_warn("Input changed");
            return false;
        }
    }

    if (!_need_rescale)
    {
        int ret = av_frame_ref(dst, src);
        if (0 != ret)
        {
            xplayer_log_warn("av_frame_ref failed, err: %s", xpu_ffmpeg_error(ret).c_str());
            return false;
        }

        return true;
    }

    if (nullptr == _rescaler)
    {
        xplayer_log_warn("rescaler is not open!");
        return false;
    }

    int ret = sws_scale_frame(_rescaler, dst, src);
    if (ret <= 0)
    {
        xplayer_log_error("sws_scale_frame failed, err: %s", xpu_ffmpeg_error(ret).c_str());
        return false;
    }

    return true;
}
