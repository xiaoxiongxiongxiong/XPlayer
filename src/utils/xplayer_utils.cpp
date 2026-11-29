#include "xplayer_utils.h"

#include <cstring>
#include <cstdarg>
#include <chrono>
#include <fstream>
#include <inttypes.h>
#include <immintrin.h>

extern "C" {
#include "libavutil/pixfmt.h"
#include "libavutil/error.h"
}

#define XPLAYER_BUFF_MAX_LEN 256

static int64_t ctv_time_default_base();
static int64_t g_time_base_ms = ctv_time_default_base();

int64_t ctv_time_default_base()
{
    auto x = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch());
    auto y = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch());
    return x.count() - y.count();
}

std::string xpu_format_string(const char * fmt, ...)
{
    std::string str;
    va_list vl;

    va_start(vl, fmt);
    str = xpu_format_string(fmt, vl);
    va_end(vl);

    return str;
}

std::string xpu_format_string(const char * fmt, va_list vl)
{
    std::string str;
    char buff[XPLAYER_BUFF_MAX_LEN] = { 0 };

    va_list tmp;
    va_copy(tmp, vl);
    auto bytes = vsnprintf(buff, XPLAYER_BUFF_MAX_LEN, fmt, tmp);
    va_end(tmp);

    if (bytes < 0)
        return str;

    if (bytes >= XPLAYER_BUFF_MAX_LEN)
    {
        std::vector<char> cache(bytes + 1);
        vsnprintf(cache.data(), cache.size(), fmt, vl);
        str.assign(cache.data(), static_cast<size_t>(bytes));
    }
    else
        str.assign(buff, static_cast<size_t>(bytes));

    return str;
}

std::string xpu_ffmpeg_error(int code)
{
    char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
    av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, code);
    return std::string(buff);
}

bool xpu_file2str(const std::string & path, std::vector<char> & buff, std::string & err)
{
    std::string str;

    std::ifstream fd(path, std::ios::in | std::ios::binary);
    if (!fd.is_open())
    {
        err = xpu_format_string("%s", strerror(errno));
        return false;
    }

    fd.seekg(0, std::ios::end);
    const auto total_bytes = static_cast<size_t>(fd.tellg());
    fd.seekg(0, std::ios::beg);

    buff.resize(total_bytes);

    size_t read_bytes = 0;
    while (read_bytes < total_bytes)
    {
        fd.read(buff.data() + read_bytes, static_cast<std::streamsize>(total_bytes - read_bytes));
        std::streamsize bytes = fd.gcount();

        if (bytes == 0)
        {
            if (fd.eof())
            {
                err = xpu_format_string("File truncated: expect %zu bytes, actual %zu bytes", total_bytes, read_bytes);
                return false;
            }
            else if (fd.fail())
            {
                err = xpu_format_string("I/O read error: %s", strerror(errno));
                return false;
            }
        }

        read_bytes += static_cast<size_t>(bytes);
    }

    return true;
}

static void s162flt_normal(const uint8_t * data, int len, float * flt)
{
    auto samples = len / sizeof(int16_t);
    for (int i = 0; i < samples; i++)
    {
        int16_t tmp = static_cast<int16_t>(data[i * 2] | (data[i * 2 + 1] << 8));

        // 归一化到 [-1.0, 1.0]
        // 除以 32768.0f 而不是 32767.0f 是为了防止最大值溢出到 >1.0
        flt[i] = tmp / 32768.0f;
    }
}

static void flt2s16_normal(const float * flt, int len, uint8_t * data)
{
    for (int i = 0; i < len; ++i)
    {
        // 截断防止溢出
        float val = flt[i];
        if (val > 1.0f) val = 1.0f;
        if (val < -1.0f) val = -1.0f;

        // 放大并取整
        int32_t temp = static_cast<int32_t>(val * 32767.0f);
        int16_t sample = static_cast<int16_t>(temp);

        // 拆分为小端序字节
        data[i * 2] = static_cast<uint8_t>(sample & 0xFF);       // 低字节
        data[i * 2 + 1] = static_cast<uint8_t>((sample >> 8) & 0xFF); // 高字节
    }
}

void xpu_s162flt(const uint8_t * data, int len, float * flt)
{
    int samples = len / sizeof(int16_t);
    const float scale = 1.0f / 32768.0f;
    __m256 v_scale = _mm256_set1_ps(scale);
    int i = 0;

    for (; i + 8 <= samples; i += 8)
    {
        __m128i v_s16 = _mm_loadu_si128(reinterpret_cast<const __m128i *>(data + i * 2));
        __m256i v_s32 = _mm256_cvtepi16_epi32(v_s16);
        __m256 v_flt = _mm256_cvtepi32_ps(v_s32);
        v_flt = _mm256_mul_ps(v_flt, v_scale);
        _mm256_store_ps(flt + i, v_flt);
    }

    if (i < samples)
    {
        const auto bytes = static_cast<int>(i * sizeof(int16_t));
        s162flt_normal(data + bytes, len - bytes, flt + i);
    }
}

