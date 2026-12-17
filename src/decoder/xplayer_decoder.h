#ifndef __XPLAYER_DECODER_H__
#define __XPLAYER_DECODER_H__

#include "xplayer_definitions.h"
#include "xplayer_decoder_params.h"

struct ID3D11Device;
typedef struct AVCodecParameters AVCodecParameters;
typedef struct AVCodecContext AVCodecContext;
typedef struct AVCodec AVCodec;
typedef struct AVPacket AVPacket;

class ICXPlayerDecoder
{
public:
	ICXPlayerDecoder() = default;
	virtual ~ICXPlayerDecoder() = default;

    // 创建解码器
    virtual bool create(const AVCodecParameters * codec_par, const std::string & specs = "") = 0;
    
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
    // 初始化解码器上下文
    bool initCodecContext(const AVCodecParameters * codec_par, const AVCodec *& codec, const std::string & specs);

protected:
    // 解码器实例
    AVCodecContext * _ctx = nullptr;

    // 解码器特有参数
    CXPlayerDecoderParams _xdp;
};

class CXPlayerDecoderFactory
{
public:
    // 创建解码器实例
    static std::unique_ptr<ICXPlayerDecoder> create(
        XPLAYER_DECODER_TYPE type, 
        const AVCodecParameters * codec_par,
        const std::string & specs = ""
    );
};

#endif
