#pragma once
#include "Panel.h"
namespace genoma {
struct Studio : Canvas, Timer, FileDragAndDropTarget {
    Engine engine;
    std::unique_ptr<XmlElement> saved = project(engine);
    bool confirming = false;
    Settings& cfg = engine.cfg;
    Strip* strip = engine.strip;
    Runtime* rt = engine.rt;
    std::unique_ptr<Floating> editors[buses][3], browser, settings;
    std::unique_ptr<FileChooser> chooser;
    ThreadPool downloads{1};
    std::unique_ptr<AlertWindow> prompt;
    bool downloading = false;
    std::vector<Sequence> library = demo();
    String libraryName = "Synthetic demo", title = "Botanical study", midiName = "MIDI off";
    int selected = 0, tab = 0, source = 0, offset = 0;
    bool perspective = false;
    float angle = .55f, tilt = .36f;
    LookAndFeel_V4 style;
    Studio(bool startDevice = true) {
        style.setColour(PopupMenu::backgroundColourId, deep);
        style.setColour(PopupMenu::textColourId, paper);
        style.setColour(PopupMenu::highlightedBackgroundColourId, paper);
        style.setColour(PopupMenu::highlightedTextColourId, deep);
        LookAndFeel::setDefaultLookAndFeel(&style);
        setWantsKeyboardFocus(true);
        if (startDevice) {
            auto error = engine.devices.initialiseWithDefaultDevices(0, 2);
            if (error.isNotEmpty())
                notice(error);
            engine.devices.addAudioCallback(&engine);
        }
        setSize(1260, 820);
        startTimerHz(25);
    }
    ~Studio() override {
        stopTimer();
        engine.devices.removeAudioCallback(&engine);
        closeEditors();
        settings.reset();
        browser.reset();
        LookAndFeel::setDefaultLookAndFeel(nullptr);
    }
    int first() const { return selected / 5 * 5; }
    int count() const {
        int n = 0;
        for (int i = 0; i < tracks; i++)
            if (strip[i].seq.events())
                n++;
        return n;
    }
    void closeEditors() {
        for (auto& row : editors)
            for (auto& w : row)
                w.reset();
    }
    void timerCallback() override {
        if (engine.playing || rt[mainBus].peak > .0002f || until > 0)
            repaint();
    }
    void change(Action fn) override {
        const ScopedLock lock(engine.mutex);
        fn();
        repaint();
    }
    void play() {
        change([&] {
            engine.playing = !engine.playing;
            engine.panic = !engine.playing;
        });
    }
    void stop() {
        change([&] { engine.rewind(); });
    }
    bool keyPressed(const KeyPress& key) override {
        if (key == KeyPress::spaceKey)
            play();
        else if (key == KeyPress::escapeKey)
            stop();
        else if (key.getModifiers().isCommandDown()) {
            auto c = CharacterFunctions::toLowerCase(key.getKeyCode());
            if (c == 's')
                file(1);
            else if (c == 'o')
                file(0);
            else if (c == 'i')
                file(2);
            else
                return false;
        } else if (key.getKeyCode() >= '1' && key.getKeyCode() <= '3')
            tab = key.getKeyCode() - '1';
        else
            return false;
        repaint();
        return true;
    }
    void device() {
        auto* selector =
            new AudioDeviceSelectorComponent(engine.devices, 0, 0, 2, 2, false, false, true, false);
        selector->setSize(520, 360);
        settings = std::make_unique<Floating>("Audio output", selector, true);
    }
    void midiMenu(Box box) {
        PopupMenu m;
        m.addItem(1, "Disconnect");
        m.addItem(2, "Create Genoma virtual port");
        auto ports = MidiOutput::getAvailableDevices();
        for (int i = 0; i < ports.size(); i++)
            m.addItem(i + 3, ports[i].name);
        menu(box, m, [this, ports](int id) {
            auto out = id == 1   ? nullptr
                       : id == 2 ? MidiOutput::createNewDevice("Genoma")
                                 : MidiOutput::openDevice(ports[id - 3].identifier);
            if (!out && id > 1) {
                notice("MIDI output unavailable");
                return;
            }
            if (out)
                out->startBackgroundThread();
            change([&] {
                engine.silence();
                engine.output.swap(out);
                midiName = id == 1 ? "MIDI off" : id == 2 ? "Genoma port" : ports[id - 3].name;
                for (int i = 0; i < tracks; i++)
                    strip[i].midi = id != 1;
            });
            notice(id == 1 ? "MIDI disconnected"
                           : "Sending active tracks to " + midiName + "   /   Set channels in Mixer");
        });
    }
    void openEditor(int i, int j) {
        auto& window = editors[i][j];
        if (window) {
            window->setVisible(true);
            window->toFront(true);
            return;
        }
        auto* p = rt[i].slots[j].processor.get();
        if (!p)
            return;
        auto* editor = p->createEditorIfNeeded();
        if (!editor)
            editor = new GenericAudioProcessorEditor(*p);
        window = std::make_unique<Floating>(p->getName(), editor, editor->isResizable());
    }
    void plugins(int i, int j) {
        auto* picker = new Browser(inventory(engine), j == 0, [this, i, j](Candidate c) {
            browser->setVisible(false);
            editors[i][j].reset();
            auto error = loadCandidate(engine, i, j, c);
            if (error.isNotEmpty())
                notice(error);
            else
                openEditor(i, j);
            repaint();
        });
        browser = std::make_unique<Floating>(j ? "Insert effect" : "Instrument", picker, true);
        picker->focusSearch();
    }
    String voiceName(int i) {
        auto& r = rt[i].slots[0];
        return r.processor ? r.desc.name : sounds[strip[i].voice];
    }
    void slotMenu(Box box, int i, int j) {
        PopupMenu m;
        auto& r = rt[i].slots[j];
        if (r.processor) {
            m.addItem(1, "Open editor");
            if (j)
                m.addItem(2, "Bypass", true, r.bypass);
            m.addItem(3, "Remove");
            m.addSeparator();
        }
        m.addItem(4, "Load AU / VST3...");
        if (!j) {
            m.addSeparator();
            for (int k = 0; k < sounds.size(); k++)
                m.addItem(k + 10, sounds[k], true, !r.processor && strip[i].voice == k);
        }
        menu(box, m, [this, i, j](int id) {
            if (id == 1)
                openEditor(i, j);
            if (id == 2)
                change([&] {
                    auto& s = rt[i].slots[j];
                    s.bypass = !s.bypass;
                });
            if (id == 4)
                plugins(i, j);
            if (id == 3 || id >= 10) {
                editors[i][j].reset();
                engine.replace(i, j);
                if (id >= 10)
                    change([&] {
                        strip[i].voice = id - 10;
                        if (id == 15)
                            strip[i].midi = true;
                        rt[i].reset = true;
                    });
            }
            repaint();
        });
    }
    void add(int index, int dest) {
        if (!isPositiveAndBelow(index, (int)library.size()))
            return;
        if (dest < 0) {
            for (int i = 0; i < tracks; i++)
                if (!strip[i].seq.events()) {
                    dest = i;
                    break;
                }
        }
        if (dest < 0) {
            notice("All ten tracks are in use. Replace the selected track or clear a slot.");
            return;
        }
        auto seq = library[index];
        change([&] {
            strip[dest].seq = std::move(seq);
            rt[dest].reset = true;
            rt[dest].index = 0;
            rt[dest].cycles = 0;
        });
        selected = dest;
        tab = 0;
    }
    void remove(int i) {
        for (int j = 0; j < 3; j++) {
            editors[i][j].reset();
            engine.replace(i, j);
        }
        change([&] {
            strip[i] = {};
            strip[i].channel = i + 1;
            rt[i].reset = true;
            rt[i].index = 0;
        });
        for (int k = 0; k < tracks; k++)
            if (strip[k].seq.events()) {
                selected = k;
                return;
            }
        tab = 2;
    }
    void fromWeb() {
        if (downloading)
            return;
        prompt = std::make_unique<AlertWindow>(
            "Import from the web",
            "Enter a direct HTTPS link to a public FASTA or plain text file (up to 16 MB).",
            MessageBoxIconType::NoIcon);
        prompt->addTextEditor("url", "https://", "URL");
        prompt->addButton("Import", 1, KeyPress(KeyPress::returnKey));
        prompt->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        prompt->enterModalState(
            true, ModalCallbackFunction::create([self = SafePointer<Studio>(this)](int result) {
                if (!self || !result)
                    return;
                auto url = URL(self->prompt->getTextEditorContents("url").trim());
                if (url.getScheme() != "https" || url.getDomain().isEmpty()) {
                    self->notice("Enter an HTTPS address.");
                    return;
                }
                self->downloading = true;
                self->notice("Reading " + url.getDomain());
                self->downloads.addJob([self, url] {
                    int code = 0;
                    auto input =
                        url.createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                                                  .withConnectionTimeoutMs(12000)
                                                  .withStatusCode(&code)
                                                  .withNumRedirectsToFollow(3));
                    std::vector<Sequence> records;
                    if (input && code == 200) {
                        MemoryOutputStream data;
                        data.writeFromInputStream(*input, 16000001);
                        if (data.getDataSize() <= 16000000)
                            records = parseText(data.toUTF8());
                    }
                    MessageManager::callAsync([self, url, records = std::move(records)]() mutable {
                        if (!self)
                            return;
                        self->downloading = false;
                        if (records.empty()) {
                            self->notice("Could not read playable sequences. Check the link and file size.");
                            return;
                        }
                        self->library = std::move(records);
                        self->libraryName = url.getDomain();
                        self->source = self->offset = 0;
                        self->notice("Imported " + String(self->library.size()) + " records into Library.");
                    });
                });
            }),
            false);
    }
    bool unsaved() { return !project(engine)->isEquivalentTo(saved.get(), true); }
    void beforeReplacing(Action proceed) {
        if (confirming)
            return;
        if (!unsaved()) {
            proceed();
            return;
        }
        confirming = true;
        AlertWindow::showYesNoCancelBox(
            MessageBoxIconType::QuestionIcon, "Save changes to " + title + "?",
            "Changes to tracks and plug-ins will be lost if you discard them.", "Save...", "Discard",
            "Cancel", this,
            ModalCallbackFunction::create([self = SafePointer<Studio>(this), proceed](int id) {
                if (!self)
                    return;
                self->confirming = false;
                if (id == 1)
                    self->file(1, proceed);
                else if (id == 2)
                    proceed();
            }));
    }
    void importFile(const File& f) {
        if (!f.existsAsFile())
            return;
        if (f.hasFileExtension("genoma")) {
            auto doc = parseXML(f);
            if (!doc || !validProject(*doc)) {
                notice("Invalid Genoma project");
                return;
            }
            auto parsed = std::shared_ptr<XmlElement>(std::move(doc));
            beforeReplacing([this, parsed, f] {
                stop();
                closeEditors();
                browser.reset();
                auto errors = restore(engine, *parsed);
                saved = project(engine);
                title = f.getFileNameWithoutExtension();
                selected = 0;
                tab = 0;
                for (int i = 0; i < tracks; i++)
                    if (strip[i].seq.events()) {
                        selected = i;
                        break;
                    }
                notice(errors.isEmpty() ? "Opened " + title : errors);
                repaint();
            });
            return;
        }
        if (!f.hasFileExtension("bam") && f.getSize() > 16000000) {
            notice("Text imports support up to 16 MB.");
            return;
        }
        auto records = f.hasFileExtension("bam") ? readBam(f) : parseText(f.loadFileAsString());
        if (records.empty()) {
            notice("No playable records. Use FASTA, BAM or text with at least nine A/C/G/T letters.");
            return;
        }
        library = std::move(records);
        libraryName = f.getFileName();
        source = offset = 0;
        tab = 2;
        notice(String(library.size()) + " records ready. Select a record to assign it to a track.");
    }
    void file(int kind, Action afterSave = {}) {
        bool save = kind == 1;
        chooser = std::make_unique<FileChooser>(
            save        ? "Save project"
            : kind == 0 ? "Open project"
                        : "Import sequences",
            save ? File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(title + ".genoma")
                 : File{},
            kind == 2 ? "*.fa;*.fna;*.fasta;*.txt;*.bam" : "*.genoma");
        chooser->launchAsync(
            FileBrowserComponent::canSelectFiles |
                (save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                      : FileBrowserComponent::openMode),
            [self = SafePointer<Studio>(this), save, afterSave](const FileChooser& fc) {
                auto f = fc.getResult();
                if (!self || f == File{})
                    return;
                if (!save) {
                    self->importFile(f);
                    return;
                }
                f = f.withFileExtension("genoma");
                auto snapshot = project(self->engine);
                if (snapshot->writeTo(f)) {
                    self->saved = std::move(snapshot);
                    self->title = f.getFileNameWithoutExtension();
                    self->notice("Saved " + f.getFileName());
                    if (afterSave)
                        afterSave();
                } else
                    self->notice("Could not save project");
            });
    }
    bool isInterestedInFileDrag(const StringArray& names) override {
        return names.size() == 1 && File(names[0]).hasFileExtension("fa;fna;fasta;txt;bam;genoma");
    }
    void filesDropped(const StringArray& names, int, int) override {
        importFile(File(names[0]));
        repaint();
    }
    void draw() override;
    void score();
    void mixer();
    void sources();
    void molecule(int x, int y, int base, int n);
    void lane(int index, Box b);
    void card(int i, Box b);
    void details(Box b);
    void meter(int i, Box b) {
        float v = jlimit(0.f, 1.f, std::sqrt(rt[i].peak.load()));
        rect(b, deep);
        int n = b.getWidth() / 5;
        for (int k = 0; k < n; k++)
            rect({b.getX() + k * 5, b.getY(), 4, b.getHeight()},
                 k < v * n ? (k > .85 * n ? orange : mint) : line.withAlpha(.5f));
    }
};
} // namespace genoma
