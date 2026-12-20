#include "AudioManager.h"
#include "RuntimeAssets.h"
#include <allegro5/allegro.h>
#include <allegro5/allegro_acodec.h>
#include <cstdint>
#include <cstdlib>
#include <fstream>

namespace {
constexpr float pi = 3.14159265f;
constexpr const char* dryFireFile = "sfxmint-gun-dry-fire-04.wav";
constexpr std::array<const char*, static_cast<std::size_t>(Event::Count)> cues{
    "ready.wav", "countdown.wav", "fire.wav", "gunshot.wav",
    "impact.wav", "victory.wav", "defeat.wav", "empty.wav", "glass.wav", "part_land.wav",
    "body_land.wav", "ground_impact.wav", nullptr, nullptr, nullptr
};
}

ALLEGRO_SAMPLE* AudioManager::tone(float seconds, float frequency, int mode) {
    const auto frames = static_cast<unsigned>(44100 * seconds);
    auto* data = static_cast<int16_t*>(al_malloc(frames * sizeof(int16_t)));
    if (!data) return nullptr;

    unsigned seed = 12;
    for (unsigned i = 0; i < frames; ++i) {
        const float time = i / 44100.f;
        seed = seed * 1664525u + 1013904223u;
        const float noise = float((seed >> 16) & 65535) / 32768.f - 1;
        const float envelope = std::exp(-time * (mode == 1 ? 20 : 8));
        const float phase = 2 * pi * frequency * time;
        const float wave = mode == 1
            ? noise * .7f + std::sin(phase) * .3f
            : std::sin(phase) + .25f * std::sin(2 * phase);
        data[i] = static_cast<int16_t>(std::clamp(wave * envelope, -1.f, 1.f) * 18000);
    }
    auto* sample = al_create_sample(data, frames, 44100, ALLEGRO_AUDIO_DEPTH_INT16,
                                    ALLEGRO_CHANNEL_CONF_1, true);
    if (!sample) al_free(data);
    return sample;
}

// A short mechanical impact, followed by a quieter release. No blast or long tail.
ALLEGRO_SAMPLE* AudioManager::makeDryFire() {
    constexpr unsigned rate=44100, frames=rate*7/100;
    auto* data=static_cast<int16_t*>(al_malloc(frames*sizeof(int16_t)));
    if (!data) return nullptr;
    unsigned seed=17;
    float prior=0.f;
    for (unsigned i=0;i<frames;++i) {
        const float t=float(i)/rate;
        seed=seed*1664525u+1013904223u;
        const float noise=float((seed>>16)&65535)/32768.f-1.f;
        const float edge=(noise-prior)*.5f;
        prior=noise;
        const float strike=(.42f*edge+.24f*std::sin(2*pi*1750*t)+.26f*std::sin(2*pi*720*t))
            *std::exp(-t*260.f);
        const float after=t-.013f;
        const float release=after>0 ? (.15f*edge+.10f*std::sin(2*pi*2300*after))
            *std::exp(-after*310.f) : 0.f;
        data[i]=static_cast<int16_t>((strike+release)*30000.f);
    }
    auto* sample=al_create_sample(data,frames,rate,ALLEGRO_AUDIO_DEPTH_INT16,ALLEGRO_CHANNEL_CONF_1,true);
    if (!sample) al_free(data);
    return sample;
}

ALLEGRO_SAMPLE* AudioManager::makeTrailBell() {
    constexpr unsigned rate=44100, frames=rate*3;
    auto* data=static_cast<int16_t*>(al_malloc(frames*sizeof(int16_t)));
    if (!data) return nullptr;
    for (unsigned i=0;i<frames;++i) {
        const float t=float(i)/rate;
        const float strike=1.f-std::exp(-t*920.f);
        const float tone=.55f*std::sin(2*pi*292.f*t)*std::exp(-t*1.8f)
                        +.27f*std::sin(2*pi*493.f*t)*std::exp(-t*2.5f)
                        +.12f*std::sin(2*pi*793.f*t)*std::exp(-t*4.2f)
                        +.06f*std::sin(2*pi*1261.f*t)*std::exp(-t*10.f);
        data[i]=static_cast<int16_t>(tone*strike*21500.f);
    }
    auto* sample=al_create_sample(data,frames,rate,ALLEGRO_AUDIO_DEPTH_INT16,ALLEGRO_CHANNEL_CONF_1,true);
    if (!sample) al_free(data);
    return sample;
}

