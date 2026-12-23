/* SPDX-License-Identifier: MIT */
/* See first_music.h. music/songs.txt in the mod folder:
 *   song <name> <file> <frames> <loop from> [<drums file> <frames> <with|instead>]
 *   level <level name> <song> [<song while plants are chosen>]
 *   sound <event of the game> <file> [<file> ...]   (one of them, by turns; "-" is silence)
 *   sound <beginning of events>* -                  (silence for all of them)
 * The drums join when the lawn is crowded and leave when it empties, like in the
 * first game; "instead" crossfades to them. A sound of the list is heard in those
 * levels in place of the game's event of that name, which is asked for under a
 * name nobody has. The addresses were read from libPVZ2.so 13.5.2 (versionCode
 * 1064, ARM32): the four calls of the audio driver to Wwise's PostEvent, by name
 * or by number (the FNV hash of the name in small letters), which answers 0 when
 * no loaded bank has the event. Any other build stays silent. */
#include <pvz2native/mods/first_music.h>
#include <pvz2native/mods/extra_world.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <SDL.h>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr char kNobody[] = "pvz2native_first_game_sound"; /* an event nobody has */
constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kAppVa = 0x2a34944, kAppMusicVolume = 0x58, kAppSoundVolume = 0x60, kAppBoard = 0x5c4;
constexpr std::uint32_t kNewVa = 0x2896d80;
struct Word { std::uint32_t va, value; };
/* The calls: by name, by number; each is followed by the answer in r0. */
constexpr Word kByName[] = {{0x218db68, 0xfa0698ea}, {0x218de80, 0xfa069824}};
constexpr Word kByNumber[] = {{0x218d9b4, 0xfa069892}, {0x218dc70, 0xfa0697e3}};
constexpr std::uint32_t kBoardState = 0x9c, kBoardZombies = 0x3a0;
constexpr std::uint32_t kStateChoosing = 3, kStatePlaying = 5;
constexpr int kRate = 32000;                     /* what the game asks the device for */
constexpr std::size_t kVoices = 24;
constexpr std::uint32_t kNamesEnd = 0x700000;    /* all of the game's fixed text is before it */
constexpr int kCrowd = 10, kQuiet = 4;           /* zombies: the first game's own numbers */
constexpr std::uint32_t kDrumsAtLeast = 8000;    /* ms */
constexpr float kLoud = 1.3f;                    /* songs, beside the game's own */
constexpr float kFade = 1.2f, kDrumsFade = 4.0f; /* seconds */

struct Pcm {
    std::vector<std::int16_t> data; /* two channels */
    int rate = 0;
};
struct Song {
    std::string name, file, drums_file;
    std::uint32_t frames = 0, loop = 0, drums_frames = 0;
    bool instead = false;
};
struct Playing {
    Song song;
    Pcm main, drums;
    std::uint32_t at = 0, drums_at = 0;
    float gain = 0, drums_gain = 0;
};
struct Choice { std::string play, choose; };
struct Effect {
    std::vector<std::string> files;
    std::vector<std::shared_ptr<Pcm>> sounds; /* under g_lock */
    bool silent = false;
    std::size_t next = 0;
};
struct Voice { std::shared_ptr<Pcm> pcm; std::size_t at = 0; };

bool g_loaded = false;
std::vector<std::string> g_quiet;      /* beginnings of the events that are silence */
std::map<std::string, Song> g_songs;
std::map<std::string, Choice> g_levels;
Choice g_choice;                       /* game thread */
std::string g_wanted;                  /* game thread: what should sound now */
std::uint32_t g_drums_since = 0;
bool g_ours = false;                   /* this level is one of the list */
std::uint32_t g_nobody = 0;            /* guest text: an event name that does not exist */
std::uint32_t g_asked = 0;             /* the event between its two hooks */
bool g_replaced = false;
std::map<std::uint32_t, int> g_heard;  /* event -> times asked for */
std::map<std::uint32_t, std::string> g_names; /* the ones written in the game's code */

std::mutex g_lock;                     /* guards the rest */
std::shared_ptr<Playing> g_now, g_before; /* g_before fades out */
std::map<std::string, std::shared_ptr<Playing>> g_ready;
bool g_drums = false;
float g_volume = 1, g_sound_volume = 1;
std::map<std::uint32_t, Effect> g_effects; /* by the event's number */
std::vector<Voice> g_voices;
bool g_effects_asked = false;
double g_sum_game = 0, g_sum_ours = 0;
std::uint64_t g_measured = 0;

