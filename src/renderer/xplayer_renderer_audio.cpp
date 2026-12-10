#include "xplayer_renderer_audio.h"
#include <vector>

#include "SDL2/SDL_audio.h"
#include "SDL2/SDL_timer.h"

#include "utils/xplayer_utils.h"
#include "utils/xplayer_log.h"

void CXPlayerAudioRender::devicesList(std::vector<std::string> & devices)
{
    auto cnt = SDL_GetNumAudioDevices(0);
    for (int i = 0; i < cnt; i++)
    {
        const char * name = SDL_GetAudioDeviceName(i, 0);
        devices.push_back(name);
    }
}

bool CXPlayerAudioRender::create(int sample_rate, int channels, int frame_size, int vol, const std::string & device)
{
    SDL_AudioSpec spec = {};
    spec.freq = sample_rate;
    spec.format = AUDIO_S16SYS;
    spec.channels = static_cast<Uint8>(channels);
    spec.samples = static_cast<Uint16>(frame_size);
    const char * tmp = device.empty() ? nullptr : device.c_str();
    _dev_id = SDL_OpenAudioDevice(tmp, 0, &spec, nullptr, 0);
    if (0 == _dev_id)
    {
        xplayer_log_error("Failed to open audio: %s", SDL_GetError());
        return false;
    }

    _volume.store(vol);
    SDL_PauseAudioDevice(_dev_id, 0);

    return true;
}

void CXPlayerAudioRender::destroy()
{
    if (_dev_id > 0u)
    {
        SDL_CloseAudioDevice(_dev_id);
        _dev_id = 0u;
    }
}

void CXPlayerAudioRender::setVolume(int vol)
{
    _volume.store(vol);
}

void CXPlayerAudioRender::mute(bool flag)
{
    if (_dev_id > 0u)
    {
        SDL_PauseAudioDevice(_dev_id, flag);
    }
}

bool CXPlayerAudioRender::renderer(uint8_t * data, int len)
{
    std::vector<uint8_t> cache(len, 0);
    SDL_MixAudioFormat(cache.data(), data, AUDIO_S16SYS, len, _volume.load());

    if (-1 == SDL_QueueAudio(_dev_id, cache.data(), static_cast<Uint32>(len)))
    {
        xplayer_log_error("Failed to queue audio: %s", SDL_GetError());
        return false;
    }

    const auto tmp = static_cast<Uint32>(len);
    Uint32 bytes = 0u;
    do 
    {
        bytes = SDL_GetQueuedAudioSize(_dev_id);
        if (bytes > tmp)
            SDL_Delay(1);
    } while (bytes > tmp && _dev_id > 0u);

    return true;
}
