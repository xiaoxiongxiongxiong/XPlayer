#include "xplayer_decoder_params.h"
#include "xplayer_param_parser.h"
#include "xplayer_log.h"

CXPlayerDecoderParams::CXPlayerDecoderParams()
{
    initParams();
}

bool CXPlayerDecoderParams::parse(const std::string & specs)
{
    CXPlayerParser xp{};
    if (!xp.parse(specs, ':', '=', XPLAYER_PARSER_ALL))
    {
        xplayer_log_warn("Parse '%s' failed", specs.c_str());
        return false;
    }

    _zero_copy.val = xp.get(_zero_copy.key, _zero_copy.default_val);

    return true;
}

void CXPlayerDecoderParams::initParams()
{
    _zero_copy.init("xplayer_zero_copy", true);
}