bool read(std::uint32_t a, void *out, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || a < 0x1000u || (std::uint64_t)a + n > img->mem_size) return false;
    std::memcpy(out, static_cast<const std::uint8_t *>(img->mem) + a, n);
    return true;
}
std::uint32_t u32(std::uint32_t a) { std::uint32_t v = 0; return read(a, &v, 4) ? v : 0; }

/* The number Wwise knows an event by. */
std::uint32_t number(const char *name) {
    std::uint32_t h = 2166136261u;
    for (; *name != 0; ++name) h = (h * 16777619u) ^ (std::uint8_t)(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name);
    return h;
}

std::string folder() { return std::string(pvz2_config()->hotpackage_overlay_dir) + "/music/"; }

void load_list() {
    g_loaded = true;
    if (pvz2_config()->hotpackage_overlay_dir[0] == '\0' || pvz2native::sym().version == nullptr ||
        std::strcmp(pvz2native::sym().version, kVersion) != 0) return;
    std::ifstream in(folder() + "songs.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string kind;
        if (!(s >> kind) || kind[0] == '#') continue;
        if (kind == "song") {
            Song a;
            std::string how;
            const bool ok = static_cast<bool>(s >> a.name >> a.file >> a.frames >> a.loop);
            if (s >> a.drums_file >> a.drums_frames >> how) a.instead = how == "instead";
            else a.drums_file.clear();
            if (ok && a.frames > a.loop && (a.file + a.drums_file).find("..") == std::string::npos) {
                g_songs[a.name] = a;
                continue;
            }
        } else if (kind == "level") {
            std::string level;
            Choice c;
            if (s >> level >> c.play) {
                s >> c.choose;
                g_levels[level] = c;
                continue;
            }
        } else if (kind == "sound") {
            std::string event, file;
            s >> event;
            Effect e;
            while (s >> file) {
                if (file == "-") e.silent = true;
                else if (file.find("..") == std::string::npos) e.files.push_back(file);
            }
            if (e.silent && event.back() == '*') {
                g_quiet.push_back(event.substr(0, event.size() - 1));
                continue;
            }
            if (e.silent || !e.files.empty()) {
                g_effects[number(event.c_str())] = std::move(e);
                g_names[number(event.c_str())] = event;
                continue;
            }
        }
        std::printf("pvz2: [music] bad line in songs.txt: %s\n", line.c_str());
    }
    if (!g_levels.empty()) std::printf("pvz2: [music] %zu songs and %zu sounds for %zu levels\n", g_songs.size(), g_effects.size(), g_levels.size());
}

bool decode(const std::string &file, std::uint32_t frames, Pcm *out) {
    SDL_AudioSpec spec{};
    Uint8 *bytes = nullptr;
    Uint32 length = 0;
    if (SDL_LoadWAV((folder() + file).c_str(), &spec, &bytes, &length) == nullptr) {
        std::printf("pvz2: [music] %s: %s\n", file.c_str(), SDL_GetError());
        return false;
    }
    const bool ok = spec.format == AUDIO_S16SYS && spec.channels == 2 && length / 4 >= frames;
    if (ok) {
        const auto *p = reinterpret_cast<const std::int16_t *>(bytes);
        out->data.assign(p, p + (std::size_t)frames * 2);
        out->rate = spec.freq;
    } else {
        std::printf("pvz2: [music] %s is not usable (%d channels, %u frames)\n", file.c_str(), spec.channels, length / 4);
    }
    SDL_FreeWAV(bytes);
    return ok;
}

/* Any WAV as the device plays it. */
std::shared_ptr<Pcm> decode_effect(const std::string &file) {
    SDL_AudioSpec spec{};
    Uint8 *bytes = nullptr;
    Uint32 length = 0;
    if (SDL_LoadWAV((folder() + file).c_str(), &spec, &bytes, &length) == nullptr) {
        std::printf("pvz2: [music] %s: %s\n", file.c_str(), SDL_GetError());
        return nullptr;
    }
    SDL_AudioCVT cvt{};
    std::shared_ptr<Pcm> out;
    if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq, AUDIO_S16SYS, 2, kRate) >= 0) {
        std::vector<Uint8> room((std::size_t)length * std::max(1, cvt.len_mult));
        std::memcpy(room.data(), bytes, length);
        cvt.buf = room.data();
        cvt.len = (int)length;
        cvt.len_cvt = (int)length;
        if (!cvt.needed || SDL_ConvertAudio(&cvt) == 0) {
            const auto *p = reinterpret_cast<const std::int16_t *>(room.data());
            out = std::make_shared<Pcm>();
            out->data.assign(p, p + cvt.len_cvt / 4 * 2);
            out->rate = kRate;
        }
    }
    SDL_FreeWAV(bytes);
    return out;
}