ALLEGRO_SAMPLE* AudioManager::glassBreak() {
    constexpr unsigned rate=44100, frames=rate*28/100;
    auto* pcm=static_cast<int16_t*>(al_malloc(frames*sizeof(int16_t)));
    if (!pcm) return nullptr;

    unsigned seed=47;
    float last=0;
    for (unsigned i=0;i<frames;++i) {
        const float time=float(i)/rate;
        seed=seed*1664525u+1013904223u;
        const float noise=float((seed>>16)&65535)/32768.f-1.f;
        float value=(noise-last)*std::exp(-time*142.f)*.38f;
        last=noise;
        for(int fragment=0;fragment<6;++fragment) {
            const float t=time-.009f*fragment-.003f*(fragment%2);
            if (t<0) continue;
            const float pitch=1750.f+421.f*fragment;
            value+=std::sin(t*2*pi*pitch)*std::exp(-t*(28.f+4.f*fragment))*.19f;
        }
        pcm[i]=static_cast<int16_t>(std::clamp(value,-1.f,1.f)*18500);
    }
    auto* sample=al_create_sample(pcm,frames,rate,ALLEGRO_AUDIO_DEPTH_INT16,ALLEGRO_CHANNEL_CONF_1,true);
    if (!sample) al_free(pcm);
    return sample;
}

ALLEGRO_SAMPLE* AudioManager::transient(float seconds,float delay,float frequency,float decay) {
    constexpr unsigned rate=44100;
    const unsigned frames=unsigned(rate*seconds);
    auto* data=static_cast<int16_t*>(al_malloc(frames*sizeof(int16_t)));
    if (!data) return nullptr;
    unsigned noise=143;
    float softened=0;
    for (unsigned i=0;i<frames;++i) {
        const float t=float(i)/rate-delay;
        noise=noise*1664525u+1013904223u;
        softened=(softened*4+float((noise>>16)&65535)/32768.f-1)/5;
        const float envelope=t<0 ? 0 : (1-std::exp(-t*540))*std::exp(-t*decay);
        data[i]=static_cast<int16_t>((.58f*softened+.42f*std::sin(t*2*pi*frequency))*envelope*16300);
    }
    auto* sample=al_create_sample(data,frames,rate,ALLEGRO_AUDIO_DEPTH_INT16,ALLEGRO_CHANNEL_CONF_1,true);
    if (!sample) al_free(data);
    return sample;
}

ALLEGRO_SAMPLE* AudioManager::makeMusic() {
    constexpr unsigned frames = 44100 * 8;
    auto* data = static_cast<int16_t*>(al_malloc(frames * sizeof(int16_t)));
    if (!data) return nullptr;

    constexpr std::array<float, 8> notes{55, 55, 65.406f, 49, 55, 73.416f, 65.406f, 49};
    for (unsigned i = 0; i < frames; ++i) {
        const float time = i / 44100.f;
        const float frequency = notes[static_cast<unsigned>(time * 2) % notes.size()];
        const float phase = 2 * pi * frequency * time;
        const float pulse = std::exp(-std::fmod(time, .5f) * 8);
        const float wave = (.32f * std::sin(phase) + .10f * std::sin(2 * phase)) * pulse
                         + .07f * std::sin(2 * pi * 110 * time);
        const float edge = std::min(1.f, std::min(time, 8 - time) * 15);
        data[i] = static_cast<int16_t>(wave * edge * 18000);
    }
    auto* sample = al_create_sample(data, frames, 44100, ALLEGRO_AUDIO_DEPTH_INT16,
                                    ALLEGRO_CHANNEL_CONF_1, true);
    if (!sample) al_free(data);
    return sample;
}

AudioManager::Sound AudioManager::load(const std::filesystem::path& filename) {
    const auto path = assets.resolve(std::filesystem::path("assets/audio") / filename);
    const auto name = path.u8string();
    std::error_code error;
    const bool exists = std::filesystem::is_regular_file(path, error);
    auto* sample = exists ? al_load_sample(name.c_str()) : nullptr;
    auto& log = assets.log();
    log << "Audio " << name << ": ";
    if (sample) {
        log << "LOADED " << al_get_sample_frequency(sample) << " Hz, "
            << al_get_channel_count(al_get_sample_channels(sample)) << " channels, "
            << al_get_sample_length(sample) << " frames\n";
    } else {
        log << (exists ? "DECODE FAILED" : "UNAVAILABLE")
            << (error ? " (" + error.message() + ")" : "") << '\n';
    }
    return {sample, sample != nullptr};
}

