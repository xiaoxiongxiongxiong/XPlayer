#ifndef __XPLAYER_DECODER_PARAMS_H__
#define __XPLAYER_DECODER_PARAMS_H__

#include <string>

template <typename T>
class CXPlayerDecoderParam
{
public:
	void init(const std::string & k, const T & v)
	{
		key = k;
		val = v;
		default_val = v;
	}

public:
	// 是否存在标记
	bool flag;

	// 默认值
	T default_val;
	// 设定值
	T val;
	// 关键字
	std::string key;
};

class CXPlayerDecoderParams
{
public:
	CXPlayerDecoderParams();
	~CXPlayerDecoderParams() = default;

	// 解析
	bool parse(const std::string & specs);

private:
	// 初始化参数
	void initParams();

public:
	/**
     * @brief  是否启用零拷贝功能，直接GPU对GPU
     * @param  xplayer_zero_copy
     * @date   2026/12/08
     */
	CXPlayerDecoderParam<bool> _zero_copy = { true };
};

#endif