void prepare_effects() {
    if (g_effects_asked) return;
    g_effects_asked = true;
    std::map<std::uint32_t, std::vector<std::string>> todo;
    for (const auto &[event, e] : g_effects)
        if (!e.silent) todo[event] = e.files;
    if (todo.empty()) return;
    std::thread([todo] {
        std::map<std::string, std::shared_ptr<Pcm>> made; /* the same file serves several events */
        for (const auto &[event, files] : todo) {
            std::vector<std::shared_ptr<Pcm>> sounds;
            for (const std::string &f : files) {
                auto &pcm = made[f];
                if (!pcm) pcm = decode_effect(f);
                if (pcm) sounds.push_back(pcm);
            }
            std::lock_guard<std::mutex> lk(g_lock);
            g_effects[event].sounds = std::move(sounds);
        }
    }).detach();
}

void learn_names() {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    const char *p = reinterpret_cast<const char *>(img->mem) + img->so_base;
    const char *end = p + kNamesEnd;
    for (; p < end; ++p) {
        if (*p != 0 || (std::strncmp(p + 1, "Play_", 5) != 0 && std::strncmp(p + 1, "Stop_", 5) != 0 && std::strncmp(p + 1, "Set_", 4) != 0)) continue;
        if (strnlen(p + 1, 96) < 96) g_names[number(p + 1)] = p + 1;
    }
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word *list : {kByName, kByNumber})
        for (int i = 0; i < 2; ++i)
            if (known && u32(static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + list[i].va) != list[i].value) {
                std::printf("pvz2: [music] code at 0x%x differs; the game's sounds stay as they are\n", list[i].va);
                known = 0;
            }
    if (known) learn_names();
    return known != 0;
}

/* Reading and unpacking a song takes a moment: never on the game's thread. */
void prepare(const Choice &c) {
    std::vector<Song> todo;
    {
        std::lock_guard<std::mutex> lk(g_lock);
        for (auto it = g_ready.begin(); it != g_ready.end();)
            it = it->first != c.play && it->first != c.choose ? g_ready.erase(it) : std::next(it);
        for (const std::string &n : {c.choose, c.play})
            if (g_songs.count(n) != 0 && g_ready.count(n) == 0) todo.push_back(g_songs[n]);
    }
    if (todo.empty()) return;
    std::thread([todo] {
        for (const Song &song : todo) {
            auto p = std::make_shared<Playing>();
            p->song = song;
            if (!decode(song.file, song.frames, &p->main)) continue;
            if (!song.drums_file.empty() && !decode(song.drums_file, song.drums_frames, &p->drums)) p->drums.data.clear();
            std::lock_guard<std::mutex> lk(g_lock);
            g_ready[song.name] = p;
        }
    }).detach();
}

/* One stereo frame of a layer; steps through it at the device's rate. */
struct Layer {
    const Pcm *pcm;
    std::uint32_t frames, loop, *at;
};
inline void next(const Layer &l, float gain, float *left, float *right) {
    const std::int16_t *p = &l.pcm->data[(std::size_t)*l.at * 2];
    *left += p[0] * gain;
    *right += p[1] * gain;
    if (++*l.at >= l.frames) *l.at = l.loop;
}

} // namespace

extern "C" void pvz2_first_music_on_level(const char *name) {
    if (!g_loaded) load_list();
    const auto it = g_levels.find(name);
    g_choice = it == g_levels.end() ? Choice{} : it->second;
    g_ours = it != g_levels.end();
    if (!g_ours) return;
    prepare(g_choice);
    prepare_effects();
}

static int play(std::uint32_t event) {
    std::lock_guard<std::mutex> lk(g_lock);
    const auto it = g_effects.find(event);
    if (it == g_effects.end()) return 0;
    Effect &e = it->second;
    if (e.silent) return 1;
    if (e.sounds.empty()) return 0;
    /* A tune (the win, the defeat, a wave) is asked for by more than one event: once is enough. */
    if (e.sounds.size() == 1 && e.sounds[0]->data.size() > (std::size_t)kRate * 2 * 2)
        for (const Voice &v : g_voices)
            if (v.pcm == e.sounds[0]) return 1;
    if (g_voices.size() >= kVoices) g_voices.erase(g_voices.begin());
    g_voices.push_back({e.sounds[e.next++ % e.sounds.size()], 0});
    return 1;
}
static bool quiet(std::uint32_t event) {
    const auto name = g_names.find(event);
    if (name == g_names.end()) return false;
    return std::any_of(g_quiet.begin(), g_quiet.end(), [&](const std::string &q) { return name->second.compare(0, q.size(), q) == 0; });
}
extern "C" int pvz2_first_music_play(const char *sound) { return play(number(sound)); }

