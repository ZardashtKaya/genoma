#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <zlib.h>
#include <array>
#include <fstream>
#include <random>

namespace genoma {
using namespace juce;
constexpr int tracks = 10, auxA = tracks, auxB = tracks + 1, mainBus = tracks + 2, buses = tracks + 3;
constexpr int maxBases = 2000000;
const StringArray steps{"1/32", "1/16", "1/8", "1/4", "1/2", "1", "2"};
const StringArray sounds{"Glass", "Reed", "Pluck", "Felt", "Sub", "MIDI only"};
const StringArray scales{"Minor pent.", "Major", "Dorian", "Minor", "Chromatic"};
const StringArray roots{"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
constexpr char alphabet[] = "ACGT";
inline int digit(char c) {
    return c == 'T' ? 3 : c == 'G' ? 2 : c == 'C' ? 1 : 0;
}
inline String triplet(int n) {
    String s;
    for (int shift : {4, 2, 0})
        s += String::charToString(alphabet[(n >> shift) & 3]);
    return s;
}
inline String padded(int v, int n = 2) {
    return String(v).paddedLeft('0', n);
}
struct Sequence {
    String name;
    std::string bases;
    std::array<int, 64> histogram{};
    std::array<int, 4> counts{};
    int size() const { return (int)bases.size(); }
    int events() const { return size() / 9; }
    int value(int i) const { return digit(bases[i]) * 16 + digit(bases[i + 1]) * 4 + digit(bases[i + 2]); }
    void count() {
        counts.fill(0);
        histogram.fill(0);
        for (auto b : bases)
            counts[digit(b)]++;
        for (int i = 0; i + 2 < size(); i += 3)
            histogram[value(i)]++;
    }
};
inline std::vector<Sequence> parseText(const String& text) {
    std::vector<Sequence> result;
    Sequence s{"Sequence"};
    auto flush = [&] {
        if (s.events() > 0 && result.size() < 256) {
            s.count();
            result.push_back(std::move(s));
        }
        s = {};
    };
    bool valid = true;
    for (auto line : StringArray::fromLines(text)) {
        line = line.trim();
        if (line.startsWithChar('>')) {
            if (valid)
                flush();
            s = {line.substring(1).trim().substring(0, 96)};
            valid = true;
        } else if (!line.startsWithChar(';')) {
            for (auto c : line.toUpperCase().toStdString()) {
                if (isspace((unsigned char)c))
                    continue;
                if (c == 'U')
                    c = 'T';
                if (c == 'N')
                    c = 'A';
                if (c != 'A' && c != 'C' && c != 'G' && c != 'T') {
                    valid = false;
                    break;
                }
                if (s.size() < maxBases)
                    s.bases += c;
            }
        }
        if (result.size() >= 256)
            break;
    }
    if (valid)
        flush();
    return result;
}

// Read packed letters only. Ignore alignments, names and metadata.
inline std::vector<Sequence> readBam(const File& file) {
    std::vector<Sequence> result;
    gzFile f = gzopen(file.getFullPathName().toRawUTF8(), "rb");
    if (!f)
        return result;
    struct Close {
        gzFile f;
        ~Close() { gzclose(f); }
    } close{f};
    auto integer = [&]() {
        int32_t n = 0;
        return gzread(f, &n, 4) == 4 ? n : -1;
    };
    auto skip = [&](int n) { return n >= 0 && n <= 16777216 && gzseek(f, n, SEEK_CUR) >= 0; };
    if (integer() != 0x014d4142 || !skip(integer()))
        return {};
    int refs = integer();
    if (refs < 0 || refs > 100000)
        return {};
    for (int i = 0; i < refs; ++i)
        if (!skip(integer()) || integer() < 0 || gztell(f) > 33554432)
            return {};
    while (result.size() < 256 && gztell(f) < 16777216) {
        int block = integer();
        if (block < 32 || block > 8388608)
            break;
        std::vector<unsigned char> data(block);
        if (gzread(f, data.data(), block) != block)
            break;
        int len = 0;
        memcpy(&len, &data[16], 4);
        int pos = 32 + data[8] + 4 * (data[12] + 256 * data[13]);
        if (len < 9 || len > maxBases || pos + (len + 1) / 2 > block)
            continue;
        Sequence s{"Read " + String(result.size() + 1)};
        for (int i = 0; i < len; i++) {
            int code = (data[pos + i / 2] >> (i % 2 ? 0 : 4)) & 15;
            s.bases += code == 2 ? 'C' : code == 4 ? 'G' : code == 8 ? 'T' : 'A';
        }
        s.count();
        result.push_back(std::move(s));
    }
    return result;
}
inline std::vector<Sequence> demo() {
    std::vector<Sequence> result;
    std::mt19937 rng(7127);
    const char* names[] = {"T14P4.17", "T4I21.6", "T4P13.2", "T14P4.12", "T8G24.1"};
    int lengths[] = {1182, 2661, 1470, 894, 5268};
    for (int i = 0; i < 5; i++) {
        Sequence s{names[i]};
        for (int j = 0; j < lengths[i]; j++)
            s.bases += alphabet[rng() % 4];
        s.bases.replace(0, 9, "AAAACCCAA");
        if (i != 0)
            s.bases.replace(0, 9, s.bases.substr(27, 9));
        s.count();
        result.push_back(std::move(s));
    }
    return result;
}
struct Settings {
    int bpm = 68, scale = 0, root = 2, seed = 16;
    int note(int raw, int octave) const {
        static constexpr int intervals[][12] = {{0, 3, 5, 7, 10},
                                                {0, 2, 4, 5, 7, 9, 11},
                                                {0, 2, 3, 5, 7, 9, 10},
                                                {0, 2, 3, 5, 7, 8, 10},
                                                {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
        int n = scale == 0 ? 5 : scale == 4 ? 12 : 7;
        int degree = raw * n * 2 / 64;
        return jlimit(0, 127, 48 + root + 12 * (octave + degree / n) + intervals[scale][degree % n]);
    }
};
struct Strip {
    Sequence seq;
    int step = 2, chance = 80, gate = 85, octave = 0, voice = 0, channel = 1, level = 75, pan = 0, a = 24,
        b = 10;
    bool muted = false, solo = false, midi = false, dnaGate = false;
    double beats() const { return std::ldexp(1., step - 3); }
};
struct Cursor {
    double next = 0, off = -1;
    int index = 0, cycles = 0, sounding = -1, lastChannel = 1;
    uint32_t rng = 1;
    bool hit = false, started = false;
    void reset(int seed) {
        *this = {};
        rng = uint32_t(seed) * 2654435761u + 1;
    }
    template <typename Emit> void release(int t, Emit emit) {
        if (sounding >= 0)
            emit(MidiMessage::noteOff(lastChannel, sounding), t);
        off = -1;
        sounding = -1;
    }
    template <typename Emit>
    void advance(const Strip& s, const Settings& cfg, bool audible, double start, double delta, int samples,
                 Emit emit) {
        if (!s.seq.events())
            return;
        if (!audible)
            release(0, emit);
        auto offset = [&](double beat) {
            return jlimit(0, samples - 1, (int)std::llround((beat - start) / delta));
        };
        double end = start + delta * samples;
        while (next < end) {
            release(offset(off >= 0 ? jmin(off, next) : next), emit);
            if (started && ++index >= s.seq.events()) {
                index = 0;
                ++cycles;
            }
            started = true;
            int i = index * 9;
            rng = rng * 1664525u + 1013904223u;
            hit = audible && ((rng >> 8) % 100) < (unsigned)s.chance;
            if (hit) {
                sounding = cfg.note(s.seq.value(i), s.octave);
                lastChannel = s.channel;
                emit(MidiMessage::noteOn(s.channel, sounding, (uint8)(42 + s.seq.value(i + 3))),
                     offset(next));
                off = next + s.beats() * (s.dnaGate ? (10 + 1.4 * s.seq.value(i + 6)) : s.gate) * 0.01;
            }
            next += s.beats();
        }
        if (off >= 0 && off < end)
            release(offset(off), emit);
    }
};
} // namespace genoma
