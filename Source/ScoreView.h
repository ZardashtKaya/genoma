#pragma once
#include "Studio.h"
namespace genoma {
void Studio::draw() {
    const int end = width - 22;
    rect({0, 0, width, 57}, deep);
    for (int i = 0; i < 17; i++) {
        float u = std::cos(i * .39f + .25f) * 9, v = std::cos((i + 1) * .39f + .25f) * 9;
        float y = 12 + i * 2;
        if (i % 2 == 0)
            rule(34 - u, y, 34 + u, y, quiet);
        for (int sign : {-1, 1})
            rule(34 + sign * u, y, 34 + sign * v, y + 2, paper, 1.45f);
    }
    text({56, 0, 160, 56}, "G E N O M A", 21, paper, true);
    rule(207, 17, 207, 40);
    text({224, 0, width - 870, 56}, title, 14, quiet);
    for (int j = 0; j < 3; j++)
        button(
            {end - 622 + j * 105, 13, 106, 30}, StringArray{"SCORE", "MIXER", "LIBRARY"}[j],
            [this, j] { tab = j; }, tab == j, "View " + String(j + 1));
    button(
        {end - 284, 13, 82, 30}, "+ Import", [this] { file(2); }, false,
        "Import FASTA, BAM or plain text   /   Cmd I");
    button({end - 196, 13, 60, 30}, "Open", [this] { file(0); }, false, "Open a project   /   Cmd O");
    button(
        {end - 130, 13, 60, 30}, "Save", [this] { file(1); }, false,
        "Save a copy with sequences and plug-in states   /   Cmd S");
    button({end - 64, 13, 64, 30}, "Audio", [this] { device(); }, false, "Audio output and buffer settings");
    rect({0, 56, width, 1}, line);
    button(
        {22, 69, 90, 32}, engine.playing ? "II PAUSE" : "   PLAY", [this] { play(); }, !engine.playing,
        "Play or pause   /   Space");
    if (!engine.playing) {
        Path p;
        p.addTriangle(39, 80, 39, 90, 47, 85);
        gfx->setColour(deep);
        gfx->fillPath(p);
    }
    button({118, 69, 34, 32}, "", [this] { stop(); }, false, "Stop and return to the beginning   /   Esc");
    rect({130, 80, 10, 10}, paper);
    button(
        {158, 69, 62, 32}, "Panic", [this] { change([&] { engine.panic = true; }); }, false,
        "Silence current notes and clear the effect tails");
    double beat = engine.position;
    text({240, 70, 102, 30},
         padded(int(beat) / 4 + 1, 3) + "." + String(int(beat) % 4 + 1) + "." + padded(int(beat * 100) % 100),
         18, mint, true);
    rule(346, 71, 346, 99);
    text({365, 70, 32, 30}, "BPM", 12, quiet, true);
    number({397, 70, 78, 30}, cfg.bpm, 15, 300, "", "Tempo");
    choose(
        {493, 70, 54, 30}, roots[cfg.root], roots, cfg.root, [this](int n) { change([&] { cfg.root = n; }); },
        "Root note");
    choose(
        {551, 70, 127, 30}, scales[cfg.scale], scales, cfg.scale,
        [this](int n) { change([&] { cfg.scale = n; }); }, "Pitch scale");
    text({697, 70, 41, 30}, "SEED", 12, quiet, true);
    number({738, 70, 81, 30}, cfg.seed, 1, 9999, "", "Probability seed, applied after Stop");
    Box port{end - 257, 70, 144, 30};
    button(
        port, midiName, [this, port] { midiMenu(port); }, engine.output != nullptr,
        "Select an external MIDI destination or create a virtual port");
    meter(mainBus, {end - 95, 81, 95, 9});
    rect({22, 113, end - 22, 1}, line);
    if (tab == 0)
        score();
    else if (tab == 1)
        mixer();
    else
        sources();
    rect({0, height - 31, width, 31}, deep);
    auto info = findHit().help;
    if (info.isEmpty())
        info = String::fromUTF8("SPACE  Play / Pause     ESC  Stop     1–3  Views     Drag values to adjust");
    bool message = Time::getMillisecondCounterHiRes() < until;
    if (!message)
        until = 0;
    text({22, height - 31, width - 330, 31}, message ? status : info, 12, message ? mint : quiet);
    right({width - 301, height - 31, 278, 31},
          String(engine.rate / 1000, 1) + " kHz   /   " + String(engine.quantum) + " samples   /   " +
              padded(count()) + " tracks",
          12, quiet);
}
void Studio::lane(int i, Box b) {
    auto& s = strip[i];
    auto& seq = s.seq;
    int x = b.getX(), y = b.getY(), h = b.getHeight(), end = b.getRight();
    const int left = x + 117;
    int current = jmin(rt[i].index.load(), seq.events() - 1);
    bool chosen = i == selected;
    if (chosen || b.contains(pointer))
        rect(b, chosen ? panel : line.withAlpha(.2f));
    rect({x, b.getBottom() - 1, b.getWidth(), 1}, line.withAlpha(.45f));
    if (chosen)
        rect({x, y + 4, 2, h - 8}, paper);
    text({x + 10, b.getCentreY() - 20, 104, 22}, padded(i + 1) + " " + seq.name, 13, chosen ? paper : quiet,
         true);
    text({x + 10, b.getCentreY() + 2, 105, 16}, String(seq.events()) + " EV  " + steps[s.step], 11, quiet);
    if (rt[i].hit)
        dot(left - 10, b.getCentreY(), 3.2f, mint);
    if (seq.events() == 0) {
        text({left, y, 150, h}, "+ Add sequence", 13, quiet);
        hit(b, [this, i] {
            selected = i;
            tab = 2;
        });
        return;
    }
    auto yaw = angle, pitch = tilt;
    hit(
        b, [this, i] { selected = i; }, "Select track   /   Drag in Perspective to rotate the score",
        [this, yaw, pitch](int dx, int dy) {
            if (perspective) {
                angle = yaw + dx * .01f;
                tilt = jlimit(-1.3f, 1.3f, pitch + dy * .01f);
            }
        });
    Graphics::ScopedSaveState state(*gfx);
    gfx->reduceClipRegion(Box{left, y, end - left, h});
    float w = 12, centre = (left + end) * .5f;
    int side = (end - left) / 24 + 2;
    float cy = y + (h - 20) * .53f;
    auto idx = [&](int k) {
        int len = seq.events() * 9;
        return (current * 9 + 4 + k + len * ((side + 10) / len + 2)) % len;
    };
    auto pt = [&](int k, int strand) {
        int n = idx(k), code = seq.value(n / 3 * 3);
        float depth = (code / 63.f - .5f) * (h - 16) * .62f;
        int base = digit(seq.bases[n / 3 * 3 + strand]);
        float vertical = (1.5f - base) * (h - 25) / 4.5f;
        float dx = (k + strand - n % 3) * w;
        if (!perspective)
            return Point<float>{centre + dx, cy + vertical + depth * .25f};
        float z = depth * std::cos(angle) - vertical * std::sin(angle);
        return Point<float>{centre + dx * (1 + z * .003f) + z * .6f,
                            cy + (vertical * std::cos(angle) + depth * std::sin(angle)) * std::cos(tilt) +
                                z * std::sin(tilt)};
    };
    for (int k = -side; k <= side; k++) {
        float xx = centre + k * w;
        if (idx(k) % 9 == 0)
            rule(xx - 6, y + 3, xx - 6, y + h - 4, line.withAlpha(.5f));
        if (idx(k) % 3 == 0) {
            float bar = 3 + (h - 28) * .75f * seq.value(idx(k)) / 63;
            rule(xx - 3, cy - bar * .5f, xx + 28, cy - bar * .5f, line.withAlpha(.56f), .8f);
            rule(xx - 3, cy - bar * .5f, xx - 3, cy + bar * .5f, line.withAlpha(.56f), .8f);
            for (int j = 0; j < 3; j++) {
                auto a = pt(k, j), d = pt(k + 3, j);
                auto c = j == 1 ? mint : paper;
                rule(a.x, a.y, d.x, d.y, c.withAlpha(j == 1 ? .52f : .33f), .8f);
                if (j < 2) {
                    auto v = pt(k, j + 1);
                    rule(a.x, a.y, v.x, v.y, quiet.withAlpha(.38f), .7f);
                }
                dot(a.x, a.y, chosen ? 1.6f : 1.25f, c.withAlpha(chosen ? .91f : .69f));
            }
        }
        auto c = std::abs(k) <= 4 ? (rt[i].hit ? mint : paper) : quiet.withAlpha(.68f);
        mid({(int)xx - 6, y + h - 22, 12, 20}, String::charToString(seq.bases[idx(k)]),
            std::abs(k) <= 4 ? 15 : 13, c, std::abs(k) <= 4);
    }
    rect({int(centre) - 54, y + 2, 108, 2}, chosen ? paper : quiet);
    rect({int(centre) - 54, y + 4, 108, h - 6}, paper.withAlpha(.044f));
    for (int j : {-1, 1})
        rule(centre + 54 * j, y + 3, centre + 54 * j, y + 9, paper);
    if (chosen && b.contains(pointer) && pointer.x >= left) {
        int k = int(std::round((pointer.x - centre) / w)), start = k - idx(k) % 3;
        rect({int(centre + start * w) - 6, y + 3, 36, h - 5}, mint.withAlpha(.19f));
    }
}
void Studio::card(int i, Box b) {
    int x = b.getX() + 10, y = b.getY(), w = b.getWidth() - 20;
    auto& s = strip[i];
    bool chosen = selected == i;
    rect(b, chosen ? panel : deep.withAlpha(.5f));
    frame(b, chosen ? paper : line);
    hit(b, [this, i] { selected = i; });
    if (!s.seq.events()) {
        button({x, y + 76, w, 30}, "+ Add track", [this, i] {
            selected = i;
            tab = 2;
        });
        return;
    }
    text({x, y + 4, w - 68, 25}, padded(i + 1) + " " + s.seq.name, 14, paper, true);
    button(
        {x + w - 56, y + 5, 26, 22}, "M", [this, i] { change([&] { strip[i].muted ^= true; }); }, s.muted,
        "Mute");
    button(
        {x + w - 26, y + 5, 26, 22}, "S", [this, i] { change([&] { strip[i].solo ^= true; }); }, s.solo,
        "Solo");
    auto index = jmin(s.seq.events() - 1, rt[i].index.load());
    String info = padded(index + 1, 3) + "/" + padded(s.seq.events(), 3) + "   " +
                  triplet(s.seq.value(9 * index)) + "   " +
                  MidiMessage::getMidiNoteName(cfg.note(s.seq.value(9 * index), s.octave), true, true, 4);
    text({x, y + 30, w - 43, 18}, info, 12, rt[i].hit ? mint : quiet);
    meter(i, {x + w - 42, y + 36, 42, 6});
    Box slot{x, y + 53, w, 25};
    button(
        slot, voiceName(i), [this, i, slot] { slotMenu(slot, i, 0); }, false,
        "Choose a built-in voice, AU or VST3 instrument");
    int half = (w - 7) / 2;
    for (int k = 0; k < 4; k++) {
        Box box{x + k % 2 * (half + 7), y + 82 + k / 2 * 48, half, 18};
        text(box, StringArray{"STEP", "CHANCE", "DURATION", "OCTAVE"}[k], 11, quiet, true);
        box = box.translated(0, 18).withHeight(25);
        if (k == 0)
            choose(
                box, steps[s.step], steps, s.step,
                [this, i](int step) { change([&] { strip[i].step = step; }); }, "Step length in whole notes");
        if (k == 1)
            number(box, s.chance, 0, 100, "%", "Probability");
        if (k == 2) {
            Box mode{box.getRight() - 22, box.getY() - 18, 22, 17};
            button(
                mode, "D", [this, i] { change([&] { strip[i].dnaGate ^= true; }); }, s.dnaGate,
                "Toggle duration from the third triplet", 10);
            if (s.dnaGate)
                mid(box, "DNA", 13, mint, true);
            else
                number(box, s.gate, 1, 100, "%", "Gate length");
        }
        if (k == 3)
            number(box, s.octave, -3, 3, "", "Octave shift", s.octave > 0 ? "+" : "");
    }
}
} // namespace genoma
namespace genoma {
void Studio::molecule(int x, int y, int base, int n) {
    auto color = n ? paper : quiet;
    text({x, y, 100, 17}, StringArray{"A ADENINE", "C CYTOSINE", "G GUANINE", "T THYMINE"}[base], 11, color,
         true);
    right({x + 97, y, 31, 17}, "x" + String(n), 11, color);
    x += base % 2 == 0 ? 52 : 63;
    y += 55;
    auto edge = [&](int a, int b, int c, int d) { rule(x + a, y + b, x + c, y + d, color, .95f); };
    auto atom = [&](int a, int b, String label) {
        Box r{x + a - 6, y + b - 5, 12, 10};
        rect(r, bg);
        mid(r, label, 10, color, true);
    };
    edge(0, -17, 15, -9);
    edge(15, -9, 15, 9);
    edge(15, 9, 0, 17);
    edge(0, 17, -15, 9);
    edge(-15, 9, -15, -9);
    edge(-15, -9, 0, -17);
    edge(-12, -7, -12, 7);
    edge(12, 7, 0, 14);
    bool carbonyl = base >= 2;
    edge(0, -17, 0, -26);
    if (carbonyl)
        edge(3, -16, 3, -26);
    mid({x - 18, y - 37, 36, 12}, carbonyl ? "O" : String::fromUTF8("NH₂"), 11, color);
    if (base % 2 == 0) {
        edge(15, -9, 31, -14);
        edge(31, -14, 41, 0);
        edge(41, 0, 31, 14);
        edge(31, 14, 15, 9);
        edge(30, -10, 37, 0);
        atom(31, -14, "N");
        atom(31, 14, "N");
        atom(-15, -9, "N");
        atom(0, 17, "N");
        if (!carbonyl)
            edge(2, -14, 12, -8);
        else {
            edge(-15, 9, -26, 15);
            mid({x - 49, y + 9, 27, 12}, String::fromUTF8("H₂N"), 10, color);
        }
    } else {
        edge(15, 9, 25, 15);
        edge(15, 6, 26, 12);
        atom(28, 15, "O");
        atom(0, 17, "N");
        atom(15, -9, "N");
        if (base == 3) {
            edge(-15, -9, -25, -15);
            mid({x - 48, y - 22, 27, 12}, String::fromUTF8("H₃C"), 10, color);
        } else
            edge(2, -14, 12, -8);
    }
}
void Studio::details(Box b) {
    auto& s = strip[selected];
    auto& seq = s.seq;
    if (!seq.events())
        return;
    int x = b.getX(), y = b.getY(), w = b.getWidth(), i = jmin(rt[selected].index.load(), seq.events() - 1);
    int hovered = i * 9 + 3;
    int laneTop = 163, laneH = (y - laneTop) / 5, left = x + 117;
    if (pointer.x >= left && pointer.x < b.getRight() && pointer.y >= laneTop &&
        pointer.y < laneTop + 5 * laneH && (pointer.y - laneTop) / laneH == selected - first()) {
        int k = int(std::round((pointer.x - (left + b.getRight()) * .5) / 12.));
        int len = seq.events() * 9;
        hovered = ((i * 9 + 4 + k) % len + len) % len;
        hovered -= hovered % 3;
    }
    rect({x, y, w, 1}, line);
    text({x, y + 4, w - 100, 20},
         "EVENT " + padded(i + 1, 3) + "/" + padded(seq.events(), 3) + "   /   " + seq.name +
             "   /   CYCLE " + padded(rt[selected].cycles + 1),
         12, paper, true);
    right({x + w - 100, y + 4, 100, 20},
          rt[selected].hit ? String::fromUTF8("GATE  ●") : String::fromUTF8("GATE  ○"), 12,
          rt[selected].hit ? mint : quiet);
    for (int k = 0; k < 3; k++) {
        int xx = x + k * w / 3, pos = i * 9 + k * 3, v = seq.value(pos);
        auto mapped = k == 0      ? "MIDI " + String(cfg.note(v, s.octave))
                      : k == 1    ? String(v + 42) + "/127"
                      : s.dnaGate ? String(int(10 + v * 1.4)) + "%"
                                  : "MANUAL";
        text({xx, y + 25, w / 3, 18},
             StringArray{"NOTE", "VELOCITY", "READ"}[k] + "  " + triplet(v) + "   " + String(v) + "   " +
                 mapped,
             13, paper, true);
        text({xx, y + 43, w / 3, 15},
             "COD " + padded(pos / 3 + 1, 3) + "     " + String(pos + 1) + " / " + String(pos + 2) + " / " +
                 String(pos + 3),
             11, quiet);
    }
    int max = *std::max_element(seq.histogram.begin(), seq.histogram.end());
    text({x, y + 61, w - 250, 18}, "CODON USAGE   /   64 TRIPLETS", 12, paper, true);
    right({x + w - 245, y + 61, 245, 18},
          "MAX " + String(max) + "   /   " + String(seq.size() / 3) + " CODONS", 12, quiet);
    for (int k = 0; k < 64; k++) {
        int xx = x + k * w / 64, h = seq.histogram[k] * 29 / max, barW = (k + 1) * w / 64 - k * w / 64;
        Box bar{xx, y + 80, barW, 32};
        if (bar.contains(pointer)) {
            rect(bar, line);
            hit(bar, [] {}, triplet(k) + "   /   " + String(seq.histogram[k]) + " occurrences");
        }
        rect({xx, y + 111 - h, barW - 2, h + 1}, k == seq.value(hovered) ? mint : paper);
        if (k % 16 == 0)
            text({xx, y + 113, 85, 16}, padded(k) + "/" + triplet(k), 11, quiet);
    }
    right({x + w - 80, y + 113, 80, 16}, "63/TTT", 11, quiet);
    int sx = b.getRight() + 24, sy = 127, sw = width - 22 - sx;
    rect({sx - 12, sy, 1, y + 129 - sy}, line);
    text({sx, sy, sw, 17}, "SOURCE  /  " + padded(selected + 1), 12, quiet, true);
    text({sx, sy + 19, sw, 24}, seq.name, 20, paper, true);
    text({sx, sy + 44, 130, 21}, String(seq.size()) + " NT", 16, paper, true);
    right({sx + 116, sy + 44, sw - 116, 21},
          String((seq.counts[1] + seq.counts[2]) * 100. / seq.size(), 1) + " % GC", 16, paper, true);
    rect({sx, sy + 70, sw, 1}, line);
    int v = seq.value(hovered);
    std::array<int, 4> nums{};
    for (int k = 0; k < 3; k++)
        nums[digit(seq.bases[hovered + k])]++;
    int top = sy + 79, bottom = y + 125, space = (bottom - top - 80) / 2;
    for (int k = 0; k < 4; k++)
        molecule(sx + k % 2 * (sw / 2 + 4), top + k / 2 * space, k, nums[k]);
    int yy = bottom - 78;
    rect({sx, yy, sw, 1}, line);
    text({sx, yy + 6, sw, 17}, "AT CURSOR   /   CODON " + padded(hovered / 3 + 1, 4), 12, quiet, true);
    text({sx, yy + 25, 55, 28}, triplet(v), 23, paper, true);
    text({sx + 62, yy + 25, sw - 62, 28},
         String(v / 16) + String(v / 4 % 4) + String(v % 4) + "  =  " + padded(v) + "    BASE 4", 13, paper,
         true);
    for (int k = 0; k < 4; k++)
        text({sx + k * sw / 4, yy + 55, sw / 4, 19},
             String::charToString(alphabet[k]) + " " + String(seq.counts[k]), 12, quiet);
}
void Studio::score() {
    int end = width - 320, cy = height - 228, dy = cy - 141;
    text({22, 120, 210, 30}, "MOLECULAR SCORE", 17, paper, true);
    text({221, 120, end - 505, 30}, String::fromUTF8("5' → 3'   /   9 BASES PER EVENT"), 12, quiet);
    button(
        {end - 254, 123, 68, 23}, "FRONT", [this] { perspective = false; }, !perspective, "Front projection",
        11);
    button(
        {end - 185, 123, 110, 23}, "PERSPECTIVE", [this] { perspective = true; }, perspective,
        "Drag a sequence to rotate the projection", 11);
    button(
        {end - 69, 123, 69, 23}, "RESET",
        [this] {
            angle = .55f;
            tilt = .36f;
            perspective = false;
        },
        false, "Reset the score camera", 11);
    int h = (dy - 163) / 5;
    for (int k = 0; k < 5; k++)
        lane(first() + k, {22, 163 + k * h, end - 22, h});
    details({22, dy, end - 22, 130});
    for (int k = 0; k < 5; k++) {
        int x = 22 + k * (width - 36) / 5;
        card(first() + k, {x, cy, 22 + (k + 1) * (width - 36) / 5 - x - 8, 184});
    }
    if (!strip[selected].seq.events()) {
        button({end + 25, 165, 248, 33}, "+ Assign sequence", [this] { tab = 2; });
    }
    Box bank{22, 147, 110, 16};
    hit(
        bank, [this] { selected = first() == 0 ? 5 : 0; },
        String::fromUTF8("Switch between tracks 1–5 and 6–10"));
    text(bank, first() ? String::fromUTF8("06–10   ◀") : String::fromUTF8("01–05   ▶"), 11, mint, true);
    text({139, 147, end - 140, 16}, "A 0     C 1     G 2     T 3", 11, quiet);
}
} // namespace genoma