void AudioManager::init() {
    const bool installed = al_install_audio();
    const bool codecs = al_init_acodec_addon();
    const bool mixer = installed && al_reserve_samples(32);
    assets.log() << "Audio device: " << (installed ? "OK" : "FAILED")
                 << " | Codec addon: " << (codecs ? "OK" : "FAILED")
                 << " | Mixer: " << (mixer ? "OK" : "FAILED") << '\n';
    enabled = mixer;
    if (!enabled) return;

    constexpr std::array<float, 12> frequencies{110,210,440,75,95,520,65,180,180,144,66,217};
    for (std::size_t i = 0; i < samples.size(); ++i) {
        if (!cues[i]) continue;
        samples[i] = load(cues[i]);
        if (!samples[i].sample) {
            if (i==static_cast<std::size_t>(Event::Glass)) samples[i].sample=glassBreak();
            else if (i>=static_cast<std::size_t>(Event::PartLand))
                samples[i].sample=transient(.22f,0,frequencies[i],i==10 ? 19.f : 33.f);
            else samples[i].sample=tone(i==3 ? .24f : .16f,frequencies[i],i==3 || i==4);
            assets.log() << "Audio fallback " << cues[i] << ": "
                         << (samples[i].sample ? "SYNTHESIZED" : "FAILED") << '\n';
        }
    }
    dryFire=load(dryFireFile);
    if (!dryFire.sample) dryFire.sample=makeDryFire();
    trailBell.sample=makeTrailBell();
    echo.sample=transient(.23f,.037f,115.f,16.f);
    fabric=load("fabric.wav");
    if (!fabric.sample) fabric.sample=transient(.15f,.008f,272.f,36.f);
    heartbeat = load("heartbeat.wav");
    if (!heartbeat.sample) {
        heartbeat.sample = tone(.16f, 55, 0);
        assets.log() << "Audio fallback heartbeat.wav: "
                     << (heartbeat.sample ? "SYNTHESIZED" : "FAILED") << '\n';
    }
    music = load("music.wav");
    if (!music.sample) {
        music.sample = makeMusic();
        assets.log() << "Audio fallback music.wav: "
                     << (music.sample ? "SYNTHESIZED" : "FAILED") << '\n';
    }
    wind = load("wind.ogg");
    if (!wind.sample) wind.sample = makeWind();
    readyVoice = attach(samples[static_cast<std::size_t>(Event::Ready)]);
    pulseVoice = attach(heartbeat);
    tickVoice = attach(samples[static_cast<std::size_t>(Event::Tick)]);
    windVoice = attach(wind);
    musicVoice = attach(music);
    const auto ready = samples[static_cast<std::size_t>(Event::Ready)];
    if (readyVoice && ready.recorded) {
        const auto frames = static_cast<unsigned>(al_get_sample_frequency(ready.sample)*.34f);
        al_set_sample_instance_length(readyVoice, std::min(frames, al_get_sample_length(ready.sample)));
    }
    for (auto* loop : {windVoice, musicVoice}) {
        if (!loop) continue;
        al_set_sample_instance_gain(loop, 0);
        al_set_sample_instance_playmode(loop, ALLEGRO_PLAYMODE_LOOP);
        al_play_sample_instance(loop);
    }
    if (auto* bus = al_get_default_mixer()) {
        al_set_mixer_gain(bus, .76f);
        if (const char* filename=std::getenv("HIGHNOON_QA_AUDIO_WAV");
            filename && *filename && al_get_mixer_depth(bus)==ALLEGRO_AUDIO_DEPTH_FLOAT32) {
            mixRate=al_get_mixer_frequency(bus);
            mixChannels=al_get_channel_count(al_get_mixer_channels(bus));
            capturedMix.resize(12*mixRate*mixChannels);
            if (al_set_mixer_postprocess_callback(bus,captureMix,this))
                capturePath=assets.dataPath(filename);
            else capturedMix.clear();
        }
    }
}

