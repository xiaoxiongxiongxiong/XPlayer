#ifndef __XPLAYER_DECODER_H__
#define __XPLAYER_DECODER_H__

#include <cstdbool>
#include <string>
#include "xplayer_definitions.h"

struct ID3D11Device;
typedef struct AVCodecParameters AVCodecParameters;
typedef struct AVCodecContext AVCodecContext;
typedef struct AVPacket AVPacket;

class ICXPlayerDecoder
{
public:
	ICXPlayerDecoder() = default;
	virtual ~ICXPlayerDecoder() = default;

    // 创建解码器
    virtual bool create(const AVCodecParameters * codec_par) = 0;
    
    // 销毁解码器
    virtual void destroy();

    // 获取底层硬件设备
    virtual ID3D11Device * getID3D11Device() = 0;

    // 清理残余数据
    virtual bool clear();

    // 发包
    virtual bool send(const AVPacket * pkt);
    
    // 收帧
    virtual bool recv(AVFrame * frm, bool & got, bool & over);

    // 获取解码器类型
    virtual XPLAYER_DECODER_TYPE getType() const = 0;

protected:
    // 解码器实例
    AVCodecContext * _ctx = nullptr;
};

class CXPlayerDecoderFactory
{
public:
    // 创建解码器实例
    static ICXPlayerDecoder * create(XPLAYER_DECODER_TYPE type, const AVCodecParameters * codec_par);

    // 销毁解码器实例
    static void destroy(ICXPlayerDecoder * decoder);
};

#endif
