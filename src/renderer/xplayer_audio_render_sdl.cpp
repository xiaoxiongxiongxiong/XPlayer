#include "xplayer_audio_render_sdl.h"
#include <vector>

#include "SDL2/SDL_audio.h"
#include "SDL2/SDL_timer.h"

#include "utils/xplayer_utils.h"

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
    spec.channels = channels;
    spec.samples = frame_size;
    const char * tmp = device.empty() ? nullptr : device.c_str();
    _dev_id = SDL_OpenAudioDevice(tmp, 0, &spec, nullptr, 0);
    if (0 == _dev_id)
    {
        _err = xpu_format_string("Failed to open audio: %s", SDL_GetError());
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
        _err = xpu_format_string("Failed to queue audio: %s", SDL_GetError());
        return false;
    }

    Uint32 bytes = 0u;
    do 
    {
        bytes = SDL_GetQueuedAudioSize(_dev_id);
        if (bytes > len)
            SDL_Delay(1);
    } while (bytes > len && _dev_id > 0u);

    return true;
}

const char * CXPlayerAudioRender::err() const
{
    return _err.c_str();
}