void AudioManager::playSound(Sound sound, const char* name, float gain,
                             ALLEGRO_PLAYMODE mode, const char* trigger,float speed) {
    const char* status = "UNAVAILABLE";
    if (muted) status = "MUTED";
    else if (enabled && sound.sample) {
        status = al_play_sample(sound.sample, gain, 0, speed, mode, nullptr)
            ? "QUEUED" : "FAILED";
    }
    assets.log() << "Playback " << trigger << ' ' << name << ": " << status
                 << (sound.recorded ? " (recording)" : sound.sample ? " (synthesized)" : "")
                 << '\n';
}

void AudioManager::play(Event event, float gain, const char* trigger) {
    const bool nickel = event==Event::ShotNickel, brass = event==Event::ShotBrass;
    if (nickel || brass) event=Event::Shot;
    const auto index = static_cast<std::size_t>(event);
    if (index>=samples.size() || !cues[index]) return;
    if (event==Event::Ready) {
        playVoice(readyVoice,samples[index],cues[index],trigger,gain*.85f);
        return;
    }
    const bool combat=event==Event::Shot || event==Event::Impact || index>=static_cast<std::size_t>(Event::PartLand);
    const float phase=float((++variation*17u)%13u)/12.f;
    const float stylePitch=nickel ? 1.12f : brass ? .89f : 1.f;
    const float speed=combat ? (.96f+phase*.08f)*stylePitch : 1.f;
    if (combat) gain*=feelVolume*(.92f+.12f*phase);
    if (event==Event::Shot) gain=std::min(gain*.78f,.83f);
    if (event==Event::Impact) gain*=.66f;
    if (event==Event::BodyLand || event==Event::GroundImpact) gain*=event==Event::BodyLand ? .54f : .32f;
    playSound(samples[index],cues[index],gain,ALLEGRO_PLAYMODE_ONCE,trigger,speed);
    if (event==Event::Shot) playSound(echo,"shot_echo",gain*(brass ? .36f : nickel ? .21f : .29f),ALLEGRO_PLAYMODE_ONCE,trigger,2-speed);
    if (event==Event::Impact) playSound(fabric,"fabric_impact",gain*.25f,ALLEGRO_PLAYMODE_ONCE,trigger,2-speed);
}

ALLEGRO_SAMPLE* AudioManager::makeWind() {
    constexpr unsigned rate = 44100, duration = 8, frames = rate*duration;
    auto* pcm = static_cast<int16_t*>(al_malloc(frames*sizeof(int16_t)));
    if (!pcm) return nullptr;
    unsigned noise = 4331;
    float low = 0, mid = 0;
    for (unsigned frame = 0; frame < frames; ++frame) {
        const float time = float(frame)/rate;
        noise = noise*1664525u + 1013904223u;
        const float source = float((noise>>16)&65535)/32768.f - 1.f;
        low += .009f*(source-low);
        mid += .033f*(source-mid);
        const float gust = .63f + .22f*std::sin(2*pi*time/duration) + .09f*std::cos(6*pi*time/duration);
        const float edge = std::min(1.f, std::min(time,duration-time)*6.f);
        pcm[frame] = int16_t(std::clamp((low*.77f + (mid-low)*.32f)*gust*edge, -.9f, .9f)*29000);
    }
    auto* sample = al_create_sample(pcm, frames, rate, ALLEGRO_AUDIO_DEPTH_INT16, ALLEGRO_CHANNEL_CONF_1, true);
    if (!sample) al_free(pcm);
    return sample;
}

ALLEGRO_SAMPLE_INSTANCE* AudioManager::attach(Sound sound) {
    if (!enabled || !sound.sample) return nullptr;
    auto* voice = al_create_sample_instance(sound.sample);
    if (voice && !al_attach_sample_instance_to_mixer(voice, al_get_default_mixer())) {
        al_destroy_sample_instance(voice);
        return nullptr;
    }
    return voice;
}

