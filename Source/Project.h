#pragma once
#include "Engine.h"
namespace genoma {
struct Candidate {
    String name, id;
    AudioPluginFormat* format;
};
inline std::vector<Candidate> inventory(Engine& e) {
    std::vector<Candidate> list;
    for (auto* format : e.formats.getFormats()) {
        auto paths = format->searchPathsForPlugins(format->getDefaultLocationsToSearch(), true, false);
        for (auto id : paths) {
            String name = format->getName() == "VST3" ? File(id).getFileNameWithoutExtension()
                                                      : format->getNameOfPluginFromIdentifier(id);
            list.push_back({name, id, format});
        }
    }
    std::sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.name.compareNatural(b.name) < 0; });
    return list;
}
inline String loadCandidate(Engine& e, int bus, int slot, const Candidate& entry) {
    OwnedArray<PluginDescription> types;
    entry.format->findAllTypesForFile(types, entry.id);
    if (types.isEmpty())
        return "Plug-in unavailable or incompatible with this Mac.";
    for (auto* d : types)
        if (d->isInstrument == (slot == 0))
            return e.attach(bus, slot, *d);
    return e.attach(bus, slot, *types[0]);
}
inline std::unique_ptr<XmlElement> project(Engine& e) {
    auto doc = std::make_unique<XmlElement>("GENOMA");
    doc->setAttribute("version", 1);
    doc->setAttribute("bpm", e.cfg.bpm);
    doc->setAttribute("key", e.cfg.root);
    doc->setAttribute("scale", e.cfg.scale);
    doc->setAttribute("seed", e.cfg.seed);
    for (int i = 0; i < buses; i++) {
        auto* node = doc->createNewChildElement("strip");
        auto& s = e.strip[i];
        node->setAttribute("id", i);
        node->setAttribute("name", s.seq.name);
        node->setAttribute("bases", String(s.seq.bases));
#define SAVE(prop) node->setAttribute(#prop, s.prop)
        SAVE(step);
        SAVE(chance);
        SAVE(gate);
        SAVE(octave);
        SAVE(voice);
        SAVE(channel);
        SAVE(level);
        SAVE(pan);
        SAVE(a);
        SAVE(b);
        SAVE(muted);
        SAVE(solo);
        SAVE(midi);
        SAVE(dnaGate);
#undef SAVE
        for (int j = 0; j < 3; j++) {
            auto& rack = e.rt[i].slots[j];
            if (!rack.processor)
                continue;
            auto* plugin = node->createNewChildElement("slot");
            plugin->setAttribute("index", j);
            plugin->setAttribute("bypass", rack.bypass);
            plugin->addChildElement(rack.desc.createXml().release());
            MemoryBlock state;
            rack.processor->getStateInformation(state);
            plugin->setAttribute("state", state.toBase64Encoding());
        }
    }
    return doc;
}
inline bool validProject(const XmlElement& doc) {
    if (!doc.hasTagName("GENOMA") || doc.getIntAttribute("version") != 1)
        return false;
    int i = 0;
    for (auto* node : doc.getChildWithTagNameIterator("strip")) {
        auto bases = node->getStringAttribute("bases");
        if (node->getIntAttribute("id", -1) != i++ || bases.length() > maxBases ||
            !bases.containsOnly("ACGT"))
            return false;
    }
    return i == buses;
}
inline String restore(Engine& e, const XmlElement& doc) {
    StringArray errors;
    std::vector<Candidate> list;
    {
        const ScopedLock lock(e.mutex);
        e.rewind();
        e.cfg = {jlimit(15, 300, doc.getIntAttribute("bpm")), jlimit(0, 4, doc.getIntAttribute("scale")),
                 jlimit(0, 11, doc.getIntAttribute("key")), jlimit(1, 9999, doc.getIntAttribute("seed"))};
    }
    for (auto* node : doc.getChildWithTagNameIterator("strip")) {
        int i = node->getIntAttribute("id");
        Strip s;
        s.seq = {node->getStringAttribute("name"), node->getStringAttribute("bases").toStdString()};
        s.seq.count();
#define READ(prop, l, h) s.prop = jlimit(l, h, node->getIntAttribute(#prop, s.prop))
        READ(step, 0, 6);
        READ(chance, 0, 100);
        READ(gate, 1, 100);
        READ(octave, -3, 3);
        READ(voice, 0, 5);
        READ(channel, 1, 16);
        READ(level, 0, 125);
        READ(pan, -100, 100);
        READ(a, 0, 100);
        READ(b, 0, 100);
        READ(muted, 0, 1);
        READ(solo, 0, 1);
        READ(midi, 0, 1);
        READ(dnaGate, 0, 1);
#undef READ
        {
            const ScopedLock lock(e.mutex);
            e.strip[i] = std::move(s);
            e.rt[i].reset = true;
        }
        for (int j = 0; j < 3; j++)
            e.replace(i, j);
        for (auto* p : node->getChildWithTagNameIterator("slot")) {
            int j = p->getIntAttribute("index", -1);
            auto* xml = p->getChildByName("PLUGIN");
            PluginDescription desc;
            if (!xml || !desc.loadFromXml(*xml) || j < (i < tracks ? 0 : 1) || j > 2)
                continue;
            if (list.empty())
                list = inventory(e);
            auto found = std::find_if(list.begin(), list.end(), [&](auto& item) {
                return item.id == desc.fileOrIdentifier && item.format->getName() == desc.pluginFormatName;
            });
            if (found == list.end()) {
                errors.add(desc.name + " missing");
                continue;
            }
            MemoryBlock state;
            state.fromBase64Encoding(p->getStringAttribute("state"));
            auto error = e.attach(i, j, desc, state);
            if (error.isNotEmpty())
                errors.add(desc.name + " " + error);
            else {
                const ScopedLock lock(e.mutex);
                e.rt[i].slots[j].bypass = p->getBoolAttribute("bypass");
            }
        }
    }
    return errors.joinIntoString("  /  ");
}
} // namespace genoma