/* 1 before a call by name, 2 before one by number, 3 after either. */
extern "C" int pvz2_first_music_hook_at(unsigned va) {
    if (va < kByNumber[0].va || va > kByName[1].va + 4) return 0;
    int hook = 0;
    for (int i = 0; i < 2; ++i) {
        if (va == kByName[i].va) hook = 1;
        if (va == kByNumber[i].va) hook = 2;
        if (va == kByName[i].va + 4 || va == kByNumber[i].va + 4) hook = 3;
    }
    return hook != 0 && supported() ? hook : 0;
}

/* Before a call the value r0 will have is left at [sp-4]. */
extern "C" void pvz2_first_music_on_hook(int hook, unsigned sp, unsigned r0) {
    if (hook != 3) {
        std::uint32_t out = r0;
        char name[96] = {};
        g_asked = r0;
        g_replaced = false;
        if (hook == 1) {
            read(r0, name, sizeof(name) - 1);
            g_asked = number(name);
            if (g_names.count(g_asked) == 0) g_names[g_asked] = name;
        }
        static const std::uint32_t blover = number("play_plant_blover_attack");
        if (g_asked == blover) pvz2_extra_world_blow_fog();
        if (g_ours && g_nobody > 1 && (play(g_asked) != 0 || quiet(g_asked))) {
            g_replaced = true;
            out = hook == 1 ? g_nobody : number(kNobody);
        }
        const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
        if (sp > 0x1000u && sp <= img->mem_size) std::memcpy(static_cast<std::uint8_t *>(img->mem) + sp - 4, &out, 4);
        return;
    }
    /* The first time says it; one that is missing says it again every so often. */
    const int times = ++g_heard[g_asked];
    if (times == 1 || (r0 == 0 && !g_replaced && times % 50 == 0)) {
        const auto it = g_names.find(g_asked);
        pvz2_event_log_printf("SOUND", "event", "id=%08x name=%s result=%s times=%d", g_asked, it == g_names.end() ? "?" : it->second.c_str(),
                              g_replaced ? "FIRST_GAME" : r0 != 0 ? "OK" : "MISSING", times);
    }
}

extern "C" void pvz2_first_music_tick(void) {
    if (g_levels.empty()) return;
    if (g_nobody == 0 && supported()) {
        g_nobody = pvz2native::call_guest_between_frames(static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + kNewVa, sizeof(kNobody), 0);
        if (g_nobody != 0) std::memcpy(static_cast<std::uint8_t *>(pvz2native::runtime::g_image->mem) + g_nobody, kNobody, sizeof(kNobody));
        else g_nobody = 1;
    }
    const std::uint32_t app = u32(static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + kAppVa);
    const std::uint32_t board = app != 0 ? u32(app + kAppBoard) : 0;
    const std::uint32_t state = board != 0 ? u32(board + kBoardState) : 0;
    std::string wanted;
    if (state >= 1 && state <= kStateChoosing) wanted = g_choice.choose;
    else if (state > kStateChoosing && state <= kStatePlaying) wanted = g_choice.play;
    double volume = 1, sound_volume = 1;
    if (!read(app + kAppMusicVolume, &volume, 8) || !(volume >= 0 && volume <= 1)) volume = 1;
    if (!read(app + kAppSoundVolume, &sound_volume, 8) || !(sound_volume >= 0 && sound_volume <= 1)) sound_volume = 1;

    bool drums = g_drums;
    const std::uint32_t now = SDL_GetTicks();
    if (state != kStatePlaying) drums = false;
    else {
        const std::uint32_t a = u32(board + kBoardZombies), b = u32(board + kBoardZombies + 4);
        const int zombies = a != 0 && b >= a && b - a <= 4096u ? (int)((b - a) / 4) : 0;
        if (!drums && zombies >= kCrowd) { drums = true; g_drums_since = now; }
        else if (drums && zombies < kQuiet && now - g_drums_since > kDrumsAtLeast) drums = false;
    }

    std::shared_ptr<Playing> started;
    bool turned = false, report = false;
    double game = 0, ours = 0;
    {
        std::lock_guard<std::mutex> lk(g_lock);
        g_volume = (float)volume * kLoud;
        g_sound_volume = (float)sound_volume;
        if (board == 0) g_voices.clear();
        turned = drums != g_drums;
        g_drums = drums;
        const std::string sounding = g_now ? g_now->song.name : "";
        if (wanted != sounding) {
            const auto ready = g_ready.find(wanted);
            if (wanted.empty() || ready != g_ready.end()) { /* otherwise it is still being read */
                if (g_now) g_before = g_now;
                g_now = wanted.empty() ? nullptr : std::make_shared<Playing>(*ready->second);
                started = g_now;
            }
        }
        if (g_measured > 32000u * 20u) {
            report = true;
            game = std::sqrt(g_sum_game / (double)g_measured);
            ours = std::sqrt(g_sum_ours / (double)g_measured);
            g_sum_game = g_sum_ours = 0;
            g_measured = 0;
        }
    }
    if (wanted != g_wanted) {
        g_wanted = wanted;
        pvz2_event_log_printf("MODS", "music", "song=%s board_state=%u volume=%.2f sounds=%.2f", wanted.empty() ? "-" : wanted.c_str(), state, volume, sound_volume);
    }
    if (started) pvz2_event_log_printf("MODS", "music", "result=PLAYING song=%s frames=%u drums=%d", started->song.name.c_str(), started->song.frames, started->drums.data.empty() ? 0 : 1);
    if (turned && g_now) pvz2_event_log_printf("MODS", "music", "drums=%d", drums ? 1 : 0);
    if (report) pvz2_event_log_printf("MODS", "music", "level_game=%.0f level_song=%.0f", game, ours);
}

