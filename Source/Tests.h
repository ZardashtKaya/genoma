#pragma once
#include "Mixer.h"
#include <iostream>
namespace genoma {
static float render(Engine& e, int samples, File file = {}) {
    AudioBuffer<float> out(2, 512);
    std::ofstream stream;
    if (file != File{})
        stream.open(file.getFullPathName().toStdString(), std::ios::binary);
    float peak = 0;
    for (int i = 0; i < samples; i += 512) {
        int n = jmin(512, samples - i);
        e.audioDeviceIOCallbackWithContext(nullptr, 0, out.getArrayOfWritePointers(), 2, n, {});
        peak = jmax(peak, out.getMagnitude(0, n));
        if (stream.is_open())
            for (int j = 0; j < n; j++)
                for (int c = 0; c < 2; c++) {
                    auto v = out.getSample(c, j);
                    stream.write((char*)&v, 4);
                }
    }
    return peak;
}
struct Probe : MidiInputCallback {
    std::atomic<int> on = 0, off = 0;
    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& m) override {
        if (m.isNoteOn())
            ++on;
        if (m.isNoteOff())
            ++off;
    }
};
inline int runTests(String args) {
    int failures = 0;
    auto check = [&](bool ok, String label) {
        std::cout << (ok ? "OK    " : "FAIL  ") << label << std::endl;
        if (!ok)
            failures++;
    };
    auto ui = std::make_unique<Studio>(false);
    auto& e = ui->engine;
    auto dir = File::getCurrentWorkingDirectory();
    if (args.startsWith("--test-receive")) {
        auto name = args.fromLastOccurrenceOf(" ", false, false);
        Probe probe;
        for (auto& dev : MidiInput::getAvailableDevices())
            if (dev.name.contains(name)) {
                auto input = MidiInput::openDevice(dev.identifier, &probe);
                if (!input)
                    return 2;
                input->start();
                for (int i = 0; i < 150 && !probe.off; i++)
                    Thread::sleep(10);
                input->stop();
                return probe.on > 0 && probe.off > 0 ? 0 : 3;
            }
        return 4;
    }
    if (args.startsWith("--test-vst")) {
        auto path = args.fromFirstOccurrenceOf(" ", false, false).trim().unquoted();
        for (auto* format : e.formats.getFormats())
            if (format->getName() == "VST3") {
                auto err = loadCandidate(e, mainBus, 1, {"Test", path, format});
                check(err.isEmpty(), "Load VST3  " + err);
                e.playing = true;
                float wet = render(e, 48000);
                e.rewind();
                e.rt[mainBus].slots[1].bypass = true;
                e.playing = true;
                auto dry = render(e, 48000);
                check(wet > 0 && wet < dry * .6f, "VST3 changes rendered samples");
                return failures;
            }
        return 1;
    }
    if (args.contains("preview")) {
        e.playing = true;
        render(e, 48000 * 15, dir.getChildFile("demo.f32"));
        for (int i = 0; i < 4; i++) {
            ui->tab = i % 3;
            if (i == 3)
                ui->setSize(940, 635);
            auto img = ui->createComponentSnapshot(ui->getLocalBounds());
            FileOutputStream stream(dir.getChildFile("view" + String(i) + ".png"));
            stream.setPosition(0);
            stream.truncate();
            PNGImageFormat().writeImageToStream(img, stream);
        }
        return 0;
    }
    check(!ui->unsaved(), "Clean startup");
    ++e.cfg.root;
    check(ui->unsaved(), "Edit detection");
    --e.cfg.root;
    auto records = parseText(">one\nAAACCCGGG\n>two\nTTT CCA UUG");
    check(records.size() == 2 && records[1].value(0) == 63 && records[0].value(3) == 21,
          "Text import and base-4 mapping");
    check(parseText("XXXXXXXGGG").empty(), "Reject invalid strings");
    auto file = File::createTempFile(".bam");
    {
        auto f = gzopen(file.getFullPathName().toRawUTF8(), "wb");
        int h[] = {0x014d4142, 0, 0, 48, -1, -1, 2, 0, 9, -1, -1, 0};
        unsigned char payload[16] = {'a', 0, 0x11, 0x12, 0x22, 0x44, 0x40};
        gzwrite(f, h, sizeof(h));
        gzwrite(f, payload, 16);
        gzclose(f);
    }
    auto bam = readBam(file);
    file.deleteFile();
    check(bam.size() == 1 && bam[0].bases == "AAACCCGGG", "Packed BAM playback import");
    Cursor c;
    Strip s;
    s.seq = records[0];
    s.chance = 100;
    s.gate = 50;
    s.step = 3;
    std::vector<int> events;
    for (int block = 0; block < 3; block++)
        c.advance(s, e.cfg, true, block * .5, .001, 500, [&](MidiMessage msg, int t) {
            events.push_back((msg.isNoteOn() ? 1 : -1) * (1 + block * 500 + t));
        });
    check(events == std::vector<int>{1, -501, 1001} && c.cycles == 1, "Sample offsets, release, loop");
    e.playing = true;
    auto peak = render(e, 48000 * 3);
    check(peak > .02f && peak < .99f && e.rt[0].index > 1, "Stereo rendering peak " + String(peak, 3));
    e.rewind();
    check(render(e, 512) == 0, "Stop clears internal voices");
    e.playing = true;
    check(std::abs(render(e, 48000 * 3) - peak) < .00001, "Deterministic restart");
    e.rewind();
    auto doc = project(e);
    auto parsed = parseXML(doc->toString());
    check(parsed && validProject(*parsed), "Project validation");
    if (parsed && validProject(*parsed)) {
        e.cfg.bpm = 200;
        e.strip[0] = {};
        restore(e, *parsed);
        check(e.cfg.bpm == 68 && e.strip[0].seq.events() == 131, "Project round trip");
    }
    auto items = inventory(e);
    std::cout << "Discovered " << items.size() << " entries" << std::endl;
    for (auto pair : {std::pair{String("aumu,dls ,appl"), 0}, std::pair{String("aufx,dely,appl"), 1}}) {
        auto it = std::find_if(items.begin(), items.end(),
                               [&](auto& item) { return item.id.endsWith(pair.first); });
        if (it == items.end()) {
            for (auto& item : items)
                if (item.id.endsWith(",appl") && (item.id.contains("aumu") || item.id.contains("del")))
                    std::cout << item.id << std::endl;
            check(false, "Missing system AU " + pair.first);
            continue;
        }
        auto err = loadCandidate(e, 0, pair.second, *it);
        check(err.isEmpty(), "Apple AU " + it->name + " " + err);
    }
    for (int i = 1; i < tracks; i++)
        e.strip[i].muted = true;
    e.strip[0].chance = 100;
    e.playing = true;
    peak = render(e, 48000);
    check(peak > .0001f && e.rt[0].slots[0].processor, "Hosted instrument signal " + String(peak, 5));
    e.rewind();
    auto pluginDoc = project(e);
    check(restore(e, *pluginDoc).isEmpty() && e.rt[0].slots[1].processor, "Plug-in state reload");
    e.replace(0, 0);
    e.replace(0, 1);
    auto name = "GenomaTest" + String(Time::currentTimeMillis());
    e.output = MidiOutput::createNewDevice(name);
    ChildProcess receiver;
    auto path = File::getSpecialLocation(File::currentExecutableFile).getFullPathName();
    bool launched = e.output && receiver.start(StringArray{path, "--test-receive", name});
    if (launched) {
        e.output->startBackgroundThread();
        e.strip[0].midi = true;
        e.strip[0].gate = 1;
        e.strip[0].step = 0;
        e.playing = true;
        for (int i = 0; i < 170 && receiver.isRunning(); i++) {
            render(e, 512);
            Thread::sleep(11);
        }
        receiver.waitForProcessToFinish(2000);
        e.output.reset();
    }
    check(launched && receiver.getExitCode() == 0,
          "Core MIDI cross-process loopback code " + String((int)receiver.getExitCode()));
    return failures;
}
} // namespace genoma
