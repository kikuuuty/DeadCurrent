#pragma once
#include "game.hpp"
#include <windows.h>
#include <xaudio2.h>
#include <wrl/client.h>
namespace dc {
class Audio {
    Microsoft::WRL::ComPtr<IXAudio2> engine;
    IXAudio2MasteringVoice *master{};
    std::array<IXAudio2SourceVoice *, 32> voices{};
    std::vector<int16_t> clips[(int)Sound::Count];
    std::vector<int16_t> room;
    IXAudio2SourceVoice* roomVoice{};
    unsigned cadence{};
    WAVEFORMATEX format{};
    UINT32 channels = 0;
    std::vector<float> matrix;
    size_t next = 0;

  public:
    Audio();
    ~Audio();
    void play(const Game &g);
    bool active() const { return master != nullptr; }
};
} // namespace dc
