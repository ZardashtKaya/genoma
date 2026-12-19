#pragma once
#include "ScoreView.h"
namespace genoma {
void Studio::mixer() {
    text({22, 124, 200, 30}, "MIXER", 18, paper, true);
    text({167, 124, width - 445, 30}, "INSTRUMENT   /   2 INSERTS   /   POST-FADER SENDS   /   STEREO OUT",
         12, quiet);
    button({width - 257, 125, 110, 26},
           first() ? String::fromUTF8("Tracks 1–5") : String::fromUTF8("Tracks 6–10"),
           [this] { selected = first() ? 0 : 5; });
    button({width - 139, 125, 117, 26}, "Hide editors", [this] { closeEditors(); });
    for (int k = 0; k < 8; k++) {
        int i = k < 5 ? k + first() : auxA + k - 5;
        auto& s = strip[i];
        int x = 22 + k * (width - 38) / 8, w = 22 + (k + 1) * (width - 38) / 8 - x - 6;
        Box b{x, 166, w, height - 211};
        rect(b, k == 7 ? panel : deep.withAlpha(.54f));
        frame(b, selected == i ? paper : line);
        if (i < tracks)
            hit(b, [this, i] { selected = i; });
        x += 8;
        w -= 16;
        mid({x, 175, w, 20},
            k < 5 ? padded(i + 1) + " " + s.seq.name : StringArray{"AUX A", "AUX B", "MASTER"}[k - 5], 13,
            paper, true);
        if (k < 5 && !s.seq.events()) {
            button({x, 210, w, 28}, "+ Track", [this, i] {
                selected = i;
                tab = 2;
            });
            continue;
        }
        for (int j = 0; j < 3; j++) {
            int y = 205 + j * 48;
            if (j == 0 && k >= 5) {
                mid({x, y + 7, w, 28}, StringArray{"Reverb", "Echo", "Stereo"}[k - 5], 14, mint, true);
                continue;
            }
            auto& r = rt[i].slots[j];
            text({x, y, w, 15}, j ? "FX " + String(j) : "INSTRUMENT", 11, quiet, true);
            Box box{x, y + 16, w, 25};
            button(
                box, j ? (r.processor ? r.desc.name : "+ Insert") : voiceName(i),
                [this, i, j, box] { slotMenu(box, i, j); }, false, "Load, edit or remove a plug-in", 12);
            if (r.processor)
                dot(x + w - 5, y + 7, 2.5f, r.bypass ? orange : mint);
        }
        if (k < 5) {
            text({x, 350, w, 18}, "SEND A / B", 11, quiet, true);
            number({x, 370, w / 2 - 2, 25}, s.a, 0, 100, "", "Reverb send");
            number({x + w / 2 + 2, 370, w / 2 - 2, 25}, s.b, 0, 100, "", "Delay send");
            button(
                {x, 405, w / 2 - 2, 24}, "MIDI",
                [this, i] {
                    change([&] { strip[i].midi ^= true; });
                    if (!engine.output)
                        notice("Choose a port using MIDI off in the transport.");
                },
                s.midi, "Route notes to the selected MIDI port", 11);
            StringArray channels;
            for (int j = 1; j <= 16; j++)
                channels.add(String(j));
            choose(
                {x + w / 2 + 2, 405, w / 2 - 2, 24}, String(s.channel), channels, s.channel - 1,
                [this, i](int v) { change([&] { strip[i].channel = v + 1; }); }, "MIDI channel");
        } else {
            mid({x, 366, w, 22}, k == 5 ? "ROOM  81%" : k == 6 ? "1/8 DOTTED" : "SOFT CLIP", 12, quiet);
            mid({x, 392, w, 22}, k == 5 ? "100% WET" : k == 6 ? "FEEDBACK 43%" : "L  /  R", 12, quiet);
        }
        number({x, 442, w, 25}, s.pan, -100, 100, "", "Stereo position", "Pan ");
        int top = 487, bottom = height - 128;
        Box slider{x, top, w, bottom - top};
        int midX = x + w / 2 - 12, yy = bottom - (bottom - top) * s.level / 125;
        rect({midX - 3, top, 6, bottom - top}, deep);
        rect({midX - 1, yy, 2, bottom - yy}, mint);
        for (int j = 0; j <= 10; j++)
            rect({midX - 25, top + (bottom - top) * j / 10, j % 2 ? 8 : 13, 1}, quiet);
        rect({midX - 14, yy - 6, 28, 12}, paper);
        rect({midX - 14, yy, 28, 1}, deep);
        float peak = std::sqrt(jlimit(0.f, 1.f, rt[i].peak.load()));
        for (int t = 0; t < bottom - top; t += 5)
            rect({x + w - 20, bottom - t, 12, 3},
                 t < peak * (bottom - top) ? (t > .85 * (bottom - top) ? orange : mint) : line);
        int start = s.level;
        hit(
            slider, [] {}, "Drag vertically to set level",
            [this, start, i, top, bottom](int, int dy) {
                change([&] { strip[i].level = jlimit(0, 125, start - dy * 125 / (bottom - top)); });
            });
        number({x, bottom + 15, w, 24}, s.level, 0, 125, "%", "Volume");
        button(
            {x, bottom + 46, k < 5 ? w / 2 - 2 : w, 25}, "Mute",
            [this, i] { change([&] { strip[i].muted ^= true; }); }, s.muted, "Mute audio", 12);
        if (k < 5)
            button(
                {x + w / 2 + 2, bottom + 46, w / 2 - 2, 25}, "Solo",
                [this, i] { change([&] { strip[i].solo ^= true; }); }, s.solo, "Solo track", 12);
    }
}
void Studio::sources() {
    int end = width - 22;
    text({22, 123, 270, 35}, "SEQUENCE LIBRARY", 17, paper, true);
    text({300, 123, width - 725, 35}, libraryName + "   /   " + String(library.size()) + " RECORDS", 13,
         quiet);
    button({end - 387, 126, 122, 28}, downloading ? "Loading..." : "From URL", [this] { fromWeb(); });
    button({end - 257, 126, 120, 28}, "Demo records", [this] {
        library = demo();
        source = offset = 0;
        libraryName = "Synthetic demo";
    });
    button({end - 129, 126, 129, 28}, "Import file", [this] { file(2); });
    int rows = (height - 295) / 28;
    frame({22, 170, 300, height - 226});
    text({35, 177, 270, 24}, "RECORDS", 13, paper, true);
    for (int k = 0; k < rows && k + offset < (int)library.size(); k++) {
        int n = k + offset;
        Box row{23, 207 + 28 * k, 298, 28};
        if (source == n || row.contains(pointer))
            rect(row, source == n ? paper : panel);
        text(row.reduced(10, 0).withTrimmedRight(60), library[n].name, 13, source == n ? deep : paper);
        right(row.reduced(10, 0).withWidth(277), String(library[n].size()), 12, source == n ? deep : quiet);
        hit(row, [this, n] { source = n; });
    }
    button({32, height - 97, 62, 27}, "Prev", [this, rows] { offset = jmax(offset - rows, 0); });
    mid({94, height - 97, 155, 27},
        String(1 + offset) + " - " + String(jmin(offset + rows, (int)library.size())), 13, quiet);
    button({248, height - 97, 62, 27}, "Next", [this, rows] {
        if (offset + rows < (int)library.size())
            offset += rows;
    });
    auto& s = library[source];
    int x = 347, w = end - x;
    text({x, 171, w - 290, 26}, s.name, 18, paper, true);
    right({x + w - 290, 171, 290, 26}, String(s.size()) + " NT    /    " + String(s.events()) + " EVENTS", 13,
          mint);
    int cols = ((w - 24) / 91) * 9;
    for (int k = 0; k < 5; k++) {
        int p = cols * k;
        if (p >= s.size())
            break;
        for (int j = 0; j < cols && p + j < s.size(); j += 9)
            text({x + j / 9 * 91, 206 + k * 23, 91, 22}, String(s.bases.substr(p + j, 9)), 15,
                 j % 18 ? quiet : paper);
    }
    rect({x, 335, w, 1}, line);
    text({x, 343, w, 24}, "TRACK ASSIGNMENT", 13, paper, true);
    button({end - 301, 345, 148, 26}, "Replace " + padded(selected + 1), [this] { add(source, selected); });
    button({end - 145, 345, 145, 26}, "+ New track", [this] { add(source, -1); }, true);
    int dh = (height - 447) / 10;
    for (int i = 0; i < tracks; i++) {
        auto& seq = strip[i].seq;
        int y = 379 + i * dh;
        Box row{x, y, w, dh - 1};
        if (selected == i || row.contains(pointer))
            rect(row, panel);
        hit(row, [this, i] { selected = i; });
        text({x + 8, y, 218, dh}, padded(i + 1) + "   " + (seq.events() ? seq.name : "Empty"), 13,
             selected == i ? paper : quiet, true);
        if (seq.events()) {
            int len = w - 425;
            for (int j = 0; j < len; j += 3) {
                int v = seq.value((int)((int64)j * seq.events() / len) * 9);
                rect({x + 233 + j, y + dh - 5 - (dh - 11) * v / 63, 2, 1 + (dh - 11) * v / 63}, quiet);
            }
            right({end - 185, y, 100, dh}, String(seq.events()) + " EV", 12, quiet);
            button(
                {end - 68, y + 2, 66, dh - 4}, "Clear", [this, i] { remove(i); }, false,
                "Clear this track and its plug-ins", 11);
        }
    }
    text({x, height - 65, w, 20}, "Drop FASTA, BAM or text here. Each set of nine letters becomes one event.",
         12, quiet);
}
} // namespace genoma
