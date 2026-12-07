#pragma once
#include "Duel.h"
#include <allegro5/allegro_audio.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>

class RuntimeAssets;

class AudioManager {
public:
    explicit AudioManager(RuntimeAssets& assets) : assets(assets) {}
    ~AudioManager();
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;
    void init();
    void play(Event event, float gain = 1, const char* trigger = "game");
    enum class Scene { Menu, Duel, Bonus, Finale, Transition, Paused };
    void updateScene(Scene scene, unsigned generation, float dt);
    void roundEvent(Event event, const char* trigger);
    void setTension(bool enabled);
    void setRouletteTension(unsigned turn,bool hush);
    void playDryFire();
    void playTrailBell();
    void beatSound(const char* trigger = "game");
    void toggleMute();
    void setFeelVolume(float gain) { feelVolume=gain; }
    bool isMuted() const { return muted; }

private:
    struct Sound {
        ALLEGRO_SAMPLE* sample = nullptr;
        bool recorded = false;
    };
    RuntimeAssets& assets;
    std::array<Sound, static_cast<std::size_t>(Event::Count)> samples{};
    Sound music, heartbeat, echo, fabric, wind, dryFire, trailBell;
    ALLEGRO_SAMPLE_INSTANCE* readyVoice = nullptr;
    ALLEGRO_SAMPLE_INSTANCE* pulseVoice = nullptr;
    ALLEGRO_SAMPLE_INSTANCE* tickVoice = nullptr;
    ALLEGRO_SAMPLE_INSTANCE* windVoice = nullptr;
    ALLEGRO_SAMPLE_INSTANCE* musicVoice = nullptr;
    Scene scene = Scene::Menu;
    unsigned generation = 0;
    bool tension = false;
    unsigned rouletteTurn=0;
    bool rouletteHush=false;
    float tensionAge = 0, pulseTimer = 0, bedGain = 0, scoreGain = 0;
    std::vector<std::int16_t> capturedMix;
    std::atomic<unsigned> capturedCount{0}, clippedSamples{0};
    std::atomic<float> peakMix{0};
    unsigned mixRate = 0, mixChannels = 0;
    std::filesystem::path capturePath;
    static void captureMix(void* buffer, unsigned frames, void* context);
    void saveMix();

    ALLEGRO_SAMPLE* makeWind();
    ALLEGRO_SAMPLE_INSTANCE* attach(Sound sound);
    void stopCountdown();
    void playVoice(ALLEGRO_SAMPLE_INSTANCE* voice, Sound sound, const char* cue,
                   const char* trigger, float gain, float speed = 1);
    float feelVolume=1;
    unsigned variation=0;
    bool enabled = false, muted = false;
    ALLEGRO_SAMPLE* tone(float seconds, float freq, int mode);
    ALLEGRO_SAMPLE* glassBreak();
    ALLEGRO_SAMPLE* makeDryFire();
    ALLEGRO_SAMPLE* makeTrailBell();
    ALLEGRO_SAMPLE* transient(float seconds,float delay,float frequency,float decay);
    ALLEGRO_SAMPLE* makeMusic();
    Sound load(const std::filesystem::path& filename);
    void playSound(Sound sound, const char* name, float gain,
                   ALLEGRO_PLAYMODE mode, const char* trigger,float speed=1);
};
