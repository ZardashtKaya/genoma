#pragma once
#include "Project.h"
namespace genoma {
using Box = Rectangle<int>;
using Action = std::function<void()>;
const Colour bg(0xff084849), panel(0xff0b5050), deep(0xff063e40), line(0xff42716c), quiet(0xff92b4a9),
    paper(0xfff3ebc7), mint(0xffa0e4c4), orange(0xffffb28b);
struct Hit {
    Box area;
    Action click;
    std::function<void(int, int)> drag;
    String help;
};
struct Canvas : Component {
    Graphics* gfx = nullptr;
    std::vector<Hit> hits;
    Hit active;
    Point<int> pointer{-1, -1};
    int width = 1200, height = 800;
    float zoom = 1;
    String status;
    double until = 0;
    virtual void draw() = 0;
    void paint(Graphics& g) override {
        g.fillAll(bg);
        zoom = jmin(1.f, getWidth() / 1120.f, getHeight() / 735.f);
        width = (int)(getWidth() / zoom);
        height = (int)(getHeight() / zoom);
        g.addTransform(AffineTransform::scale(zoom));
        hits.clear();
        gfx = &g;
        draw();
        gfx = nullptr;
    }
    void notice(String msg) {
        status = msg;
        until = Time::getMillisecondCounterHiRes() + 5500;
        repaint();
    }
    void rect(Box b, Colour colour) {
        gfx->setColour(colour);
        gfx->fillRect(b);
    }
    void frame(Box b, Colour colour = line) {
        gfx->setColour(colour);
        gfx->drawRect(b);
    }
    void rule(float x, float y, float xx, float yy, Colour col = line, float thick = 1) {
        gfx->setColour(col);
        gfx->drawLine(x, y, xx, yy, thick);
    }
    void dot(float x, float y, float radius, Colour col) {
        gfx->setColour(col);
        gfx->fillEllipse(x - radius, y - radius, radius * 2, radius * 2);
    }
    void text(Box b, String s, int size = 13, Colour c = paper, bool bold = false,
              int align = Justification::centredLeft) {
        gfx->setFont(Font(FontOptions("Menlo", float(size), bold ? Font::bold : Font::plain)));
        gfx->setColour(c);
        gfx->drawText(s, b, align, true);
    }
    void mid(Box b, String s, int size = 13, Colour c = paper, bool bold = false) {
        text(b, s, size, c, bold, Justification::centred);
    }
    void right(Box b, String s, int size = 13, Colour c = paper, bool bold = false) {
        text(b, s, size, c, bold, Justification::centredRight);
    }
    void hit(Box b, Action action, String help = "", std::function<void(int, int)> drag = {}) {
        hits.push_back({b, action, drag, help});
    }
    Hit findHit() {
        for (auto it = hits.rbegin(); it != hits.rend(); it++)
            if (it->area.contains(pointer))
                return *it;
        return {};
    }
    void button(Box b, String label, Action action, bool on = false, String help = "", int size = 13) {
        bool hover = b.contains(pointer);
        rect(b, on ? paper : hover ? line : deep);
        frame(b, on || hover ? paper : line);
        mid(b, label, size, on ? deep : paper, true);
        hit(b, action, help);
    }
    void menu(Box b, PopupMenu& m, std::function<void(int)> callback) {
        auto opt = PopupMenu::Options()
                       .withTargetScreenArea(localAreaToGlobal((b.toFloat() * zoom).toNearestInt()))
                       .withMinimumWidth(b.getWidth());
        m.showMenuAsync(opt, [self = SafePointer<Canvas>(this), callback](int id) {
            if (self && id)
                callback(id);
        });
    }
    void choose(Box b, String value, StringArray items, int selected, std::function<void(int)> set,
                String help = "") {
        rect(b, deep);
        frame(b, b.contains(pointer) ? paper : line);
        text(b.reduced(7, 0).withTrimmedRight(10), value, 13, paper, true);
        int x = b.getRight() - 11, y = b.getCentreY();
        rule(x - 3, y - 1, x, y + 2, quiet);
        rule(x, y + 2, x + 3, y - 1, quiet);
        hit(
            b,
            [=, this] {
                PopupMenu m;
                for (int i = 0; i < items.size(); i++)
                    m.addItem(i + 1, items[i], true, i == selected);
                menu(b, m, [set](int id) { set(id - 1); });
            },
            help);
    }
    virtual void change(Action a) = 0;
    void number(Box b, int& target, int low, int high, String suffix = "", String help = "",
                String prefix = "") {
        auto apply = [=, &target, this](int value) { change([&] { target = jlimit(low, high, value); }); };
        rect(b, deep);
        frame(b, b.contains(pointer) ? paper : line);
        rect({b.getX() + 1, b.getBottom() - 2, (b.getWidth() - 2) * (target - low) / (high - low), 1}, mint);
        mid(b, prefix + String(target) + suffix, 13, paper, true);
        mid(b.withWidth(18), "-", 13, quiet);
        mid(b.withLeft(b.getRight() - 18), "+", 13, quiet);
        int start = target;
        hit(
            b,
            [=, this] {
                int x = pointer.x - b.getCentreX();
                if (std::abs(x) > b.getWidth() / 2 - 19)
                    apply(start + (x > 0 ? 1 : -1));
            },
            help + "   /   Drag or use - and +",
            [=](int x, int y) { apply(start + (x - y) / (high - low <= 12 ? 12 : 2)); });
    }
    void mouseMove(const MouseEvent& e) override {
        pointer = (e.position / zoom).toInt();
        auto h = findHit();
        setMouseCursor(h.drag    ? MouseCursor::UpDownResizeCursor
                       : h.click ? MouseCursor::PointingHandCursor
                                 : MouseCursor::NormalCursor);
        repaint();
    }
    void mouseExit(const MouseEvent&) override {
        pointer = {-1, -1};
        repaint();
    }
    void mouseDown(const MouseEvent& e) override {
        grabKeyboardFocus();
        pointer = (e.position / zoom).toInt();
        active = findHit();
        if (active.click)
            active.click();
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override {
        if (active.drag)
            active.drag(int(e.getDistanceFromDragStartX() / zoom), int(e.getDistanceFromDragStartY() / zoom));
        repaint();
    }
    void mouseUp(const MouseEvent&) override { active = {}; }
};

class Floating : public DocumentWindow {
  public:
    Floating(String title, Component* content, bool resize) : DocumentWindow(title, deep, closeButton) {
        setUsingNativeTitleBar(true);
        setContentOwned(content, true);
        setResizable(resize, false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    void closeButtonPressed() override { setVisible(false); }
};
class Browser : public Component, private ListBoxModel {
    TextEditor search;
    ListBox list{"Plug-ins", this};
    std::vector<Candidate> all, filtered;
    std::function<void(Candidate)> pick;
    void filter() {
        filtered.clear();
        for (auto& c : all)
            if ((c.name + " " + c.format->getName()).containsIgnoreCase(search.getText()))
                filtered.push_back(c);
        list.updateContent();
        list.selectRow(0);
        list.repaint();
    }
    int getNumRows() override { return (int)filtered.size(); }
    void paintListBoxItem(int row, Graphics& g, int w, int h, bool selected) override {
        if (!isPositiveAndBelow(row, getNumRows()))
            return;
        auto& c = filtered[row];
        g.fillAll(selected ? paper : row % 2 ? bg : deep);
        g.setColour(selected ? deep : quiet);
        g.setFont(FontOptions("Menlo", 13, Font::bold));
        g.drawText(c.format->getName() == "VST3" ? "VST3" : "AU", 10, 0, 55, h, Justification::centredLeft);
        g.setColour(selected ? deep : paper);
        g.drawText(c.name, 68, 0, w - 88, h, Justification::centredLeft);
    }
    void returnKeyPressed(int row) override {
        if (isPositiveAndBelow(row, getNumRows()))
            pick(filtered[row]);
    }
    void listBoxItemDoubleClicked(int row, const MouseEvent&) override { returnKeyPressed(row); }

  public:
    Browser(const std::vector<Candidate>& items, bool instrument, std::function<void(Candidate)> cb)
        : pick(cb) {
        for (auto& c : items)
            if (c.format->getName() == "VST3" || c.id.contains("Synths/") == instrument)
                all.push_back(c);
        search.setTextToShowWhenEmpty(
            String::fromUTF8("Search AU / VST3     ·     Double-click or press Return to load"), quiet);
        search.onTextChange = [this] { filter(); };
        search.onReturnKey = [this] { returnKeyPressed(list.getSelectedRow()); };
        addAndMakeVisible(search);
        addAndMakeVisible(list);
        list.setRowHeight(29);
        list.setColour(ListBox::backgroundColourId, deep);
        setSize(510, 480);
        filter();
    }
    void resized() override {
        auto b = getLocalBounds().reduced(10);
        search.setBounds(b.removeFromTop(32));
        list.setBounds(b.withTrimmedTop(8));
    }
    void focusSearch() { search.grabKeyboardFocus(); }
};
} // namespace genoma