void AudioManager::playVoice(ALLEGRO_SAMPLE_INSTANCE* voice, Sound sound, const char* cue,
                             const char* trigger, float gain, float speed) {
    const char* status = muted ? "MUTED" : "UNAVAILABLE";
    if (voice && !muted) {
        al_stop_sample_instance(voice);
        al_set_sample_instance_position(voice, 0);
        al_set_sample_instance_gain(voice, gain);
        al_set_sample_instance_speed(voice, speed);
        status = al_play_sample_instance(voice) ? "QUEUED" : "FAILED";
    }
    assets.log()<<"Playback "<<trigger<<' '<<cue<<": "<<status
                <<(sound.recorded ? " (recording)" : " (synthesized)")<<'\n';
}

void AudioManager::stopCountdown() {
    for (auto* voice : {readyVoice, pulseVoice, tickVoice})
        if (voice) al_stop_sample_instance(voice);
    tension = false;
    tensionAge = pulseTimer = 0;
}

void AudioManager::setTension(bool active) {
    if (active == tension) return;
    if (!active) {
        stopCountdown();
        return;
    }
    tension = true;
    pulseTimer = .38f;
}

// 由決鬥與獎勵關事件驅動音效，讓停格或畫面更新率不會把同一發槍聲重播。
void AudioManager::roundEvent(Event event, const char* trigger) {
    if (event == Event::ReadyCancelled) {
        stopCountdown();
        assets.log()<<"Countdown audio cancelled: "<<trigger<<'\n';
        return;
    }
    if (event == Event::Ready) {
        if (tension) return;
        setTension(true);
        playVoice(readyVoice,samples[static_cast<std::size_t>(event)],"ready.wav",trigger,.85f);
        return;
    }
    if (event == Event::Tick) {
        if (tensionAge > 0)
            playVoice(tickVoice,samples[static_cast<std::size_t>(event)],"countdown.wav",trigger,.33f);
        return;
    }
    if (event == Event::Fire || event == Event::Win || event == Event::Lose)
        stopCountdown();
    play(event, 1, trigger);
}

void AudioManager::setRouletteTension(unsigned turn,bool hush) {
    if (turn && turn!=rouletteTurn) pulseTimer=std::min(pulseTimer,.23f);
    if (hush && !rouletteHush && pulseVoice) al_stop_sample_instance(pulseVoice);
    rouletteTurn=turn;
    rouletteHush=hush;
}

void AudioManager::playDryFire() {
    if (dryFire.sample)
        playSound(dryFire,dryFire.recorded ? dryFireFile : "dry-fire",.96f,
                  ALLEGRO_PLAYMODE_ONCE,"tie-break-empty");
    else
        play(Event::Empty,.85f,"tie-break-empty");
}

void AudioManager::playTrailBell() {
    playSound(trailBell,"trail-bell",.83f,ALLEGRO_PLAYMODE_ONCE,"finale-bell");
}

void AudioManager::updateScene(Scene next, unsigned scope, float dt) {
    if (next != scene || scope != generation) {
        stopCountdown();
        if (enabled) al_stop_samples();
        scene = next;
        generation = scope;
    }
    float windTarget = scene == Scene::Paused ? .04f :
        scene == Scene::Transition ? .12f : tension ? .09f : .32f;
    float scoreTarget = scene == Scene::Menu ? .27f :
        scene == Scene::Finale && tension ? .29f : tension ? .12f : .07f;
    if (rouletteTurn) {
        windTarget*=rouletteHush ? .12f : .37f;
        scoreTarget*=rouletteHush ? .04f : .21f;
    }
    const float smoothing = 1 - std::exp(-(rouletteHush ? 17.f : 6.f)*dt);
    bedGain += (windTarget-bedGain)*smoothing;
    scoreGain += (scoreTarget-scoreGain)*smoothing;
    if (windVoice) al_set_sample_instance_gain(windVoice, muted ? 0 : bedGain);
    if (musicVoice) al_set_sample_instance_gain(musicVoice, muted ? 0 : scoreGain);
    if (!tension || rouletteHush) return;

    tensionAge += dt;
    pulseTimer -= dt;
    if (pulseTimer > 0) return;
    const float progress = std::clamp(tensionAge/3.f,0.f,1.f);
    const float turnPressure=rouletteTurn ? std::min(5u,rouletteTurn-1)/5.f : 0.f;
    const float speed = 1.f + .19f*progress + .26f*turnPressure;
    const float sampleSeconds = heartbeat.sample ?
        float(al_get_sample_length(heartbeat.sample))/al_get_sample_frequency(heartbeat.sample) : 0;
    pulseTimer = std::max(sampleSeconds/speed+.027f, .94f-.40f*progress-.30f*turnPressure);
    const char* trigger = rouletteTurn ? "tie-break-pulse" :
        scene==Scene::Finale ? "final" : scene==Scene::Bonus ? "bonus" : "duel";
    const float gain=rouletteTurn ? .34f+.47f*turnPressure : .30f+.18f*progress;
    if (rouletteTurn) assets.log()<<"Tie-break pulse: turn="<<rouletteTurn<<" gain="<<gain<<'\n';
    playVoice(pulseVoice,heartbeat,"heartbeat.wav",trigger,gain,speed);
}