extern "C" void pvz2_first_music_mix(void *stream, int bytes, int channels, int rate, int bits) {
    if (channels != 2 || bits != 16) return;
    std::unique_lock<std::mutex> lk(g_lock, std::try_to_lock);
    if (!lk.owns_lock()) return;
    auto *out = static_cast<std::int16_t *>(stream);
    const int frames = bytes / 4;
    if (rate == kRate) {
        for (Voice &v : g_voices) {
            const std::vector<std::int16_t> &d = v.pcm->data;
            for (int i = 0; i < frames && v.at + 1 < d.size(); ++i, v.at += 2)
                for (int c = 0; c < 2; ++c)
                    out[i * 2 + c] = (std::int16_t)std::clamp(out[i * 2 + c] + d[v.at + c] * g_sound_volume, -32768.0f, 32767.0f);
        }
        g_voices.erase(std::remove_if(g_voices.begin(), g_voices.end(), [](const Voice &v) { return v.at + 1 >= v.pcm->data.size(); }), g_voices.end());
    }
    if (!g_now && !g_before) return;
    const float step = 1.0f / (kFade * rate), drums_step = 1.0f / (kDrumsFade * rate);
    for (const std::shared_ptr<Playing> *slot : {&g_before, &g_now}) {
        Playing *p = slot->get();
        if (p == nullptr) continue;
        if (p->main.rate != rate) { /* the songs are made for the game's own rate */
            static bool told = false;
            if (!told) std::printf("pvz2: [music] songs are %d Hz and the game plays at %d; silent\n", p->main.rate, rate);
            told = true;
            return;
        }
        const bool leaving = p != g_now.get(), has_drums = !p->drums.data.empty();
        const Layer main{&p->main, p->song.frames, p->song.loop, &p->at};
        const Layer drums{&p->drums, p->song.drums_frames, p->song.instead ? 0 : p->song.loop, &p->drums_at};
        for (int i = 0; i < frames; ++i) {
            p->gain = std::clamp(p->gain + (leaving ? -step : step * 4), 0.0f, 1.0f);
            p->drums_gain = std::clamp(p->drums_gain + (g_drums && has_drums ? drums_step : -drums_step), 0.0f, 1.0f);
            float l = 0, r = 0;
            const float g = p->gain * g_volume;
            next(main, g * (p->song.instead ? 1 - p->drums_gain : 1), &l, &r);
            if (has_drums) next(drums, g * p->drums_gain, &l, &r);
            if (!leaving) {
                g_sum_game += (double)out[i * 2] * out[i * 2];
                g_sum_ours += (double)l * l;
                ++g_measured;
            }
            out[i * 2] = (std::int16_t)std::clamp(out[i * 2] + l, -32768.0f, 32767.0f);
            out[i * 2 + 1] = (std::int16_t)std::clamp(out[i * 2 + 1] + r, -32768.0f, 32767.0f);
        }
    }
    if (g_before && g_before->gain <= 0) g_before.reset();
}
