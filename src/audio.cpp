#include "audio.hpp"
#include "brain.hpp"
namespace dc {
Audio::Audio() {
    if (FAILED(XAudio2Create(&engine)) || FAILED(engine->CreateMasteringVoice(&master)))
        return;
    XAUDIO2_VOICE_DETAILS detail{};
    master->GetVoiceDetails(&detail);
    channels = detail.InputChannels;
    matrix.resize(channels);
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = 44100;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = 88200;
    for (auto &voice : voices)
        engine->CreateSourceVoice(&voice, &format);
    Rng rng;
    constexpr float duration[] = {.43f, .32f, .56f, .62f, .23f, .21f, .36f, .33f, .32f, .07f, .36f, .63f,
                                  .075f,.14f,.12f,.19f,.14f,.10f,.18f,.21f,.24f,.80f};
    static_assert(std::size(duration) == (int)Sound::Count);
    for (int i = 0; i < (int)Sound::Count; i++) {
        int n = int(duration[i] * 44100);
        auto &clip = clips[i];
        clip.resize(n);
        float lp = 0, phase = 0;
        for (int j = 0; j < n; j++) {
            float t = j / 44100.f, u = (float)j / n, white = rng.range(-1, 1);
            lp += .18f * (white - lp);
            float a = 0;
            if (i <= 2 || i == 7) {
                float base = i == 0 ? 142.f : i == 1 ? 97.f : i == 2 ? 65.f : 189.f;
                phase += 2 * pi * base * (.62f + 2 * std::exp(-t * 30)) / 44100;
                a = (.63f * std::sin(phase) * std::exp(-t * (i==2?18:34)) + lp * 2.1f * std::exp(-u * 6.4f) +
                     white * .73f * std::exp(-t * 105));
                // Two distinct early reflections from the bay walls; a quiet metal return at the end.
                for(int delay:{1737,3220})if(j>=delay)a+=clip[j-delay]/32768.f*(delay==1737?.23f:.12f);
                a+=std::sin(t*5267)*.075f*std::exp(-std::abs(t-.075f)*81);
            } else if (i == 3)
                a = (white * .39f + std::sin(t * 7123) * .15f) *
                    (std::exp(-t * 43) + std::exp(-std::abs(t - .31f) * 56) +
                     std::exp(-std::abs(t - .51f) * 70));
            else if (i == 4)
                a = (std::sin(t * 6712) + .43f * std::sin(t * 10591) + white * .7f) * std::exp(-u * 8) * .43f;
            else if (i == 5)
                a = (lp * 1.4f + std::sin(t * 310) * .32f) * std::exp(-u * 7.4f)+
                    .18f*white*std::exp(-std::abs(t-.054f)*62)+.08f*std::sin(t*1633)*std::exp(-t*27);
            else if (i == 8)
                a = (lp * 1.9f + std::sin(t * 263) * .5f) * std::exp(-u * 5)+.22f*std::sin(2*pi*(1160*t-750*t*t))*std::exp(-t*12);
            else if(i >= (int)Sound::StoneHit){
                if(i==(int)Sound::StoneHit)
                    a=(lp*.87f+.21f*std::sin(t*1750))*std::exp(-t*48)+white*.16f*std::exp(-std::abs(t-.045f)*60);
                else if(i==(int)Sound::JointPop)
                    a=(white*.72f+.31f*std::sin(t*2760))*std::exp(-t*85)+lp*.47f*std::exp(-t*20);
                else{
                    phase+=2*pi*(46+98*std::exp(-t*19))/44100;
                    a=.82f*std::sin(phase)*std::exp(-t*8)+lp*2.5f*std::exp(-t*9)+white*.63f*std::exp(-t*63);
                    if(j>3440)a+=clip[j-3440]/32768.f*.22f;
                }
            } else if (i >= (int)Sound::Unlatch) {
                // Short transients, not a prerecorded reload: cancellation silences future contacts.
                if(i==(int)Sound::Unlatch)
                    a=(white*.32f+.13f*std::sin(2*pi*1580*t))*std::exp(-t*115);
                else {
                    bool lock=i>=(int)Sound::CellLock;
                    int gun=(i-(int)Sound::CellSeat)%3;
                    float hz=gun==0?1140.f:gun==1?685.f:315.f;
                    float body=gun==0?290.f:gun==1?175.f:92.f;
                    a=.38f*(white-lp)*std::exp(-t*(lock?185:100))+
                      (lock?.16f:.45f)*std::sin(2*pi*body*t)*std::exp(-t*(gun==2?36:64))+
                      (lock?.29f:.14f)*std::sin(2*pi*hz*t)*std::exp(-t*(gun==0?34:70));
                    if(gun==2 && lock && t>.026f)
                        a+=(lp+.18f*std::sin(2*pi*420*t))*std::exp(-(t-.026f)*90);
                }
            } else {
                float base = i == 6 ? 460.f : i == 9 ? 790.f : i == 10 ? 230.f : 150.f;
                phase += 2 * pi * base * std::pow(1.26f, std::floor(u * 4)) / 44100;
                a = (std::sin(phase) + .23f * std::sin(phase * 2)) * .4f * std::exp(-u * 4);
            }
            clip[j] =
                (int16_t)(std::tanh(a * 1.3f) * 25500 * std::min(1.f, t * 2500) * std::min(1.f, (1 - u) * 40));
        }
    }
    // Seamless plant bed. The vane pass and motor harmonics use integral cycle counts.
    int period=44100*4;room.resize(period);
    float air=0;
    for(int j=0;j<period;j++){float t=j/44100.f;air+=.025f*(rng.range(-1,1)-air);
        float blend=clamp(std::min(j,period-1-j)/1300.f,0.f,1.f);
        float fan=.27f*std::sin(2*pi*49*t)+.085f*std::sin(2*pi*98*t)+.04f*std::sin(2*pi*197*t);
        room[j]=(int16_t)(12500*(fan+blend*air*(.60f+.28f*std::sin(2*pi*3.25f*t))));}
    if(SUCCEEDED(engine->CreateSourceVoice(&roomVoice,&format))){XAUDIO2_BUFFER b{};b.AudioBytes=(UINT32)room.size()*2;
        b.pAudioData=(const BYTE*)room.data();b.LoopCount=XAUDIO2_LOOP_INFINITE;roomVoice->SetVolume(.16f);
        roomVoice->SubmitSourceBuffer(&b);roomVoice->Start();}
}
Audio::~Audio() {
    if(roomVoice)roomVoice->DestroyVoice();
    for (auto v : voices)
        if (v)
            v->DestroyVoice();
    if (master)
        master->DestroyVoice();
}
void Audio::play(const Game &g) {
    if (!master)
        return;
    master->SetVolume(g.cfg[Volume] * .64f);
    if(roomVoice)roomVoice->SetVolume(g.mode==Mode::Playing?.105f+.075f*sat((g.player.p.z+21)/44):.088f);
    for (auto &event : g.sounds) {
        IXAudio2SourceVoice *v = nullptr;
        for (size_t j = 0; j < voices.size(); j++) {
            auto p = voices[next++ % voices.size()];
            if (!p)
                continue;
            XAUDIO2_VOICE_STATE state{};
            p->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if (!state.BuffersQueued) {
                v = p;
                break;
            }
        }
        if (!v)
            continue;
        const Enemy* watching=g.observing()?g.rival(g.watch):nullptr;
        auto heard=event.local?Acoustic{1,0}:acoustics(g.world,event.p,watching?g.spectatorEye():g.eye(),watching?rotation(watching->yaw).r:g.camera().r,event.sound);
        float gain=heard.gain,pan=heard.pan;if(!gain)continue;
        std::fill(matrix.begin(), matrix.end(), 0.f);
        matrix[0] = channels > 1 ? std::sqrt((1 - pan) * .5f) : 1;
        if (channels > 1)
            matrix[1] = std::sqrt((1 + pan) * .5f);
        v->SetOutputMatrix(master, 1, channels, matrix.data());
        ++cadence;float pitch=.97f+.011f*(cadence%7);
        if(event.sound==Sound::Step)pitch*=g.player.p.y>2.f?1.31f:(cadence%2?.94f:1.04f);
        v->SetFrequencyRatio(pitch);
        v->SetVolume(gain * (event.sound == Sound::Step ? .46f : 1));
        // The public reload cue is unchanged. For the player's mix the short onset
        // is followed by separate frame-synchronous release, seat and lock cues.
        auto &clip = clips[(int)(event.sound==Sound::Reload&&event.local?Sound::Click:event.sound)];
        XAUDIO2_BUFFER b{};
        b.Flags = XAUDIO2_END_OF_STREAM;
        b.AudioBytes = (UINT32)(clip.size() * 2);
        b.pAudioData = (const BYTE *)clip.data();
        if (SUCCEEDED(v->SubmitSourceBuffer(&b)))
            v->Start();
    }
}
} // namespace dc