void AudioManager::beatSound(const char* trigger) {
    playSound(heartbeat, "heartbeat.wav", .55f, ALLEGRO_PLAYMODE_ONCE, trigger);
}

void AudioManager::toggleMute() {
    muted = !muted;
    if (muted && enabled) {
        al_stop_samples();
        for (auto* voice : {readyVoice, pulseVoice, tickVoice})
            if (voice) al_stop_sample_instance(voice);
        for (auto* loop : {windVoice, musicVoice})
            if (loop) al_set_sample_instance_gain(loop, 0);
    }
}

void AudioManager::captureMix(void* buffer, unsigned frames, void* context) {
    auto& audio=*static_cast<AudioManager*>(context);
    const auto* samples=static_cast<const float*>(buffer);
    const auto begin=audio.capturedCount.load(std::memory_order_relaxed);
    const auto count=std::min<unsigned>(frames*audio.mixChannels,
        static_cast<unsigned>(audio.capturedMix.size())-begin);
    float peak=audio.peakMix.load(std::memory_order_relaxed);
    unsigned clips=0;
    for(unsigned i=0;i<count;++i) {
        peak=std::max(peak,std::abs(samples[i]));
        clips+=std::abs(samples[i])>1.f;
        audio.capturedMix[begin+i]=std::int16_t(std::clamp(samples[i],-1.f,1.f)*32767);
    }
    audio.peakMix.store(peak,std::memory_order_relaxed);
    audio.clippedSamples.fetch_add(clips,std::memory_order_relaxed);
    audio.capturedCount.store(begin+count,std::memory_order_release);
}

void AudioManager::saveMix() {
    if (capturePath.empty()) return;
    if (auto* mixer=al_get_default_mixer()) {
        al_set_mixer_playing(mixer,false);
        al_set_mixer_postprocess_callback(mixer,nullptr,nullptr);
    }
    const auto count=capturedCount.load(std::memory_order_acquire);
    const unsigned bytes=count*sizeof(std::int16_t);
    std::ofstream file(capturePath,std::ios::binary);
    const auto write=[&](unsigned value,unsigned size) {
        for(unsigned i=0;i<size;++i) file.put(char((value>>(i*8))&255));
    };
    file.write("RIFF",4); write(36+bytes,4); file.write("WAVEfmt ",8); write(16,4);
    write(1,2); write(mixChannels,2); write(mixRate,4); write(mixRate*mixChannels*2,4);
    write(mixChannels*2,2); write(16,2); file.write("data",4); write(bytes,4);
    file.write(reinterpret_cast<const char*>(capturedMix.data()),bytes);
    assets.log()<<"Audio mixer capture: "<<(file ? "saved" : "failed")<<" peak="
                <<peakMix.load()<<" clipped="<<clippedSamples.load()<<" samples="<<count<<'\n';
}

AudioManager::~AudioManager() {
    saveMix();
    if (enabled) al_stop_samples();
    for (auto* voice : {readyVoice, pulseVoice, tickVoice, windVoice, musicVoice})
        if (voice) al_destroy_sample_instance(voice);
    if (wind.sample) al_destroy_sample(wind.sample);
    for (auto sound : samples) if (sound.sample) al_destroy_sample(sound.sample);
    if (music.sample) al_destroy_sample(music.sample);
    if (heartbeat.sample) al_destroy_sample(heartbeat.sample);
    if (echo.sample) al_destroy_sample(echo.sample);
    if (dryFire.sample) al_destroy_sample(dryFire.sample);
    if (trailBell.sample) al_destroy_sample(trailBell.sample);
    if (fabric.sample) al_destroy_sample(fabric.sample);
    if (al_is_audio_installed()) al_uninstall_audio();
}