void xpu_flt2s16(const float * flt, int len, uint8_t * data)
{
    int i = 0;
    __m256 v_max = _mm256_set1_ps(1.0f);
    __m256 v_min = _mm256_set1_ps(-1.0f);
    __m256 v_scale = _mm256_set1_ps(32767.0f);
    __m256i v_zero = _mm256_setzero_si256();
    const __m256i v_perm_mask = _mm256_set_epi32(0, 0, 2, 0, 0, 0, 0, 0);

    for (; i + 8 <= len; i += 8)
    {
        __m256 v_flt = _mm256_loadu_ps(flt + i);
        v_flt = _mm256_min_ps(v_flt, v_max);
        v_flt = _mm256_max_ps(v_flt, v_min);

        v_flt = _mm256_mul_ps(v_flt, v_scale);

        // 核心：cvtps_epi32 执行的是 Round to Nearest Even
        __m256i v_s32 = _mm256_cvtps_epi32(v_flt);

        // packs_epi32 执行的是饱和处理 (Saturate)
        __m256i v_s16_256 = _mm256_packs_epi32(v_s32, v_zero);
        v_s16_256 = _mm256_permute4x64_epi64(v_s16_256, _MM_SHUFFLE(0, 0, 2, 0));

        __m128i v_s16 = _mm256_castsi256_si128(v_s16_256);
        _mm_storeu_si128(reinterpret_cast<__m128i *>(data + i * 2), v_s16);
    }

    if (i < len)
    {
        const auto bytes = static_cast<int>(i * sizeof(int16_t));
        flt2s16_normal(flt + i, len - i, data + bytes);
    }
}

std::string xpu_time2str(int64_t ms)
{
    std::string str;

    auto hour = ms / 1000 / 3600;
    auto minute = ms / 1000 % 3600 / 60;
    auto sec = ms / 1000 % 3600 % 60;
    auto msec = ms % 1000;

    str = xpu_format_string("%02d:%02d:%02d.%03d", hour, minute, sec, msec);

    return str;
}

std::string xpu_ms2str(int64_t ms)
{
    std::string str;

    auto seconds = static_cast<time_t>(ms / 1000);
    std::tm * bt = std::localtime(&seconds);

    str = xpu_format_string(
        "%04d:%02d:%02d %02d:%02d:%02d.%03d",
        bt->tm_year + 1900,
        bt->tm_mon + 1,
        bt->tm_mday,
        bt->tm_hour,
        bt->tm_min,
        bt->tm_sec,
        static_cast<int>(ms % 1000)
    );

    return str;
}

int64_t xpu_time_ms()
{
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch());
    return g_time_base_ms + ms.count();
}

XPLAYER_PIXEL_FORMAT_TYPE xpu_f2x(int format)
{
    XPLAYER_PIXEL_FORMAT_TYPE type = XPLAYER_PIXEL_FORMAT_NONE;

    switch (format)
    {
    case AV_PIX_FMT_YUV420P:
        type = XPLAYER_PIXEL_FORMAT_YUV420P;
        break;
    case AV_PIX_FMT_YUYV422:
        type = XPLAYER_PIXEL_FORMAT_YUY2;
        break;
    case AV_PIX_FMT_UYVY422:
        type = XPLAYER_PIXEL_FORMAT_UYVY;
        break;
    case AV_PIX_FMT_YVYU422:
        type = XPLAYER_PIXEL_FORMAT_YVYU;
        break;
    case AV_PIX_FMT_YUV420P10:
        type = XPLAYER_PIXEL_FORMAT_YUV420P10;
        break;
    case AV_PIX_FMT_NV12:
        type = XPLAYER_PIXEL_FORMAT_NV12;
        break;
    case AV_PIX_FMT_NV21:
        type = XPLAYER_PIXEL_FORMAT_NV21;
        break;
    case AV_PIX_FMT_P010:
        type = XPLAYER_PIXEL_FORMAT_P010;
        break;
    default:
        break;
    }

    return type;
}

int xpu_x2f(XPLAYER_PIXEL_FORMAT_TYPE format)
{
    int type = AV_PIX_FMT_NONE;

    switch (format)
    {
    case XPLAYER_PIXEL_FORMAT_YUV420P:
        type = AV_PIX_FMT_YUV420P;
        break;
    case XPLAYER_PIXEL_FORMAT_YUY2:
        type = AV_PIX_FMT_YUYV422;
        break;
    case XPLAYER_PIXEL_FORMAT_UYVY:
        type = AV_PIX_FMT_UYVY422;
        break;
    case XPLAYER_PIXEL_FORMAT_YVYU:
        type = AV_PIX_FMT_YVYU422;
        break;
    case XPLAYER_PIXEL_FORMAT_YUV420P10:
        type = AV_PIX_FMT_YUV420P10;
        break;
    case XPLAYER_PIXEL_FORMAT_NV12:
        type = AV_PIX_FMT_NV12;
        break;
    case XPLAYER_PIXEL_FORMAT_NV21:
        type = AV_PIX_FMT_NV21;
        break;
    case XPLAYER_PIXEL_FORMAT_P010:
        type = AV_PIX_FMT_P010;
        break;
    default:
        break;
    }

    return type;
}

