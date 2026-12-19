#pragma once
#include "Score.h"
namespace genoma {
struct Synth {
    struct Note {
        double phase = 0, inc = 0, time = 0, amp = 0;
        bool held = false;
    };
    std::array<Note, 8> notes{};
    int current = 0;
    void render(AudioBuffer<float>& audio, const MidiBuffer& events, int type, double sr) {
        auto it = events.begin();
        double fall = std::exp(-1. / (sr * (type == 0 ? .36 : type == 4 ? .065 : .15)));
        for (int i = 0; i < audio.getNumSamples(); i++) {
            while (it != events.end() && (*it).samplePosition <= i) {
                auto msg = (*it).getMessage();
                ++it;
                if (msg.isNoteOn()) {
                    current = (current + 1) % 8;
                    notes[current] = {0,
                                      MathConstants<double>::twoPi *
                                          MidiMessage::getMidiNoteInHertz(msg.getNoteNumber()) / sr,
                                      0, msg.getFloatVelocity(), true};
                } else if (msg.isNoteOff() || msg.isAllNotesOff())
                    notes[current].held = false;
                if (msg.isAllSoundOff())
                    notes = {};
            }
            double total = 0;
            for (auto& n : notes) {
                if (n.amp < .0001)
                    continue;
                auto p = n.phase, t = n.time;
                auto wave = std::sin(p);
                switch (type) {
                case 0:
                    wave += .45 * std::sin(3.01 * p) * std::exp(-4 * t) +
                            .19 * std::sin(5.99 * p) * std::exp(-8 * t);
                    break;
                case 1:
                    wave = .75 * std::sin(p + .28 * std::sin(p * 2.002)) + .24 * std::sin(p * 1.006);
                    break;
                case 2:
                    wave = std::sin(p + 1.9 * std::exp(-13 * t) * std::sin(2 * p));
                    break;
                case 3:
                    wave += .3 * std::sin(2.003 * p) * std::exp(-6 * t) + .16 * std::sin(p * .997);
                    break;
                case 4:
                    wave += .28 * std::sin(2 * p);
                    break;
                }
                const double decay[] = {2.2, .37, 5.2, 1.65, .7};
                total += n.amp * wave * jmin(1., t * (type == 1 ? 14 : 220)) * std::exp(-decay[type] * t);
                n.time += 1 / sr;
                n.phase += n.inc;
                if (!n.held)
                    n.amp *= fall;
            }
            for (int c = 0; c < 2; c++)
                audio.setSample(c, i, float(.20 * total));
        }
    }
};
struct Rack {
    std::unique_ptr<AudioPluginInstance> processor;
    PluginDescription desc;
    bool bypass = false;
    AudioBuffer<float> scratch;
    void resize(int block) {
        if (processor)
            scratch.setSize(
                jmax(2, processor->getTotalNumInputChannels(), processor->getTotalNumOutputChannels()),
                block);
    }
    void process(AudioBuffer<float>& buf, MidiBuffer& events) {
        if (processor && !bypass) {
            const ScopedLock lock(processor->getCallbackLock());
            int n = buf.getNumSamples();
            int needed =
                jmax(2, processor->getTotalNumOutputChannels(), processor->getTotalNumInputChannels());
            if (needed > scratch.getNumChannels())
                return;
            if (needed == 2) {
                processor->processBlock(buf, events);
                return;
            }
            scratch.setSize(needed, n, false, false, true);
            scratch.clear();
            for (int c = 0; c < 2; c++)
                scratch.copyFrom(c, 0, buf, c, 0, n);
            processor->processBlock(scratch, events);
            for (int c = 0; c < 2; c++)
                buf.copyFrom(c, 0, scratch, c, 0, n);
        }
    }
};
struct Runtime {
    Cursor cursor;
    Synth synth;
    MidiBuffer notes;
    AudioBuffer<float> audio;
    std::array<Rack, 3> slots;
    std::atomic<float> peak{0};
    std::atomic<int> index{0}, cycles{0};
    std::atomic<bool> hit{false};
    bool reset = false, sent = false;
};
struct Engine : AudioIODeviceCallback, AudioPlayHead {
    AudioPluginFormatManager formats;
    AudioDeviceManager devices;
    CriticalSection mutex;
    Settings cfg;
    Strip strip[buses];
    Runtime rt[buses];
    double rate = 48000, beat = 0;
    int quantum = 512;
    int64 frames = 0;
    bool playing = false, panic = false;
    std::atomic<double> position{0};
    std::unique_ptr<MidiOutput> output;
    Reverb verb;
    AudioBuffer<float> echo;
    int writePos = 0;
    MidiBuffer external, empty;
    Engine() {
        addDefaultFormatsToManager(formats);
        prepare(rate, quantum);
        defaults();
    }
    ~Engine() override {
        devices.removeAudioCallback(this);
        devices.closeAudioDevice();
        silence();
        for (auto& r : rt)
            for (auto& s : r.slots)
                if (s.processor)
                    s.processor->releaseResources();
    }
    void silence() {
        if (!output)
            return;
        output->clearAllPendingMessages();
        for (auto& r : rt)
            if (r.sent && r.cursor.sounding >= 0) {
                output->sendMessageNow(MidiMessage::noteOff(r.cursor.lastChannel, r.cursor.sounding));
                r.sent = false;
            }
    }
    void defaults() {
        auto seqs = demo();
        for (int i = 0; i < buses; i++) {
            auto& s = strip[i];
            s = {};
            s.channel = i + 1;
            s.voice = i % 5;
            if (i < 5) {
                s.seq = seqs[i];
                s.step = std::array{2, 4, 3, 2, 4}[i];
                s.octave = std::array{1, 0, 0, 1, -1}[i];
                s.chance = std::array{50, 65, 80, 40, 100}[i];
                s.pan = std::array{-24, 28, -12, 18, 0}[i];
            }
        }
        cfg = {};
        rewind();
    }
    void rewind() {
        playing = false;
        beat = 0;
        position = 0;
        frames = 0;
        panic = true;
        for (int i = 0; i < tracks; i++) {
            rt[i].reset = true;
            rt[i].index = 0;
            rt[i].cycles = 0;
            rt[i].hit = false;
        }
    }
    void prepare(double sr, int block) {
        rate = sr;
        quantum = block;
        external.ensureSize(16384);
        empty.ensureSize(4096);
        for (auto& r : rt) {
            r.audio.setSize(2, block);
            r.notes.ensureSize(4096);
            for (auto& slot : r.slots)
                if (auto* p = slot.processor.get()) {
                    p->releaseResources();
                    p->setRateAndBufferSizeDetails(rate, quantum);
                    p->prepareToPlay(rate, quantum);
                    slot.resize(quantum);
                }
        }
        verb.setSampleRate(rate);
        Reverb::Parameters params;
        params.roomSize = .81f;
        params.wetLevel = .50f;
        params.dryLevel = 0;
        verb.setParameters(params);
        echo.setSize(2, int(sr * 3));
        echo.clear();
        writePos = 0;
    }
    void audioDeviceAboutToStart(AudioIODevice* device) override {
        const ScopedLock guard(mutex);
        prepare(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    }
    void audioDeviceStopped() override {
        const ScopedLock guard(mutex);
        silence();
        rewind();
    }
    Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(cfg.bpm);
        p.setIsPlaying(playing);
        p.setPpqPosition(beat);
        p.setTimeInSamples(frames);
        p.setTimeInSeconds(frames / rate);
        p.setTimeSignature(TimeSignature{4, 4});
        p.setPpqPositionOfLastBarStart(4 * std::floor(beat / 4));
        return p;
    }
    void delay(AudioBuffer<float>& buf) {
        int len = echo.getNumSamples(), d = jmin(len - 1, int(rate * 45 / cfg.bpm));
        for (int i = 0; i < buf.getNumSamples(); i++) {
            int read = (writePos + len - d) % len;
            for (int c = 0; c < 2; c++) {
                float v = echo.getSample(c, read);
                echo.setSample(1 - c, writePos, buf.getSample(c, i) + v * .43f);
                buf.setSample(c, i, v);
            }
            writePos = (writePos + 1) % len;
        }
    }
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* out, int channels, int n,
                                          const AudioIODeviceCallbackContext&) override {
        for (int c = 0; c < channels; c++)
            if (out[c])
                FloatVectorOperations::clear(out[c], n);
        const ScopedTryLock guard(mutex);
        if (!guard.isLocked() || n > quantum || n == 0)
            return;
        ScopedNoDenormals denormals;
        external.clear();
        bool solo = false;
        for (int i = 0; i < tracks; i++)
            solo |= strip[i].solo && strip[i].seq.events();
        if (panic) {
            verb.reset();
            echo.clear();
        }
        for (auto& r : rt) {
            r.audio.setSize(2, n, false, false, true);
            r.audio.clear();
        }
        const double delta = cfg.bpm / (60. * rate);
        for (int i = 0; i < buses; i++) {
            auto& r = rt[i];
            auto& s = strip[i];
            auto& buf = r.audio;
            bool audible = !s.muted;
            if (i < tracks) {
                audible &= (!solo || s.solo) && s.seq.events() > 0;
                auto& cur = r.cursor;
                r.notes.clear();
                auto send = [&](const MidiMessage& msg, int t) {
                    r.notes.addEvent(msg, t);
                    if (!output)
                        return;
                    if (msg.isNoteOn() && s.midi) {
                        external.addEvent(msg, t);
                        r.sent = true;
                    }
                    if (msg.isNoteOff() && r.sent) {
                        external.addEvent(msg, t);
                        r.sent = false;
                    }
                };
                if (r.sent && !s.midi && cur.sounding >= 0) {
                    external.addEvent(MidiMessage::noteOff(cur.lastChannel, cur.sounding), 0);
                    r.sent = false;
                }
                if (r.reset || panic) {
                    cur.release(0, send);
                    for (int ch = 1; ch <= 16; ch++)
                        r.notes.addEvent(MidiMessage::allSoundOff(ch), 0);
                    r.synth = {};
                    if (r.reset) {
                        cur.reset(cfg.seed + i * 101);
                        cur.next = beat;
                        r.reset = false;
                    }
                }
                if (playing)
                    cur.advance(s, cfg, audible, beat, delta, n, send);
                r.index = cur.index;
                r.cycles = cur.cycles;
                r.hit = playing && audible && cur.sounding >= 0;
                if (r.slots[0].processor)
                    r.slots[0].process(buf, r.notes);
                else if (s.voice < 5)
                    r.synth.render(buf, r.notes, s.voice, rate);
            }
            if (i == auxA)
                verb.processStereo(buf.getWritePointer(0), buf.getWritePointer(1), n);
            if (i == auxB)
                delay(buf);
            for (int slot = 1; slot <= 2; slot++) {
                empty.clear();
                r.slots[slot].process(buf, empty);
            }
            float gain = audible ? s.level * .01f : 0.f;
            for (int c = 0; c < 2; c++) {
                buf.applyGain(c, 0, n, gain * std::sqrt(1.f + (c ? 1 : -1) * s.pan * .01f));
                if (i < tracks) {
                    rt[auxA].audio.addFrom(c, 0, buf, c, 0, n, s.a * .01f);
                    rt[auxB].audio.addFrom(c, 0, buf, c, 0, n, s.b * .01f);
                }
                if (i != mainBus)
                    rt[mainBus].audio.addFrom(c, 0, buf, c, 0, n);
                else if (c < channels && out[c]) {
                    auto* src = buf.getReadPointer(c);
                    for (int j = 0; j < n; j++)
                        out[c][j] = std::isfinite(src[j]) ? std::tanh(src[j]) : 0.f;
                }
            }
            r.peak = jmax(r.peak.load() * .94f, buf.getMagnitude(0, n));
        }
        if (output && !external.isEmpty())
            output->sendBlockOfMessages(external, Time::getMillisecondCounterHiRes() + 1, rate);
        if (playing) {
            beat += n * delta;
            position = beat;
            frames += n;
        }
        panic = false;
    }
    // Instantiate only a chosen entry. Enumerating folders never loads third-party code.
    String attach(int bus, int slot, const PluginDescription& desc, const MemoryBlock& state = {}) {
        String error;
        auto p = formats.createPluginInstance(desc, rate, quantum, error);
        if (!p)
            return error.isEmpty() ? "Could not open plug-in" : error;
        p->disableNonMainBuses();
        auto layout = p->getBusesLayout();
        if (layout.outputBuses.isEmpty() || (slot > 0 && layout.inputBuses.isEmpty()))
            return "This slot requires stereo audio.";
        layout.outputBuses.set(0, AudioChannelSet::stereo());
        if (slot > 0 && !layout.inputBuses.isEmpty())
            layout.inputBuses.set(0, AudioChannelSet::stereo());
        p->setBusesLayout(layout);
        if (p->getTotalNumOutputChannels() < 2 || p->getTotalNumOutputChannels() > 128 ||
            p->getTotalNumInputChannels() > 128)
            return "Unsupported layout " + String(p->getTotalNumInputChannels()) + " in " +
                   String(p->getTotalNumOutputChannels()) + " out";
        if (slot == 0 && !p->acceptsMidi())
            return "Choose a MIDI instrument for this slot.";
        p->setPlayHead(this);
        p->setRateAndBufferSizeDetails(rate, quantum);
        p->prepareToPlay(rate, quantum);
        if (state.getSize())
            p->setStateInformation(state.getData(), (int)state.getSize());
        replace(bus, slot, {std::move(p), desc, false});
        return {};
    }
    void replace(int bus, int slot, Rack rack = {}) {
        rack.resize(quantum);
        {
            const ScopedLock guard(mutex);
            std::swap(rack, rt[bus].slots[slot]);
        }
        if (rack.processor)
            rack.processor->releaseResources();
    }
};
} // namespace genoma
