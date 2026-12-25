/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "ui/Render.h"
#include "../common/SwtdPicture.h"

using namespace rvui;
using namespace tg;
using Panel = TreegonePanel;

namespace
{
constexpr float KD = 60.0f;                      /* a knob's size */
constexpr float KS = 50.0f;                      /* a small knob's */
constexpr float BW = 30.0f, BH = 19.0f;          /* a button's */
constexpr float BM = 7.0f;   /* round a button, inside its own component: room for its glow and shadow on the plate */
constexpr float X0 = 30.0f;
                      /* the panel's left edge (the maple before it) */

/* A right click on a control: the host's menu for its parameter (MIDI Learn, automation, ...); never a change of
 * its value. True: the click was the menu's (or a right click with nothing to show) */
static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
class Knob : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Knob(Target t, std::function<void(juce::RangedAudioParameter *)> touched) : target(std::move(t)), onTouch(std::move(touched)) {}

    void paint(juce::Graphics &g) override
    {
        /* its scale and its body are printed and rendered with the panel (its shadow falls past its bounds): here only
         * its line, drawn each time */
        if (rvui::col::theme == 4)   /* (the skin: its knob's line) */
            rvui::drawKnobPointer(g, getLocalBounds().toFloat(), juce::jlimit(0.0f, 1.0f, shownPos), false);
        else
            rvart::knobPointer(g, capOf(getLocalBounds().toFloat()), juce::jlimit(0.0f, 1.0f, shownPos), 2.4f / juce::MathConstants<float>::pi,
                               rvart::BLACK, 1 + getX() * 7 + getY() * 131);
    }
    bool isBipolar() const { return bipolar; }
    /* the knob itself in its square (the scale round it) */
    static juce::Rectangle<float> capOf(juce::Rectangle<float> r)
    {
        float d = juce::jmin(r.getWidth(), r.getHeight()) * 0.76f;
        return r.withSizeKeepingCentre(d, d);
    }
    void poll() override
    {
        auto *p = target();
        float pos = p ? p->getValue() : 0.0f;
        bool bip = false;
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
            bip = ip->getRange().getStart() == 0 && ip->getRange().getEnd() == 254;
        if (bip != bipolar && shownPos >= 0.0f)
            if (auto *pn = dynamic_cast<Panel *>(getParentComponent()))
                pn->redrawPanel();                /* (its scale under it) */
        if (pos != shownPos || bip != bipolar) {
            shownPos = pos;
            bipolar = bip;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (hostMenu(*this, e, target()))
            return;
        startY = e.position.y;
        if (auto *p = target()) {
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
                startV = ip->get();
            else
                startV = (int)std::lround(p->getValue() * 1000.0f);
            swtd::gestureBegin(p);
            if (onTouch)
                onTouch(p);
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        bool fine = e.mods.isShiftDown();
        auto *p = target();
        if (!p)
            return;
        if (onTouch)
            onTouch(p);
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd(), range = hi - lo;
            float px = juce::jlimit(1.0f, 22.0f, 230.0f / (float)juce::jmax(1, range)) * (fine ? 4.0f : 1.0f);
            p->setValueNotifyingHost(p->convertTo0to1((float)juce::jlimit(lo, hi, startV + (int)std::lround(dy / px))));
        } else {
            float v = juce::jlimit(0.0f, 1.0f, (float)startV / 1000.0f + dy / (fine ? 900.0f : 220.0f));
            p->setValueNotifyingHost(v);
        }
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        if (auto *p = target())
            swtd::gestureEnd(p);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = swtd::wheelSteps(this, w);
        auto *p = target();
        if (d == 0 || !p)
            return;
        if (onTouch)
            onTouch(p);
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int range = ip->getRange().getLength();
            int step = range > 200 ? 2 : 1;
            p->setValueNotifyingHost(p->convertTo0to1((float)juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d * step)));
        } else
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + 0.01f * (float)d));
        swtd::gestureTouch(this, p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (auto *p = target()) {
            swtd::gestureBegin(p);
            p->setValueNotifyingHost(p->getDefaultValue());
            swtd::gestureEnd(p);
        }
    }

private:
    Target target;
    std::function<void(juce::RangedAudioParameter *)> onTouch;
    bool bipolar = false, rightClick = false;
    float shownPos = -1.0f, startY = 0.0f;
    int startV = 0;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = target(); return f; }
};

/* ------------------------------------------------------------------------------ a button --- */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on) : onPress(std::move(press)), isOn(std::move(on))
    {
        setRepaintsOnMouseActivity(true);
    }
    std::function<void(juce::Rectangle<int>)> onRight;
    std::function<juce::RangedAudioParameter *()> param;   /* its parameter (a right click: the host's menu) */
    void setPress(std::function<void()> f) { onPress = std::move(f); }
    void paint(juce::Graphics &g) override
    {
        /* its body is rendered with the panel; here only what changes: lit (red through its fine grid), pressed, under
         * the mouse */
        if (rvui::col::theme == 4)   /* (the skin: the whole button, bevelled, drawn each time) */
            rvui::drawButton(g, capOf(getLocalBounds().toFloat()), lit, down, isMouseOver());
        else
            drawButtonLight(g, capOf(getLocalBounds().toFloat()), lit, down, isMouseOver());
    }
    static juce::Rectangle<float> capOf(juce::Rectangle<float> r) { return r.reduced(BM + 1.0f); }
    bool hitTest(int x, int y) override { return capOf(getLocalBounds().toFloat()).expanded(3.0f).contains((float)x, (float)y); }
    bool isLit() const { return lit; }
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param && param())
                hostMenu(*this, e, param());
            else if (onRight)
                onRight(getScreenBounds());
            return;
        }
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }

private:
    std::function<void()> onPress;
    std::function<bool()> isOn;
    bool lit = false, down = false;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it, or its printed name */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; f.label = label; return f; }
    juce::String label;
};

/* ----------------------------------------------------------------------------- LEDs --- */
class Leds : public juce::Component, public Panel::Live
{
public:
    Leds(int n, std::function<float(int)> level, std::function<void(int)> pick = {}, bool horizontal = false)
        : n(n), level(std::move(level)), pick(std::move(pick)), horizontal(horizontal), shown((size_t)n, -1.0f)
    {
    }
    void paint(juce::Graphics &g) override
    {
        for (int i = 0; i < n; i++)
            drawLed(g, centre(i), 4.6f, shown[(size_t)i]);
    }
    void poll() override
    {
        bool ch = false;
        for (int i = 0; i < n; i++) {
            float v = std::round(juce::jlimit(0.0f, 1.0f, level(i)) * 16.0f) / 16.0f;
            if (v != shown[(size_t)i]) {
                shown[(size_t)i] = v;
                ch = true;
            }
        }
        if (ch)
            repaint();
    }
    std::function<juce::RangedAudioParameter *()> param;   /* its parameter (a right click: the host's menu) */
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr) || !pick)
            return;
        float best = 1e9f;
        int bi = 0;
        for (int i = 0; i < n; i++) {
            float d = centre(i).getDistanceFrom(e.position);
            if (d < best) {
                best = d;
                bi = i;
            }
        }
        pick(bi);
    }
    /* each LED's place on the panel and how lit it is (for its glow in a dim room) */
    void each(const std::function<void(juce::Point<float>, float)> &f) const
    {
        for (int i = 0; i < n; i++)
            f(centre(i) + getPosition().toFloat(), juce::jmax(0.0f, shown[(size_t)i]));
    }

private:
    /* a margin round the LEDs, inside the component: room for their glow on the panel (fading out before its edge,
     * no box); the places given are the LEDs' own, the component grows by it once */
    static constexpr int LM = 9;
    bool grown = false, growing = false;
    void resized() override
    {
        if (grown || growing)
            return;
        grown = growing = true;
        setBounds(getBounds().expanded(LM));
        growing = false;
    }
    bool hitTest(int x, int y) override { return getLocalBounds().reduced(LM - 2).contains(x, y); }
    juce::Point<float> centre(int i) const
    {
        const float w = (float)getWidth() - 2.0f * LM, h = (float)getHeight() - 2.0f * LM;
        if (horizontal)
            return {LM + ((float)i + 0.5f) * w / (float)n, LM + h * 0.5f};
        return {LM + 6.0f, LM + ((float)i + 0.5f) * h / (float)n};
    }
    int n;
    std::function<float(int)> level;
    std::function<void(int)> pick;
    bool horizontal;
    std::vector<float> shown;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* ------------------------------------------------ FILTER's title: a click picks the filter type --- */
/* (TREEGONE's three filters on a panel laid out as the Trigon-6's: the title itself is the switch, a lamp and the
 *  type's name under it; a right click: the types and the SVF's mode in a menu) */
class TitleSwitch : public juce::Component, public Panel::Live
{
public:
    std::function<int()> value;
    std::function<juce::String()> name;
    std::function<void()> next;
    std::function<void(juce::Rectangle<int>)> menu;
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto f = font(Face::title, 9.0f * 1.3f);
        auto t = name();
        float tw = textWidth(f, t), led = 9.0f, x = ((float)getWidth() - tw - led - 5.0f) * 0.5f, y = (float)getHeight() - 9.0f;
        drawLed(g, {x + led * 0.5f, y}, 4.2f, 1.0f);
        g.setColour(col::legend);
        g.setFont(f);
        g.drawText(t, Rectangle<float>(x + led + 5.0f, y - 8.0f, tw + 4.0f, 16.0f), Justification::centredLeft, false);
    }
    void poll() override
    {
        auto t = name();
        if (t != shown) {
            shown = t;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (menu) menu(getScreenBounds());
        } else if (next)
            next();
        poll();
    }
    swtd::Found tip() { swtd::Found f; return f; }
private:
    juce::String shown;
};

/* ------------------------------------------------------------------- a seven-segment display --- */
/* a legend that follows what its control does now (the effect's two knobs: TIME / FEEDBACK, RATE / DEPTH ...) */
class LiveLegend : public juce::Component, public Panel::Live
{
public:
    LiveLegend(std::function<juce::String()> t, float size) : text(std::move(t)), size(size) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { drawLegend(g, shown, getLocalBounds().toFloat(), size); }
    void poll() override { if (auto t = text(); t != shown) { shown = t; repaint(); } }
private:
    std::function<juce::String()> text;
    juce::String shown;
    float size;
};

class Seg : public juce::Component, public Panel::Live
{
public:
    Seg(int n, std::function<juce::String()> text, std::function<float()> level = {}) : n(n), text(std::move(text)), level(std::move(level)) {}
    std::function<void(const juce::MouseEvent &)> onClick;
    std::function<void(int)> onWheel;
    void paint(juce::Graphics &g) override { drawSeg7(g, getLocalBounds().toFloat(), shown, n, shownLevel); }
    void poll() override
    {
        auto t = text();
        float l = level ? level() : 1.0f;
        if (t != shown || l != shownLevel) {
            shown = t;
            shownLevel = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (onClick && !e.mods.isPopupMenu())   /* (a right click: nothing) */
            onClick(e);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = swtd::wheelSteps(this, w);
        if (d && onWheel)
            onWheel(d);
    }

private:
    int n;
    std::function<juce::String()> text;
    std::function<float()> level;
    juce::String shown = "~";
    float shownLevel = -1.0f;
};

/* ------------------------------------------------- the name line: a red dot-matrix strip (TREEGONE's) --- */
class NameLine : public juce::Component, public Panel::Live
{
public:
    NameLine(Panel &p) : panel(p) {}
    std::function<void(const juce::MouseEvent &)> onClick;
    void poll() override
    {
        juce::String a, b;
        what(a, b);
        if (a != top || b != bottom) {
            top = a;
            bottom = b;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colour(0xff0b0303));
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(Colours::black);
        g.drawRoundedRectangle(r, 2.0f, 1.2f);
        auto in = r.reduced(9.0f, 4.0f);
        Colour on = col::accent;   /* (TREEGONE's displays: its light) */
        auto line = [&](const String &s, Rectangle<float> a, float h, float alpha) {
            g.setFont(font(Face::mono, h));
            /* (analogue: the light blooms in the smoked glass round each dot, wide and faint, then closer) */
            g.setColour(on.withAlpha(0.06f * alpha));
            for (int k = 0; k < 8; k++) {
                float an = (float)k * 0.785f;
                g.drawText(s, a.translated(2.2f * std::cos(an), 2.2f * std::sin(an)), Justification::centredLeft, true);
            }
            g.setColour(on.withAlpha(0.22f * alpha));
            for (auto o : {Point<float>(-0.8f, 0.0f), Point<float>(0.8f, 0.0f), Point<float>(0.0f, 0.8f), Point<float>(0.0f, -0.8f)})
                g.drawText(s, a.translated(o.x, o.y), Justification::centredLeft, true);
            g.setColour(on.interpolatedWith(Colours::white, 0.45f).withAlpha(alpha));
            g.drawText(s, a, Justification::centredLeft, true);
        };
        line(top, in.removeFromTop(in.getHeight() * 0.5f), 17.0f, 1.0f);
        line(bottom, in, 15.0f, 0.8f);
        /* the matrix's grid over it */
        g.setColour(Colour(0xff0b0303).withAlpha(0.45f));
        for (float y = r.getY() + 2.0f; y < r.getBottom(); y += 2.0f)
            g.drawHorizontalLine((int)y, r.getX() + 2.0f, r.getRight() - 2.0f);
        drawGlass(g, r.reduced(1.0f), 2.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (onClick && !e.mods.isPopupMenu())   /* (a right click: nothing) */
            onClick(e);
    }

private:
    void what(juce::String &a, juce::String &b) const
    {
        auto &proc = panel.proc;
        int pg = proc.getCurrentProgram();
        int src = proc.sourceOf(pg);
        juce::String where = src == 0 ? "TREEGONE " + juce::String(pg).paddedLeft('0', 3)
                             : src == 1 ? "TRIGON " + proc.trigonPlace(pg)
                                        : "USER " + juce::String(proc.numberInSource(pg) + 1).paddedLeft('0', 3);
        a = proc.programName().toUpperCase();
        if (juce::Time::getMillisecondCounterHiRes() - panel.messageAt < 4000.0 && panel.message.isNotEmpty()) {
            b = panel.message.toUpperCase();
            return;
        }
        if (panel.showingValue()) {
            if (panel.shownGlobal) {
                b = panel.shownGlobal->getName(30).toUpperCase() + ": " + panel.shownGlobal->getCurrentValueAsText();
                return;
            }
            int p = panel.shownParam;
            int v = proc.value(p);
            char t[48];
            paramText(p, v, t, sizeof t, p == P_LFO_FREQ && proc.value(P_LFO_SYNC));
            b = juce::String(PARAMS[p].name).toUpperCase() + ": " + juce::String(t);
            return;
        }
        b = where;
    }
    Panel &panel;
    juce::String top, bottom;
};
} // namespace

/* ------------------------------------------------------------------------- LIGHT's window --- */
/* the lamp's place (drag it over the small panel; a double-click: the scene's own place), SCENE (STUDIO, DAYLIGHT,
 * EVENING, STAGE, NIGHT), WARM / COOL and SOFT / HARD */
class LightPad : public juce::Component
{
public:
    explicit LightPad(Panel &p) : panel(p)
    {
        setSize(300, 196);
        scene.setButtonText("SCENE");
        scene.onClick = [this] {
            panel.applyLight(rvart::scene((rvart::light().scene + 1) % rvart::NSCENES), true);
            sync();
        };
        addAndMakeVisible(scene);
        for (auto *sl : {&warm, &hard}) {
            sl->setSliderStyle(juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            sl->setRange(0.0, 1.0);
            addAndMakeVisible(*sl);
        }
        warm.onValueChange = [this] {
            if (syncing) return;
            auto l = rvart::light();
            l.warm = 1.0f - 2.0f * (float)warm.getValue();
            l.custom = true;
            panel.applyLight(l, false);
            repaint();
        };
        hard.onDragEnd = [this] {
            auto l = rvart::light();
            l.hard = (float)hard.getValue();
            l.custom = true;
            panel.applyLight(l, true);
            repaint();
        };
        sync();
    }
    void resized() override
    {
        scene.setBounds(176, 22, 112, 28);
        warm.setBounds(176, 86, 112, 22);
        hard.setBounds(176, 140, 112, 22);
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        g.fillAll(Colour(0xff111214));
        g.setColour(rvui::col::legend);
        g.setFont(rvui::font(rvui::Face::title, 13.0f));
        g.drawText("LAMP", pad().withHeight(16.0f).translated(0.0f, -18.0f), Justification::centred, false);
        g.drawText(juce::String(rvart::sceneName(rvart::light().scene)) + (rvart::light().custom ? " *" : ""),
                   Rectangle<float>(176.0f, 54.0f, 112.0f, 16.0f), Justification::centred, false);
        g.drawText("WARM / COOL", Rectangle<float>(176.0f, 70.0f, 112.0f, 16.0f), Justification::centred, false);
        g.drawText("SOFT / HARD", Rectangle<float>(176.0f, 124.0f, 112.0f, 16.0f), Justification::centred, false);
        auto r = pad();
        g.setGradientFill(ColourGradient(Colour(0xff15171b), r.getX(), r.getY(), Colour(0xff23262c), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Colours::black);
        g.drawRoundedRectangle(r, 6.0f, 1.0f);
        const auto c = r.getCentre();
        const float R = r.getWidth() * 0.42f;
        g.setColour(Colour(0x30dbe9f2));
        g.drawEllipse(c.x - R, c.y - R, 2 * R, 2 * R, 0.8f);
        auto mini = Rectangle<float>(R * 1.3f, R * 1.3f * (float)Panel::H / (float)Panel::W).withCentre(c);
        const auto &L = rvart::light();
        float u = dragging ? at.x : L.u, v = dragging ? at.y : L.v;
        float m = jmin(1.0f, std::hypot(u, v));
        g.setColour(Colour(0x90000000));
        g.fillRoundedRectangle(mini.translated(-u * (2.0f + 5.0f * m), -v * (2.0f + 5.0f * m)).expanded(0.5f), 1.5f);
        g.setColour(Colour(0xff26262a));
        g.fillRoundedRectangle(mini, 1.5f);
        g.setColour(Colour(0xff4a4c52));
        g.fillRect(mini.withWidth(3.0f));
        g.fillRect(mini.withLeft(mini.getRight() - 3.0f));
        auto lp = c + Point<float>(u, v) * R;
        Colour lc = L.warm >= 0 ? Colours::white.interpolatedWith(Colour(0xffffb060), L.warm) : Colours::white.interpolatedWith(Colour(0xff8cc4ff), -L.warm);
        g.setGradientFill(ColourGradient(lc.withAlpha(0.55f), lp.x, lp.y, lc.withAlpha(0.0f), lp.x + 12.0f + 6.0f * (1.0f - L.hard), lp.y, true));
        g.fillEllipse(lp.x - 18, lp.y - 18, 36, 36);
        g.setColour(lc);
        g.fillEllipse(lp.x - 3.5f, lp.y - 3.5f, 7.0f, 7.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override { move(e.position); }
    void mouseDrag(const juce::MouseEvent &e) override { move(e.position); }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!dragging) return;
        dragging = false;
        auto l = rvart::light();
        l.u = at.x;
        l.v = at.y;
        l.custom = true;
        panel.applyLight(l, true);
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        dragging = false;
        panel.applyLight(rvart::scene(rvart::light().scene), true);
        sync();
    }

private:
    juce::Rectangle<float> pad() const { return {12.0f, 28.0f, 150.0f, 150.0f}; }
    void move(juce::Point<float> p)
    {
        if (!pad().contains(p) && !dragging) return;
        auto r = pad();
        auto q = (p - r.getCentre()) / (r.getWidth() * 0.42f);
        float m = std::hypot(q.x, q.y);
        if (m > 1.0f) q = q / m;
        at = q;
        dragging = true;
        repaint();
    }
    void sync()
    {
        syncing = true;
        warm.setValue(0.5 - 0.5 * rvart::light().warm, juce::dontSendNotification);
        hard.setValue(rvart::light().hard, juce::dontSendNotification);
        syncing = false;
        repaint();
    }
    Panel &panel;
    juce::TextButton scene;
    juce::Slider warm, hard;
    juce::Point<float> at;
    bool dragging = false, syncing = false;
};

/* ================================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

Panel::TreegonePanel(TreegoneProcessor &p) : proc(p)
{
    setOpaque(true);
    /* the graphics and the light as they were left (any instance) */
    rvart::setHQ(winsize::setting("TREEGONE", "hq", 1.0) > 0.5);
    rvui::setTheme(juce::jlimit(0, 4, (int)winsize::setting("TREEGONE", "skin", 0.0)));   /* SKIN, as it was left */
    {
        auto l = rvart::scene((int)winsize::setting("TREEGONE", "lightScene", 0.0));
        l.u = (float)winsize::setting("TREEGONE", "lampU", l.u);
        l.v = (float)winsize::setting("TREEGONE", "lampV", l.v);
        l.warm = (float)winsize::setting("TREEGONE", "lightWarm", l.warm);
        l.hard = (float)winsize::setting("TREEGONE", "lightHard", l.hard);
        l.custom = winsize::setting("TREEGONE", "lightCustom", 0.0) > 0.5;
        rvart::setLight(l);
        rvart::releaseRendered();
    }
    setLookAndFeel(&look);
    build();
    /* HW LINK: its window over the editor, opened from GLOBALS (the button itself is not shown) */
    hwLink = proc.hw.makeButton("HW LINK");
    addChildComponent(*hwLink);
    hwLink->setBounds(0, 0, 90, 22);
    startTimerHz(30);
}
Panel::~TreegonePanel()
{
    stopTimer();
    if (dialog)
        dialog->exitModalState(0);
    delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

void Panel::touch(int p)
{
    shownParam = p;
    shownGlobal = nullptr;
    shownAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::touchGlobal(juce::RangedAudioParameter *q)
{
    shownGlobal = q;
    shownParam = -1;
    shownAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::say(const juce::String &m)
{
    message = m;
    messageAt = juce::Time::getMillisecondCounterHiRes();
}
bool Panel::showingValue() const
{
    return (shownParam >= 0 || shownGlobal) && juce::Time::getMillisecondCounterHiRes() - shownAt < 2500.0;
}

/* ------------------------------------------------------------------------------- programs --- */
void Panel::selectDigit(int d)
{
    /* the Trigon's way: BANK and TENS chosen, a number button picks the program in them */
    int cur = proc.getCurrentProgram(), src = proc.sourceOf(cur);
    int num = proc.numberInSource(cur);
    int want = (num / 10) * 10 + d;
    for (int i = 0; i < proc.programCount(); i++)
        if (proc.sourceOf(i) == src && proc.numberInSource(i) == want) {
            proc.setCurrentProgram(i);
            shownParam = -1;
            shownGlobal = nullptr;
            return;
        }
}
void Panel::stepBank()
{
    int cur = proc.getCurrentProgram(), src = proc.sourceOf(cur), num = proc.numberInSource(cur);
    /* the next bank that has programs (wrapping round) */
    for (int k = 1; k <= 10; k++) {
        int bank = (num / 100 + k) % 10, best = -1, bestNum = 100000;
        for (int i = 0; i < proc.programCount(); i++)
            if (proc.sourceOf(i) == src && proc.numberInSource(i) / 100 == bank) {
                int n = proc.numberInSource(i);
                int score = std::abs(n % 100 - num % 100);
                if (score < bestNum) {
                    bestNum = score;
                    best = i;
                }
            }
        if (best >= 0) {
            proc.setCurrentProgram(best);
            return;
        }
    }
}
void Panel::stepTens()
{
    int cur = proc.getCurrentProgram(), src = proc.sourceOf(cur), num = proc.numberInSource(cur);
    for (int k = 1; k <= 10; k++) {
        int tens = (num / 10 % 10 + k) % 10, want = num / 100 * 100 + tens * 10 + num % 10;
        int best = -1, bestD = 100000;
        for (int i = 0; i < proc.programCount(); i++)
            if (proc.sourceOf(i) == src && proc.numberInSource(i) / 10 == want / 10) {
                int dd = std::abs(proc.numberInSource(i) - want);
                if (dd < bestD) {
                    bestD = dd;
                    best = i;
                }
            }
        if (best >= 0) {
            proc.setCurrentProgram(best);
            return;
        }
    }
}
void Panel::stepSource()
{
    /* the next source that has programs; none other: stay on this program (it used to jump back to 000) and say why */
    int src = proc.sourceOf(proc.getCurrentProgram());
    for (int k = 1; k <= 2; k++) {
        int s = (src + k) % 3, at = proc.firstOf(s);
        if (at >= 0) {
            proc.setCurrentProgram(at);
            return;
        }
    }
    say(src == 0 ? "NO USER PROGRAMS YET" : "NO OTHER SOURCE");
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("TREEGONE");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i).paddedLeft('0', 3) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    if (!proc.imported.empty()) {
        /* the Trigon's banks, each a submenu */
        juce::PopupMenu banks[11];
        for (int i = NFACTORY; i < NFACTORY + (int)proc.imported.size(); i++) {
            auto &im = proc.imported[(size_t)(i - NFACTORY)];
            int b = im.bank < 0 || im.bank > 9 ? 10 : im.bank;
            banks[b].addItem(i + 1, proc.trigonPlace(i) + "   " + juce::String(im.prog.name), true, i == proc.getCurrentProgram());
        }
        m.addSectionHeader("TRIGON-6 (your .syx)");
        for (int b = 0; b < 11; b++)
            if (banks[b].getNumItems() > 0)
                m.addSubMenu(b < 10 ? "Bank " + juce::String(b) : juce::String("Edit buffers"), banks[b]);
    }
    m.addSectionHeader("YOUR PROGRAMS");
    int u0 = NFACTORY + (int)proc.imported.size();
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - u0, [this, u0](juce::PopupMenu &t, int u) {
        int i = u0 + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + juce::String(proc.userPrograms[(size_t)u].name), true,
                  i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(WRITE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    proc.mpeSlide.addTo(m, 900200, proc.mpeOn.load());
    {   /* VCM: each voice its own small, fixed character, as on an instrument built from voice cards */
        juce::PopupMenu vm;
        const float vcur = proc.apvts.getRawParameterValue("vcm")->load();
        for (int k = 0; k <= 4; k++)
            vm.addItem(900100 + k, k == 0 ? juce::String("OFF") : juce::String(k * 25) + " %", true, std::abs(vcur - (float)(k * 25)) < 12.5f);
        m.addSubMenu("VCM (each voice its own character)", vm);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(280), [self](int r) {
        if (self && r >= 900100 && r <= 900104) {
            if (auto *vp = self->proc.apvts.getParameter("vcm")) vp->setValueNotifyingHost(vp->convertTo0to1((float)((r - 900100) * 25)));
        } else if (self && r == 900000) {
            self->proc.mpeOn = !self->proc.mpeOn.load();
        } else if (self && self->proc.mpeSlide.handle(r, 900200)) {
        } else if (self && r > 0) {
            self->proc.setCurrentProgram(r - 1);
            self->shownParam = -1;
            self->shownGlobal = nullptr;
        }
    });
}

void Panel::choiceMenu(int p, juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    const ParamDef &d = PARAMS[p];
    m.addSectionHeader(d.name);
    int cur = proc.value(p);
    for (int v = d.lo; v <= d.hi; v++) {
        char t[40];
        paramText(p, v, t, sizeof t);
        m.addItem(v - d.lo + 1, t, true, v == cur);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(160), [self, p, d](int r) {
        if (self && r > 0) {
            self->proc.setValue(p, d.lo + r - 1);
            self->touch(p);
        }
    });
}

void Panel::globalsMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    auto glob = [this](const char *id) { return proc.apvts.getParameter(id); };
    bool twelve = glob("voices")->getValue() > 0.5f;
    m.addSectionHeader("GLOBALS");
    m.addItem(1, "6 voices (classic)", true, !twelve);
    m.addItem(2, "12 voices (two, poly-chained)", true, twelve);
    m.addSeparator();
    bool high = glob("quality")->getValue() > 0.5f;
    m.addItem(3, "Quality HIGH (filters at 4x)", true, high);
    m.addItem(4, "Quality ECO (2x, less CPU)", true, !high);
    m.addItem(5, "Clock follows the host (HOST SYNC)", true, glob("host_sync")->getValue() > 0.5f);
    m.addSeparator();
    juce::PopupMenu uni, det, gm;
    for (int v = 0; v <= 6; v++)
        uni.addItem(100 + v, v < 6 ? juce::String(v + 1) + (v ? " voices" : " voice") : juce::String("Chord memory"), true, proc.value(P_UNI_VOICES) == v);
    uni.addSeparator();
    uni.addItem(150, "Keep the keys held as the chord", true, false);
    for (int v = 0; v <= 15; v++)
        det.addItem(200 + v, juce::String(v), true, proc.value(P_UNI_DETUNE) == v);
    for (int v = 0; v < NGLIDEMODE; v++) {
        char t[32];
        paramText(P_GLIDE_MODE, v, t, sizeof t);
        gm.addItem(300 + v, t, true, proc.value(P_GLIDE_MODE) == v);
    }
    m.addSubMenu("Unison voices", uni);
    m.addSubMenu("Unison detune", det);
    m.addSubMenu("Glide mode", gm);
    m.addSeparator();
    m.addItem(11, "Remove the loaded Trigon programs", !proc.imported.empty());
    m.addItem(14, "Hardware link: your Trigon-6 ...");
    m.addItem(12, "Show the TREEGONE folder");
    m.addSeparator();
    m.addItem(13, "Panic (all sound off)");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(240), [self, glob](int r) {
        if (!self || r <= 0)
            return;
        auto setG = [&](const char *id, float v) {
            auto *q = glob(id);
            swtd::gestureBegin(q);
            q->setValueNotifyingHost(v);
            swtd::gestureEnd(q);
            self->touchGlobal(q);
        };
        auto &pr = self->proc;
        if (r == 1 || r == 2)
            setG("voices", r == 2 ? 1.0f : 0.0f);
        else if (r == 3 || r == 4)
            setG("quality", r == 3 ? 1.0f : 0.0f);
        else if (r == 5)
            setG("host_sync", glob("host_sync")->getValue() > 0.5f ? 0.0f : 1.0f);
        else if (r == 14 && self->hwLink)
            pr.hw.showPanel(*self->hwLink);
        else if (r == 11) {
            pr.clearImported();
            self->say("Trigon programs removed");
        } else if (r == 12) {
            auto f = TreegoneProcessor::programFolder().getParentDirectory();
            f.createDirectory();
            f.startAsProcess();
        } else if (r == 13)
            pr.command(TreegoneProcessor::C_PANIC);
        else if (r >= 100 && r <= 106) {
            pr.setValue(P_UNI_VOICES, r - 100);
            self->touch(P_UNI_VOICES);
        } else if (r == 150) {
            pr.command(TreegoneProcessor::C_CHORD);
            self->say("Chord kept");
        } else if (r >= 200 && r < 216) {
            pr.setValue(P_UNI_DETUNE, r - 200);
            self->touch(P_UNI_DETUNE);
        } else if (r >= 300 && r < 300 + NGLIDEMODE) {
            pr.setValue(P_GLIDE_MODE, r - 300);
            self->touch(P_GLIDE_MODE);
        }
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("WRITE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);   /* Folder, Import... */
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, TreegoneProcessor::programFolder(), ".treegone", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1) {
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("Written");
                           }
                       }),
                       true);
}

/* ------------------------------------------------------------------------------- the build --- */
/* The panel's places, as a desktop module: the first band (AFTER TOUCH, LFO, POLYMOD, OSCILLATORS, FILTER, AMPLIFIER)
 * as the code gives it; under it CLOCK, EFFECTS, ARPEGGIATOR (given at x from 1702, moved down) and the
 * PROGRAMS (PG + x: given where they are); at the bottom the strip (given at y from 440). */
constexpr float PG = 5000.0f;
/* the Trigon-6's own arrangement (as released): the oscillators' band on top, the clock, effects, arpeggiator and
 * programs under it, the playing strip at the bottom */
constexpr bool USE_FIRST_LAYOUT = true;
/* the layout as first drawn (1760 x 800), then its places drawn closer together (the panel 1650 x 750, the controls
 * and the legends the size they were): less empty space, so a window of the same width shows everything larger */
static juce::Point<float> atWide(float x, float y);
constexpr float SQ_Y = 750.0f / 800.0f;
static juce::Point<float> squeeze(juce::Point<float> p)   /* (a place on the wide panel: on this one) */
{
    constexpr float WOOD = 24.0f, SX = (1650.0f - 2.0f * WOOD) / (1760.0f - 2.0f * WOOD);
    return {WOOD + (p.x - WOOD) * SX, p.y * SQ_Y};
}
/* TREEGONE's own arrangement: the blocks of the first layout moved to their places (the programs, the effects, the
 * clock and the arpeggiator on top; the oscillators, the filter and amplifier, LFO and poly mod, after touch in the
 * middle; LOW SPLIT, the playing controls and the output at the bottom) */
static juce::Point<float> arrange(juce::Point<float> p)
{
    if (USE_FIRST_LAYOUT) return p;
    float dx = 0.0f, dy = 0.0f;
    if (p.y < 440.0f) {
        dy = 248.0f;
        dx = p.x < 219.0f ? 1505.0f : p.x < 667.0f ? 875.0f : p.x < 1265.0f ? -633.0f : -636.0f;
    } else if (p.y < 668.0f) {
        dy = -406.0f;
        dx = p.x < 180.0f ? 1254.0f : p.x < 566.0f ? 724.0f : p.x < 862.0f ? 867.0f : -826.0f;
    } else {
        dy = 6.0f;
        dx = p.x < 565.0f ? 446.0f : p.x < 1003.0f ? 400.0f : p.x < 1440.0f ? -966.0f : 0.0f;
    }
    return {p.x + dx, p.y + dy};
}
/* the last touch, a designer's: each section's contents set in the middle of its frame (the frames themselves set
 * on an even grid: the same gaps between them, the rows' edges in line). Areas: the frames as arrange() leaves them
 * (with their title bars); the shift of what is in each */
struct Polish
{
    float x0, y0, x1, y1, dx, dy;
    const char *title;
    float fx0, fy0, fx1, fy1;   /* (the frame's own place, on the grid) */
};
static const Polish POLISH[] = {
    {41, 16, 843, 238, 7, -2, "PROGRAMS", 41, 28, 843, 230},
    {854, 16, 1203, 238, 3, 2, "EFFECTS", 854, 28, 1203, 230},
    {1214, 16, 1338, 238, 1, -8, "CLOCK", 1214, 28, 1338, 230},
    {1349, 16, 1613, 238, 1, 27, "ARPEGGIATOR", 1349, 28, 1613, 230},
    {41, 245, 586, 634, -2, 3, "OSCILLATORS", 41, 252, 586, 624},
    {598, 245, 1021, 467, -5, -3, "FILTER", 598, 252, 1021, 470},
    {598, 468, 1021, 634, -5, 2, "AMPLIFIER", 598, 484, 1021, 624},
    {1032, 245, 1438, 429, -6, -12, "LFO", 1032, 252, 1438, 420},
    {1032, 430, 1438, 634, -3, -1, "POLYMOD", 1032, 434, 1438, 624},
    {1449, 250, 1613, 356, 4, -12, "VOLUME", 1449, 252, 1613, 360},
    {1449, 366, 1613, 634, 4, -3, "AFTER TOUCH", 1449, 374, 1613, 624},
    {41, 629, 438, 746, 4, -5, "LOW SPLIT", 41, 646, 446, 742},
    {458, 629, 898, 746, 4, -5, "PLAY", 457, 646, 898, 742},
    {900, 629, 1312, 746, -15, -5, "OUTPUT", 909, 646, 1312, 742},
    {1318, 629, 1650, 750, -17, 6, "", 0, 0, 0, 0},   /* (the name: under the right-hand column, level with the bottom row) */
};
static juce::Point<float> polish(juce::Point<float> p)
{
    if (USE_FIRST_LAYOUT) return p;
    for (auto &q : POLISH)
        if (p.x >= q.x0 && p.x <= q.x1 && p.y >= q.y0 && p.y <= q.y1)
            return {p.x + q.dx, p.y + q.dy};
    return p;
}
/* a frame on the grid (its contents are moved by polish()) */
static juce::Rectangle<float> gridFrame(const juce::String &title, juce::Rectangle<float> r)
{
    if (USE_FIRST_LAYOUT) return r;
    for (auto &q : POLISH)
        if (title == q.title)
            return {q.fx0, q.fy0, q.fx1 - q.fx0, q.fy1 - q.fy0};
    return r;
}
/* the bottom row (PLAY, OUTPUT, LOW SPLIT, the name) spread out over the whole width, everything with room: each
 * control's place (as the strip had it) moved to its new one, what lies between in proportion */
static juce::Point<float> airy(juce::Point<float> p)
{
    if (!USE_FIRST_LAYOUT || p.y < 625.0f)
        return p;
    static const float A[][2] = {
        {0, 0}, {41, 41}, {64, 75}, {117, 131}, {170, 187}, {231, 244}, {306, 300}, {376, 356}, {441, 412}, {481, 446},     /* PLAY */
        {494, 458}, {516, 506}, {589, 578}, {662, 650}, {735, 722}, {794, 794}, {842, 866}, {859, 913},                    /* OUTPUT */
        {872, 925}, {900, 954}, {947, 1006}, {1005, 1074}, {1064, 1142}, {1123, 1204}, {1182, 1266}, {1239, 1324}, {1269, 1362}, /* LOW SPLIT */
        {1480, 1494}, {1650, 1650}};                                                                                          /* the name */
    const int n = (int)(sizeof A / sizeof A[0]);
    for (int i = 1; i < n; i++)
        if (p.x <= A[i][0]) {
            float t = (p.x - A[i - 1][0]) / (A[i][0] - A[i - 1][0]);
            return {A[i - 1][1] + t * (A[i][1] - A[i - 1][1]), p.y};
        }
    return p;
}
static juce::Point<float> atFrame(float x, float y) { return airy(squeeze(arrange(atWide(x, y)))); }
static juce::Point<float> at(float x, float y) { return polish(atFrame(x, y)); }
static juce::Point<float> atWide(float x, float y)
{
    if (x >= PG)   /* (LOW SPLIT, at the bottom: moved left, the bottom row's three frames evenly spaced) */
        return {X0 + x - PG - (y >= 670.0f ? 78.0f : 0.0f), y};
    if (y < 440.0f) {
        if (x < 1702.0f)
            return {X0 + x, y};
        return y < 258.0f ? juce::Point<float>(X0 + x - 1696.0f, y + 410.0f) : juce::Point<float>(X0 + x - 1165.0f, y + 175.0f);
    }
    if (x < 500.0f)
        return {X0 + x, y + 182.0f};
    if (x >= 1960.0f)
        return {X0 + x - 465.0f, y + 182.0f};
    return {X0 + x - 965.0f - (x >= 1540.0f ? 84.0f : 0.0f), y + 182.0f};   /* (OUTPUT: next to PLAY) */
}
static juce::Rectangle<float> atR(float x, float y, float w, float h) { return {at(x, y).x, at(x, y).y, w, h}; }
static juce::Rectangle<float> C0(float x, float y, float w, float h) { return juce::Rectangle<float>(w, h).withCentre(at(x, y)); }
/* a place in the bottom strip's left part, past its x 500 too (LIGHT and GRAPHICS HQ, right of UNISON) */
static juce::Point<float> atStrip(float x, float y) { return squeeze({X0 + x, y + 182.0f}); }

void Panel::build()
{
    using juce::Rectangle;
    auto P = [this](int p) { return [this, p]() -> juce::RangedAudioParameter * { return proc.param(p); }; };
    auto touchP = [this](int p) { return [this, p](juce::RangedAudioParameter *) { touch(p); }; };
    auto place = [](juce::Component *c, float x, float y, float w, float h) {
        c->setBounds(Rectangle<float>(w, h).withCentre(at(x, y)).toNearestInt());
    };
    auto knob = [&](float x, float y, int p, float size = KD) {
        auto *k = add<Knob>(P(p), touchP(p));
        place(k, x, y, size, size);
        return k;
    };
    auto button = [&](float x, float y, std::function<void()> press, std::function<bool()> on) {
        auto *b = add<Btn>(std::move(press), std::move(on));
        place(b, x, y, BW + 2.0f * BM, BH + 2.0f * BM);
        return b;
    };
    auto toggle = [this](int p) {
        return [this, p] {
            proc.setValue(p, proc.value(p) ? 0 : 1);
            touch(p);
        };
    };
    auto isOn = [this](int p) { return [this, p] { return proc.value(p) != 0; }; };
    auto pbutton = [&](float x, float y, int p) {
        auto *b = button(x, y, toggle(p), isOn(p));
        b->param = P(p);
        return b;
    };
    /* a choice's LEDs (a column at x, from y, step apart), each a click away */
    auto choiceLeds = [&](float x, float y0, float step, int p, int n, bool horizontal = false) {
        auto *l = add<Leds>(n, [this, p](int i) { return proc.value(p) == PARAMS[p].lo + i ? 1.0f : 0.0f; },
                            [this, p](int i) {
                                proc.setValue(p, PARAMS[p].lo + i);
                                touch(p);
                            },
                            horizontal);
        l->param = P(p);
        if (horizontal)
            l->setBounds(atR(x, y0 - 7.0f, step * (float)n, 14.0f).toNearestInt());
        else
            l->setBounds(atR(x - 6.0f, y0 - step * 0.5f, 12.0f, step * (float)n).toNearestInt());
        return l;
    };
    auto glob = [this](const char *id) { return proc.apvts.getParameter(id); };

    /* TREEGONE's own: LIGHT (the lamp, the scene) and GRAPHICS (lit: HQ, finest; dark: SQ, lighter for slower
     * computers) */
    {
        /* SKIN, LIGHT and GRAPHICS HQ: the PROGRAMS row, right of PHONE (LIGHT and HQ only on the panels of 1.5) */
        auto *sk = add<Btn>([this] { skinMenu(); }, [] { return false; });
        sk->setBounds(juce::Rectangle<float>(BW + 2.0f * BM, BH + 2.0f * BM).withCentre(at(PG + 1531, 612)).toNearestInt());
        sk->label = "SKIN";
        auto *lb = add<Btn>([this] { openLight(); }, [] { return false; });
        lb->setBounds(juce::Rectangle<float>(BW + 2.0f * BM, BH + 2.0f * BM).withCentre(at(PG + 1595, 612)).toNearestInt());
        lightButton = lb;
        lb->label = "LIGHT";
        auto *gb = add<Btn>([this] {
            bool hq = !rvart::isHQ();
            rvart::setHQ(hq);
            winsize::remember("TREEGONE", {{"hq", hq ? 1.0 : 0.0}});
            rvart::releaseRendered();
            redrawPanel();
        }, [] { return rvart::isHQ(); });
        gb->setBounds(juce::Rectangle<float>(BW + 2.0f * BM, BH + 2.0f * BM).withCentre(at(PG + 1659, 612)).toNearestInt());
        gb->label = "HQ";
        hqButton = gb;
        if (col::theme == 4) {   /* (the skin draws its knobs and buttons itself: no lamp scenes, no rendering quality to choose) */
            lb->setVisible(false);
            gb->setVisible(false);
        }
    }
    /* VOLUME, AFTERTOUCH */
    {
        auto *k = add<Knob>([glob] { return glob("volume"); }, [this](juce::RangedAudioParameter *q) { touchGlobal(q); });
        place(k, 95, 95, KD, KD);
        knob(95, 214, P_AT_AMT);
        const float xs[3] = {45, 95, 145};
        const int dst[8] = {P_AT_F1, P_AT_F2, P_AT_F3, P_AT_FILT, P_AT_AMP, P_AT_LFO, P_AT_FXA, P_AT_FXB};
        for (int i = 0; i < 8; i++)
            pbutton(i < 6 ? xs[i % 3] : (i == 6 ? 63.0f : 127.0f), 282.0f + 48.0f * (float)(i / 3), dst[i]);
    }
    /* LFO */
    {
        knob(270, 95, P_LFO_FREQ);
        pbutton(338, 82, P_LFO_SYNC);
        knob(410, 95, P_LFO_SHAPE);
        choiceLeds(460, 66, 14, P_LFO_SHAPE, NLFOSHAPE);
        knob(575, 95, P_LFO_AMT);
        const int dst[8] = {P_LFO_F1, P_LFO_F2, P_LFO_F3, P_LFO_PW1, P_LFO_PW2, P_LFO_PW3, P_LFO_FILT, P_LFO_AMP};
        for (int i = 0; i < 8; i++)
            pbutton(262.0f + 47.0f * (float)i, 170, dst[i]);
    }
    /* POLYMOD */
    {
        knob(282, 300, P_PM_OSC3);
        knob(372, 300, P_PM_FENV);
        const int top[4] = {P_PM_F1, P_PM_F2, P_PM_F3, P_PM_FILT}, bot[3] = {P_PM_PW1, P_PM_PW2, P_PM_FDBK};
        for (int i = 0; i < 4; i++)
            pbutton(445.0f + 50.0f * (float)i, 282, top[i]);
        for (int i = 0; i < 3; i++)
            pbutton(445.0f + 50.0f * (float)i, 350, bot[i]);
    }
    /* OSCILLATORS: three rows */
    {
        const float ry[3] = {100, 215, 330};
        const int octP[3] = {P_O1_OCT, P_O2_OCT, P_O3_OCT};
        const int tri[3] = {P_O1_TRI, P_O2_TRI, P_O3_TRI}, saw[3] = {P_O1_SAW, P_O2_SAW, P_O3_SAW}, pul[3] = {P_O1_PULSE, P_O2_PULSE, P_O3_PULSE};
        const int pw[3] = {P_O1_PW, P_O2_PW, P_O3_PW}, lvl[3] = {P_O1_LEVEL, P_O2_LEVEL, P_O3_LEVEL};
        for (int o = 0; o < 3; o++) {
            float y = ry[o];
            knob(715, y + 6, octP[o], KS);
            choiceLeds(o == 2 ? 683 : 690, y - 30, 12.5f, octP[o], o == 2 ? 6 : 5, true);
            if (o == 0)
                pbutton(800, y, P_SYNC);
            else
                knob(800, y + 4, o == 1 ? P_O2_PITCH : P_O3_PITCH);
            pbutton(872, y, tri[o]);
            if (o < 2)
                pbutton(917, y, saw[o]);
            else {
                /* osc 3's sawtooth button: off, sawtooth, reverse sawtooth (its two LEDs) */
                button(917, y, [this] {
                    proc.setValue(P_O3_SAW, (proc.value(P_O3_SAW) + 1) % 3);
                    touch(P_O3_SAW);
                }, [this] { return proc.value(P_O3_SAW) != 0; })->param = P(P_O3_SAW);
                auto *sl = add<Leds>(2, [this](int i) { return proc.value(P_O3_SAW) == i + 1 ? 1.0f : 0.0f; }, [this](int i) {
                    proc.setValue(P_O3_SAW, proc.value(P_O3_SAW) == i + 1 ? 0 : i + 1);
                    touch(P_O3_SAW);
                }, true);
                sl->param = P(P_O3_SAW);
                sl->setBounds(atR(903, y - 31, 28, 12).toNearestInt());
            }
            pbutton(962, y, pul[o]);
            knob(1035, y + 4, pw[o]);
            knob(1110, y + 4, lvl[o]);
        }
        knob(1180, ry[0] + 4, P_FDBK_DRIVE);
        knob(1180, ry[1] + 4, P_NOISE);
        pbutton(1180, ry[2], P_O3_KEY);
    }
    /* FILTER, exactly as the Trigon-6's: CUTOFF, RESONANCE, ENV AMT, 2 POLE, KEYBOARD (its Half/Full lamps over it);
     * under them ATTACK, DECAY, SUSTAIN, RELEASE, VELOCITY - five even columns across the section, the amplifier's in
     * the same columns. TREEGONE's own TYPE and SVF MODE: in the title (a click: the next type; a right click: a menu) */
    {
        auto *ts = add<TitleSwitch>();
        ts->value = [this] { return proc.value(P_F_TYPE); };
        ts->name = [this] {
            static const char *sh[3] = {"OTA 4-POLE", "LADDER 4-POLE", "SVF 2-POLE"};
            int t = juce::jlimit(0, 2, proc.value(P_F_TYPE));
            juce::String n = sh[t];
            if (t == FT_SVF) {
                int m = proc.value(P_SVF_MODE);
                n << "  " << (m < 22 ? "LP" : m < 48 ? "LP/BP" : m < 80 ? "BP" : m < 106 ? "BP/HP" : "HP");
            }
            return n;
        };
        ts->next = [this] {
            proc.setValue(P_F_TYPE, (proc.value(P_F_TYPE) + 1) % NFILTERTYPE);
            touch(P_F_TYPE);
        };
        ts->menu = [this](juce::Rectangle<int> screen) {
            juce::PopupMenu m;
            m.addSectionHeader("FILTER TYPE");
            for (int t = 0; t < NFILTERTYPE; t++)
                m.addItem(1 + t, FILTERTYPE_NAME[t], true, proc.value(P_F_TYPE) == t);
            m.addSectionHeader("SVF MODE");
            const char *mn[5] = {"LP", "LP/BP", "BP", "BP/HP", "HP"};
            const int mv[5] = {0, 32, 64, 96, 127};
            int cur = proc.value(P_SVF_MODE);
            for (int i = 0; i < 5; i++)
                m.addItem(10 + i, mn[i], true, std::abs(cur - mv[i]) <= 16);
            juce::Component::SafePointer<Panel> self(this);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(170), [self, mv](int r) {
                if (!self || r <= 0) return;
                if (r < 10) {
                    self->proc.setValue(P_F_TYPE, r - 1);
                    self->touch(P_F_TYPE);
                } else {
                    self->proc.setValue(P_SVF_MODE, mv[r - 10]);
                    self->touch(P_SVF_MODE);
                }
            });
        };
        ts->setBounds(C0(1469, 39, 170, 32).toNearestInt());
        const float col[5] = {1288, 1378, 1469, 1559, 1650};
        knob(col[0], 100, P_CUTOFF);
        knob(col[1], 100, P_RESO);
        knob(col[2], 100, P_F_ENV_AMT);
        pbutton(col[3], 98, P_POLE2);
        button(col[4], 98, [this] {
            proc.setValue(P_F_KEY, (proc.value(P_F_KEY) + 1) % 3);
            touch(P_F_KEY);
        }, [this] { return proc.value(P_F_KEY) != 0; })->param = P(P_F_KEY);
        auto *kl = add<Leds>(2, [this](int i) { return proc.value(P_F_KEY) == i + 1 ? 1.0f : 0.0f; }, [this](int i) {
            proc.setValue(P_F_KEY, proc.value(P_F_KEY) == i + 1 ? 0 : i + 1);
            touch(P_F_KEY);
        }, true);
        kl->param = P(P_F_KEY);
        kl->setBounds(atR(col[4] - 26.0f, 58, 52, 12).toNearestInt());
        const int env[4] = {P_F_ATT, P_F_DEC, P_F_SUS, P_F_REL};
        for (int i = 0; i < 4; i++)
            knob(col[i], 190, env[i]);
        pbutton(col[4], 188, P_F_VEL);
        /* AMPLIFIER */
        const int aenv[4] = {P_A_ATT, P_A_DEC, P_A_SUS, P_A_REL};
        for (int i = 0; i < 4; i++)
            knob(col[i], 342, aenv[i]);
        pbutton(col[4], 340, P_A_VEL);
    }
    /* CLOCK: the tempo's display, DIVIDE, BPM, TAP */
    {
        auto *s = add<Seg>(3, [this] {
            if (showingValue() && shownParam == P_DIVIDE) {
                static const char *const D[NDIVIDE] = {"HAF", "QTR", "8.D", "8TH", "8 S", "8 T", "16", "16S", "16T", "32"};
                return juce::String(D[proc.value(P_DIVIDE)]);
            }
            return juce::String((int)std::lround(proc.bpmNow.load()));
        });
        place(s, 1772, 72, 76, 34);
        knob(1740, 150, P_DIVIDE, KS);
        knob(1806, 150, P_BPM, KS);
        button(1772, 214, [this] {
            double now = juce::Time::getMillisecondCounterHiRes();
            if (!taps.empty() && now - taps.back() > 2000.0)
                taps.clear();
            taps.push_back(now);
            if (taps.size() > 4)
                taps.erase(taps.begin());
            if (taps.size() >= 2) {
                double avg = (taps.back() - taps.front()) / (double)(taps.size() - 1);
                proc.setValue(P_BPM, (int)std::lround(60000.0 / avg));
                touch(P_BPM);
            }
        }, [this] { return proc.beatLed.load(); });
    }
    /* EFFECTS: ON/OFF, the two types' displays, A/B; TYPE, 1, 2, SYNC, DRY<>WET (of the one chosen) */
    {
        auto fx = [this](int a, int b) { return proc.fxEditB.load() ? b : a; };
        pbutton(1885, 70, P_FX_ON);
        for (int s = 0; s < 2; s++) {
            auto *d = add<Seg>(3, [this, s] {
                int p = s ? P_FXB_TYPE : P_FXA_TYPE;
                if (showingValue() && proc.fxEditB.load() == s && shownParam >= P_FXA_TYPE && shownParam <= P_FXB_DIV &&
                    shownParam != P_FXA_TYPE && shownParam != P_FXB_TYPE) {
                    char t[8];
                    paramShort(shownParam, proc.value(shownParam), t, sizeof t);
                    return juce::String(t);
                }
                return juce::String(FXTYPE_SHORT[proc.value(p)]);
            }, [this, s] { return proc.value(P_FX_ON) ? (proc.fxEditB.load() == s ? 1.0f : 0.55f) : 0.2f; });
            d->onClick = [this, s](const juce::MouseEvent &) { proc.fxEditB = s; };
            place(d, 1975.0f + 80.0f * (float)s, 70, 66, 30);
        }
        button(2192, 62, [this] { proc.fxEditB = proc.fxEditB.load() ? 0 : 1; }, [] { return false; });
        add<Leds>(2, [this](int i) { return proc.fxEditB.load() == i ? 1.0f : 0.0f; }, [this](int i) { proc.fxEditB = i; })
            ->setBounds(atR(2180, 74, 12, 28).toNearestInt());
        auto fxKnob = [&](float x, float y, std::function<int()> which) {
            auto *k = add<Knob>([this, which] { return proc.param(which()); }, [this, which](juce::RangedAudioParameter *) { touch(which()); });
            place(k, x, y, KS, KS);
        };
        fxKnob(2128, 82, [this, fx] { return fx(P_FXA_TYPE, P_FXB_TYPE); });
        /* PARAM 1: synced, a delay's time is a note of the clock */
        fxKnob(1905, 185, [this, fx] {
            int t = proc.value(fx(P_FXA_TYPE, P_FXB_TYPE));
            bool dly = t == FX_DDL || t == FX_BBD;
            return dly && proc.value(fx(P_FXA_SYNC, P_FXB_SYNC)) ? fx(P_FXA_DIV, P_FXB_DIV) : fx(P_FXA_P1, P_FXB_P1);
        });
        fxKnob(1990, 185, [fx] { return fx(P_FXA_P2, P_FXB_P2); });
        /* their names under them, as the chosen effect uses them (the panel prints only "EFFECT PARAMETERS") */
        for (int k = 0; k < 2; k++) {
            auto *lg = add<LiveLegend>([this, fx, k]() -> juce::String {
                switch ((int)proc.value(fx(P_FXA_TYPE, P_FXB_TYPE))) {
                case FX_DDL: case FX_BBD: return k ? "FEEDBACK" : "TIME";
                case FX_CHORUS: case FX_FLANGER1: case FX_FLANGER2:
                case FX_PHASER1: case FX_PHASER2: case FX_PHASER3: return k ? "DEPTH" : "RATE";
                case FX_RING: return k ? "TRACK" : "FREQ";
                case FX_ROOM: case FX_HALL: case FX_PLATE: case FX_SPRING: return k ? "TONE" : "DECAY";
                default: return k ? "2" : "1";
                }
            }, 10.0f * 1.3f);
            lg->setBounds(juce::Rectangle<float>(84.0f, 18.0f).withCentre(at(k ? 1990.0f : 1905.0f, 218.0f)).toNearestInt());
        }
        button(2075, 185.6f, [this, fx] {
            int p = fx(P_FXA_SYNC, P_FXB_SYNC);
            proc.setValue(p, proc.value(p) ? 0 : 1);
            touch(p);
        }, [this, fx] { return proc.value(fx(P_FXA_SYNC, P_FXB_SYNC)) != 0; })->param = [this, fx] { return proc.param(fx(P_FXA_SYNC, P_FXB_SYNC)); };
        fxKnob(2159, 185, [fx] { return fx(P_FXA_MIX, P_FXB_MIX); });
    }
    /* ARPEGGIATOR */
    {
        /* (room to breathe: ON/OFF and the two knobs in a row, the modes as a row of lights under them) */
        pbutton(1748, 330, P_ARP_ON);
        knob(1838, 325, P_ARP_OCT, KS);
        choiceLeds(1876, 311, 14, P_ARP_OCT, 3);
        knob(1945, 325, P_ARP_MODE, KS);
        choiceLeds(1719, 414, 52, P_ARP_MODE, NARPMODE, true);
    }

    /* the strip: TRANSPOSE, HOLD, GLIDE RATE, GLIDE, UNISON */
    {
        auto tr = [this, glob](int d) {
            return [this, glob, d] {
                auto *q = dynamic_cast<juce::AudioParameterInt *>(glob("transpose"));
                swtd::gestureBegin(q);
                *q = juce::jlimit(-2, 2, q->get() + d);
                swtd::gestureEnd(q);
                touchGlobal(q);
            };
        };
        button(36.4f, 560, tr(-1), [] { return false; })->param = [glob] { return glob("transpose"); };
        button(149.6f, 560, tr(1), [] { return false; })->param = [glob] { return glob("transpose"); };
        auto *tl = add<Leds>(5, [this, glob](int i) {
            auto *q = dynamic_cast<juce::AudioParameterInt *>(glob("transpose"));
            return q && q->get() == i - 2 ? 1.0f : 0.0f;
        }, [this, glob](int i) {
            auto *q = dynamic_cast<juce::AudioParameterInt *>(glob("transpose"));
            swtd::gestureBegin(q);
            *q = i - 2;
            swtd::gestureEnd(q);
            touchGlobal(q);
        }, true);
        tl->param = [glob] { return glob("transpose"); };
        tl->setBounds(atR(56.7f, 540.5f, 68, 14).toNearestInt());
        button(215, 560, [this] { proc.command(TreegoneProcessor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); });
        knob(295, 553, P_GLIDE_RATE, KS);
        pbutton(370, 560, P_GLIDE);
        button(440, 560, [this] {
            bool on = proc.value(P_UNISON) != 0;
            proc.setValue(P_UNISON, on ? 0 : 1);
            if (!on && proc.value(P_UNI_VOICES) >= 6)
                proc.command(TreegoneProcessor::C_CHORD);
            touch(P_UNISON);
        }, isOn(P_UNISON))->param = P(P_UNISON);
    }
    /* the programs (their own block): the name line, under it BANK, the display, TENS; the ten number buttons in two
     * rows, SOURCE with its three LEDs; WRITE, GLOBALS, MPE */
    {
        auto *nl = add<NameLine>(*this);
        nl->setBounds(atR(PG + 860, 462, 340, 50).toNearestInt());
        nl->onClick = [this, nl](const juce::MouseEvent &) { programMenu(nl->getScreenBounds()); };
        auto *bank = button(PG + 888, 612, [this] { stepBank(); }, [] { return false; });
        bank->setSize(36 + (int)(2.0f * BM), 30 + (int)(2.0f * BM));
        bank->setCentrePosition(at(PG + 888, 612).toInt());
        auto *s = add<Seg>(3, [this] {
            if (showingValue() && shownParam >= 0) {
                char t[8];
                paramShort(shownParam, proc.value(shownParam), t, sizeof t);
                return juce::String(t);
            }
            return juce::String(proc.numberInSource(proc.getCurrentProgram()) % 1000).paddedLeft('0', 3);
        });
        place(s, PG + 1030, 607, 112, 50);
        s->onClick = [this, s](const juce::MouseEvent &) { programMenu(s->getScreenBounds()); };
        s->onWheel = [this](int d) {
            int n = proc.programCount();
            proc.setCurrentProgram(((proc.getCurrentProgram() - d) % n + n) % n);
        };
        /* PREV / NEXT (TREEGONE's): the program before, after (all of them in a row, wrapping round) */
        auto step = [this](int d) {
            return [this, d] {
                int n = proc.programCount();
                proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
                shownParam = -1;
                shownGlobal = nullptr;
            };
        };
        button(PG + 990, 540, step(-1), [] { return false; });
        button(PG + 1070, 540, step(1), [] { return false; });
        auto *tens = button(PG + 1172, 612, [this] { stepTens(); }, [] { return false; });
        tens->setSize(36 + (int)(2.0f * BM), 30 + (int)(2.0f * BM));
        tens->setCentrePosition(at(PG + 1172, 612).toInt());
        for (int d = 0; d < 10; d++)
            button(PG + 1275.0f + 64.0f * (float)(d % 5), 478.0f + 56.0f * (float)(d / 5), [this, d] { selectDigit(d); },
                   [this, d] { return proc.numberInSource(proc.getCurrentProgram()) % 10 == d; });
        button(PG + 1275, 612, [this] { writeDialog(); }, [] { return false; });
        /* PHONE: the phone remote's QR code (lit while the remote is on) */
        button(PG + 1467, 612, [this] { proc.remote.showPanel(*this, juce::Rectangle<int>(44, 26).withCentre(at(PG + 1467, 612).toInt())); },
               [this] { return proc.remote.isEnabled(); });
        auto *gb = button(PG + 1339, 612, [] {}, [] { return false; });
        gb->setComponentID("globals");
        button(PG + 1403, 612, [this] { proc.mpeOn = !proc.mpeOn.load(); }, [this] { return proc.mpeOn.load(); });   /* MPE, lit while on */
        button(PG + 1612, 478, [this] { stepSource(); }, [] { return false; });
        add<Leds>(3, [this](int i) { return proc.sourceOf(proc.getCurrentProgram()) == i ? 1.0f : 0.0f; }, [this](int i) {
            int a = proc.firstOf(i);
            if (a >= 0)
                proc.setCurrentProgram(a);
        })->setBounds(atR(PG + 1592, 516, 12, 45).toNearestInt());
    }
    /* DISTORTION, VINTAGE, PAN SPREAD, PGM VOLUME, P WHL RANGE, KEY MODE */
    {
        knob(1568.9f, 553, P_DISTORTION, KS);
        knob(1646.9f, 553, P_VINTAGE, KS);
        knob(1724.9f, 553, P_PAN_SPREAD, KS);
        knob(1802.9f, 553, P_PGM_VOL, KS);
        auto *pw = button(1866.0f, 560, [] {}, [] { return false; });
        pw->setComponentID("pwhl");
        pw->param = P(P_PB_RANGE);
        auto *km = button(1917.3f, 560, [] {}, [] { return false; });
        km->setComponentID("keymode");
        km->param = P(P_KEY_MODE);
    }
    /* LOW SPLIT (TREEGONE's): ON/OFF, SET (the next key played is the split point), SPLIT POINT, OCTAVE, GLIDE,
     * VOLUME, +1 VOICE */
    {
        pbutton(PG + 1008, 742, P_SPLIT_ON);
        button(PG + 1058, 742, [this] {
            proc.splitLearn = !proc.splitLearn.load();
            if (proc.splitLearn.load())
                say("Play the key for the split point");
        }, [this] { return proc.splitLearn.load(); });
        knob(PG + 1120, 735, P_SPLIT_POINT, KS);
        knob(PG + 1183, 735, P_SPLIT_OCT, KS);
        knob(PG + 1246, 735, P_SPLIT_GLIDE, KS);
        knob(PG + 1309, 735, P_SPLIT_VOL, KS);
        pbutton(PG + 1370, 742, P_SPLIT_EXTRA);
    }
    /* the menu buttons: opened where they are */
    for (auto &c : parts) {
        auto id = c->getComponentID();
        if (id.isEmpty())
            continue;
        auto *b = dynamic_cast<Btn *>(c.get());
        juce::Component::SafePointer<juce::Component> sp(b);
        int pid = id == "pwhl" ? P_PB_RANGE : id == "keymode" ? P_KEY_MODE : -1;
        auto open = [this, sp, pid, id] {
            if (!sp)
                return;
            if (pid >= 0)
                choiceMenu(pid, sp->getScreenBounds());
            else
                globalsMenu(sp->getScreenBounds());
        };
        b->setPress(open);
    }
}

/* ---------------------------------------------------------------------------- the background --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float wood = col::theme == 0 ? 24.0f : 0.0f;   /* (graphite: the Trigon-6's maple cheeks; the other looks none) */
    auto face = Rectangle<float>(wood, 0.0f, (float)W - 2.0f * wood, (float)H);
    if (wood > 0.0f) {
        drawMaple(g, {0.0f, 0.0f, wood, (float)H}, 11);
        drawMaple(g, {(float)W - wood, 0.0f, wood, (float)H}, 29);
    }
    drawPanelFace(g, face, sc);
    auto R = [](float x0, float y0, float x1, float y1) { return juce::Rectangle<float>(atFrame(x0, y0), atFrame(x1, y1)); };
    auto C = [](float x, float y, float w, float h) { return Rectangle<float>(w, h).withCentre(at(x, y)); };
    /* the legends a third larger than they were drawn at first (readable on a laptop's screen; what is too wide for
     * its place is narrowed a little, never cut) */
    const float LG = 1.3f;
    auto legend = [&](float x, float y, const String &t, float size = 11.0f, float w = 130.0f) {
        drawLegend(g, t, C(x, y, w, (size * LG + 3.0f) * (w < 100.0f ? 2.0f : 1.0f) + 3.0f), size * LG);
    };
    auto small = [&](Rectangle<float> r, const String &t, Justification j = Justification::centredLeft, float size = 9.5f) {
        g.setColour(col::legend);
        const float SM = LG * 1.12f;     /* (the small print a little larger than the legends: readable on a 1080p screen) */
        g.setFont(font(Face::title, size * SM));
        auto rr = r.withSizeKeepingCentre(r.getWidth(), juce::jmax(r.getHeight(), size * SM + 4.0f));
        if (j == Justification::centred)   /* (as wide as its text) */
            rr = rr.withSizeKeepingCentre(juce::jmax(rr.getWidth(), GlyphArrangement::getStringWidth(g.getCurrentFont(), t) + 4.0f), rr.getHeight());
        g.drawFittedText(t, rr.toNearestInt(), j, 1, 0.7f);
    };
    /* the frames */
    struct S {
        float x0, y0, x1, y1;
        const char *t;
    };
    const S secs[] = {{12, 160, 182, 428, "AFTER TOUCH"},  {196, 30, 630, 210, "LFO"},       {196, 225, 630, 428, "POLYMOD"},
                      {645, 30, 1228, 428, "OSCILLATORS"}, {1243, 30, 1695, 250, "FILTER"},  {1243, 265, 1695, 428, "AMPLIFIER"},
                      {1708, 30, 1840, 250, "CLOCK"},      {1853, 30, 2226, 250, "EFFECTS"}, {1708, 265, 1990, 428, "ARPEGGIATOR"}};
    for (auto &s : secs) {
        auto r = R(s.x0, s.y0, s.x1, s.y1);
        if (String(s.t) == "ARPEGGIATOR")   /* (as tall as its row: the programs' frame) */
            r = r.withBottom(at(PG + 838, 660).y);
        drawSection(g, gridFrame(s.t, r), s.t);
    }
    drawSection(g, gridFrame("VOLUME", R(12, 36, 182, 132)), "VOLUME");
    drawSection(g, gridFrame("PLAY", R(12, 500, 482, 608)), "PLAY");
    drawSection(g, gridFrame("OUTPUT", R(1545, 500, 1935, 608)), "OUTPUT");
    legend(95, 251, "AMOUNT");
    {
        const char *at[8] = {"FREQ 1", "FREQ 2", "FREQ 3", "FILTER", "AMP", "LFO", "FX MIX A", "FX MIX B"};
        const float xs[3] = {45, 95, 145};
        for (int i = 0; i < 8; i++)
            small(C(i < 6 ? xs[i % 3] : (i == 6 ? 63.0f : 127.0f), 299.0f + 48.0f * (float)(i / 3), 60, 12), at[i], Justification::centred, 9.0f);
    }
    /* LFO */
    legend(270, 135, "FREQUENCY");
    legend(338, 100, "LFO SYNC", 9.5f);
    legend(410, 135, "SHAPE");
    for (int i = 0; i < NLFOSHAPE; i++)
        small(C(508, 66.0f + 14.0f * (float)i, 70, 13), LFOSHAPE_NAME[i]);
    legend(575, 135, "AMOUNT");
    {
        const char *d[8] = {"FREQ 1", "FREQ 2", "FREQ 3", "PW 1", "PW 2", "PW 3", "FILTER", "AMP"};
        for (int i = 0; i < 8; i++)
            small(C(262.0f + 47.0f * (float)i, 189, 50, 12), d[i], Justification::centred, 9.0f);
    }
    /* POLYMOD */
    legend(282, 340, "OSC 3 AMOUNT", 9.5f);
    legend(372, 340, "FILTER ENV", 9.5f);
    {
        const char *top[4] = {"FREQ 1", "FREQ 2", "FREQ 3", "FILTER"}, *bot[3] = {"PW 1", "PW 2", "FDBK"};
        for (int i = 0; i < 4; i++)
            small(C(445.0f + 50.0f * (float)i, 300, 50, 12), top[i], Justification::centred, 9.0f);
        for (int i = 0; i < 3; i++)
            small(C(445.0f + 50.0f * (float)i, 368, 50, 12), bot[i], Justification::centred, 9.0f);
    }
    /* OSCILLATORS */
    {
        const float ry[3] = {100, 215, 330};
        for (int o = 0; o < 3; o++) {
            float y = ry[o];
            g.setColour(col::legend);
            g.setFont(font(Face::title, 22.0f));
            g.drawText(String(o + 1), C(668, y, 20, 26), Justification::centred, false);
            legend(715, y + 42, "OCTAVE", 9.5f);
            const char *oct5[5] = {"-2", "-1", "0", "+1", "+2"}, *oct6[6] = {"LO", "-2", "-1", "0", "+1", "+2"};
            for (int i = 0; i < (o == 2 ? 6 : 5); i++)
                small(atR((o == 2 ? 683.0f : 690.0f) + 12.5f * (float)i - 2.0f, y - 50.0f, 17.0f, 11.0f),
                      o == 2 ? oct6[i] : oct5[i], Justification::centred, 8.0f);
            legend(800, y + (o ? 40.0f : 22.0f), o ? "PITCH" : "SYNC OSC 2", 9.5f);
            /* the wave symbols over their buttons */
            g.setColour(col::legend);
            auto sym = [&](float x, int k) {
                float cx = at(x, y).x, cy = at(x, y).y - 22.0f * SQ_Y, w = 9.0f, h = 6.0f;
                Path p;
                if (k == 0) {
                    p.startNewSubPath(cx - w, cy + h);
                    p.lineTo(cx, cy - h);
                    p.lineTo(cx + w, cy + h);
                } else if (k == 1) {
                    p.startNewSubPath(cx - w, cy + h);
                    p.lineTo(cx + w, cy - h);
                    p.lineTo(cx + w, cy + h);
                } else if (k == 2) {
                    p.startNewSubPath(cx - w, cy + h);
                    p.lineTo(cx - w, cy - h);
                    p.lineTo(cx + w, cy + h);
                } else {
                    p.startNewSubPath(cx - w, cy + h);
                    p.lineTo(cx - w, cy - h);
                    p.lineTo(cx, cy - h);
                    p.lineTo(cx, cy + h);
                    p.lineTo(cx + w, cy + h);
                }
                g.strokePath(p, PathStrokeType(1.6f));
            };
            sym(872, 0);
            if (o < 2)
                sym(917, 1);
            else {
                /* osc 3: sawtooth and reverse sawtooth, an LED each */
                Path p;
                float cx = at(909.0f, y).x, cy = at(909.0f, y).y - 40.0f * SQ_Y;
                p.startNewSubPath(cx - 5, cy + 4);
                p.lineTo(cx + 5, cy - 4);
                p.lineTo(cx + 5, cy + 4);
                p.startNewSubPath(cx + 11, cy + 4);
                p.lineTo(cx + 11, cy - 4);
                p.lineTo(cx + 21, cy + 4);
                g.strokePath(p, PathStrokeType(1.4f));
            }
            sym(962, 3);
            legend(1035, y + 42, "PULSE WIDTH", 9.5f);
            legend(1110, y + 42, "VOLUME", 9.5f);
        }
        legend(1180, ry[0] + 42, "FDBK<>DRIVE", 9.5f);
        legend(1180, ry[1] + 42, "NOISE", 9.5f);
        legend(1180, ry[2] + 18, "KEYBOARD", 9.5f);
    }
    /* FILTER */
    {
        const float col[5] = {1288, 1378, 1469, 1559, 1650};
        legend(col[0], 143, "CUTOFF", 10.0f);
        legend(col[1], 143, "RESONANCE", 10.0f);
        legend(col[2], 143, "ENV AMT", 10.0f);
        small(C(col[2], 63, 20, 10), "0", Justification::centred, 8.5f);
        legend(col[3], 122, "2 POLE", 10.0f);
        small(atR(col[4] - 26.0f, 70.0f, 26.0f, 10.0f), "Half", Justification::centred, 7.5f);
        small(atR(col[4], 70.0f, 26.0f, 10.0f), "Full", Justification::centred, 7.5f);
        legend(col[4], 122, "KEYBOARD", 10.0f);
        const char *e[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
        for (int i = 0; i < 4; i++) {
            legend(col[i], 232, e[i], 10.0f);
            legend(col[i], 385, e[i], 10.0f);
        }
        legend(col[4], 212, "VELOCITY", 10.0f);
        legend(col[4], 364, "VELOCITY", 10.0f);
    }
    /* CLOCK, EFFECTS, ARPEGGIATOR */
    legend(1740, 185, "DIVIDE", 9.5f);
    legend(1806, 185, "BPM", 9.5f);
    legend(1772, 232, "TAP", 9.5f);
    legend(1885, 88, "ON/OFF", 9.0f);
    small(C(1975, 95, 66, 11), "A", Justification::centred, 9.0f);
    small(C(2055, 95, 66, 11), "B", Justification::centred, 9.0f);
    small(atR(2194.0f, 74.0f, 12.0f, 14.0f), "A", Justification::centredLeft, 8.5f);
    small(atR(2194.0f, 88.0f, 12.0f, 14.0f), "B", Justification::centredLeft, 8.5f);
    legend(2192, 46, "A / B", 9.0f);
    legend(2128, 116, "TYPE", 9.5f);
    small(C(1948, 150, 140, 11), "EFFECT PARAMETERS", Justification::centred, 8.5f);
    legend(2075, 203.6f, "SYNC", 9.0f);
    legend(2159, 218, "DRY <> WET", 9.0f);
    legend(1748, 348, "ON/OFF", 9.0f);
    legend(1838, 360, "OCTAVES", 9.0f);
    for (int i = 0; i < 3; i++)
        small(atR(1884.0f, 304.0f + 14.0f * (float)i, 14.0f, 13.0f), String(i + 1), Justification::centredLeft, 9.0f);
    legend(1945, 360, "MODE", 9.0f);
    for (int i = 0; i < NARPMODE; i++)
        small(C(1745.0f + 52.0f * (float)i, 431.0f, 52.0f, 13.0f), ARPMODE_NAME[i], Justification::centred, 8.5f);
    /* the strip */
    g.setColour(col::frame.withAlpha(0.9f));
    /* (no line over the strip: the bottom row has its own frames) */
    legend(93.0f, 578, "TRANSPOSE", 8.5f);
    legend(36.4f, 578, "DOWN", 8.5f);
    legend(149.6f, 578, "UP", 8.5f);
    {
        const char *tn[5] = {"-2", "-1", "0", "+1", "+2"};
        for (int i = 0; i < 5; i++)
            small(atR(55.9f + 14.53f * (float)i, 525.6f, 15.0f, 11.0f), tn[i], Justification::centred, 8.0f);
    }
    legend(215, 578, "HOLD", 9.0f);
    legend(295, 590, "GLIDE RATE", 9.0f);
    legend(370, 578, "GLIDE", 9.0f);
    legend(440, 578, "UNISON", 9.0f);
    /* LOW SPLIT */
    drawSection(g, gridFrame("LOW SPLIT", R(PG + 978, 682, PG + 1402, 790)), "LOW SPLIT");
    legend(PG + 1008, 760, "ON/OFF", 9.0f);
    legend(PG + 1058, 760, "SET", 9.0f);
    legend(PG + 1120, 772, "SPLIT POINT", 9.0f);
    legend(PG + 1183, 772, "OCTAVE", 9.0f);
    legend(PG + 1246, 772, "GLIDE", 9.0f);
    legend(PG + 1309, 772, "VOLUME", 9.0f);
    legend(PG + 1370, 760, "+1 VOICE", 9.0f);
    /* the program block */
    drawSection(g, gridFrame("PROGRAMS", R(PG + 838, 440, PG + 1695, 660)), "PROGRAMS");
    legend(PG + 888, 590, "BANK", 9.0f);
    legend(PG + 888, 632, "SELECT", 9.0f);
    legend(PG + 1030, 643, "BANK  PROGRAM", 9.0f);
    legend(PG + 944, 540, "PREV", 9.0f);
    legend(PG + 1116, 540, "NEXT", 9.0f);
    legend(PG + 1172, 590, "TENS", 9.0f);
    legend(PG + 1172, 632, "SELECT", 9.0f);
    for (int d = 0; d < 10; d++)
        legend(PG + 1275.0f + 64.0f * (float)(d % 5), 500.0f + 56.0f * (float)(d / 5), String(d), 11.0f);
    legend(PG + 1275, 630, "WRITE", 9.0f);
    legend(PG + 1339, 630, "GLOBALS", 9.0f);
    legend(PG + 1403, 630, "MPE", 9.0f);
    legend(PG + 1467, 630, "PHONE", 9.0f);
    legend(PG + 1612, 496, "SOURCE", 9.0f);
    {
        const char *sn[3] = {"TREEGONE", "TRIGON .SYX", "USER"};
        for (int i = 0; i < 3; i++)
            small(atR(PG + 1602.0f, 516.0f + 15.0f * (float)i, 85.0f, 15.0f), sn[i], Justification::centredLeft, 8.5f);
    }
    legend(1568.9f, 590, "DISTORTION", 9.0f);
    legend(1646.9f, 590, "VINTAGE", 9.0f);
    legend(1724.9f, 590, "PAN SPREAD", 9.0f);
    legend(1802.9f, 590, "PGM VOLUME", 9.0f);
    legend(1866.0f, 583, "P WHL\nRANGE", 8.5f, 54.0f);
    legend(1917.3f, 583, "KEY\nMODE", 8.5f, 54.0f);
    /* SKIN (always), LIGHT and HQ (the panels of 1.5): the PROGRAMS row, right of PHONE */
    legend(PG + 1531, 630, "SKIN", 9.0f);
    if (col::theme != 4) {
        legend(PG + 1595, 630, "LIGHT", 9.0f);
        legend(PG + 1659, 630, "HQ", 9.0f);
    }
    /* the name: TREEGONE's own lettering, wide-set, an amber rule under it; the tag beside it */
    {
        const float cx = at(2015.0f, 500.0f).x;
        auto f = font(Face::title, 40.0f).withExtraKerningFactor(0.22f);
        GlyphArrangement ga;
        ga.addLineOfText(f, "TREEGONE", 0.0f, 0.0f);
        Path p;
        ga.createPath(p);
        auto b = p.getBounds();
        p.applyTransform(AffineTransform::translation(at(2015.0f, 500.0f).x - b.getWidth() * 0.5f - b.getX(), squeeze({0.0f, 690.0f}).y - b.getY()));
        if (col::theme == 4) {   /* (the spectrum's colours: red at the top, yellow, green at the foot; a black outline) */
            auto pb = p.getBounds();
            /* (flame: pale yellow at the top, orange, a red foot - bevelled - a lit edge up left, a shadow down right, a glint across its upper half) */
            g.setColour(Colours::black);
            g.fillPath(p, AffineTransform::translation(2.0f, 2.0f));
            g.setColour(Colour(0xfffff2b0));
            g.fillPath(p, AffineTransform::translation(-1.0f, -1.0f));
            ColourGradient rb(Colour(0xfffff176), 0.0f, pb.getY(), Colour(0xffd8200c), 0.0f, pb.getBottom(), false);
            rb.addColour(0.35, Colour(0xffffc81e));
            rb.addColour(0.70, Colour(0xffff7a12));
            g.setGradientFill(rb);
            g.fillPath(p);
            {
                Graphics::ScopedSaveState ss(g);
                g.reduceClipRegion(p);
                g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.35f), pb.getX(), pb.getY(), Colours::white.withAlpha(0.0f), pb.getX(), pb.getCentreY(), false));
                g.fillRect(pb.withHeight(pb.getHeight() * 0.48f));
            }
        } else if (col::theme == 3) {   /* (chrome, slanted, as on an 80s cockpit) */
            auto pb = p.getBounds();
            p.applyTransform(AffineTransform::shear(-0.25f, 0.0f).translated(0.25f * pb.getCentreY(), 0.0f));
            pb = p.getBounds();
            ColourGradient chrome(Colour(0xfff4f8ff), 0.0f, pb.getY(), Colour(0xff6f7fb0), 0.0f, pb.getBottom(), false);
            chrome.addColour(0.48, Colour(0xffc9d4f0));
            chrome.addColour(0.52, Colour(0xff2a3266));
            g.setColour(Colour(0xffe5163a));
            g.fillPath(p, AffineTransform::translation(2.5f, 2.5f));
            g.setGradientFill(chrome);
            g.fillPath(p);
        } else if (col::theme == 0) {
            /* a sticker: a dark grey vinyl label with the name and the line under it printed in white, stuck on a
             * hair askew; its cut edge catching the lamp, its thin shadow on the coat, a soft sheen across its satin
             * face, one corner lifting a little, dust caught along its edges */
            auto pb = p.getBounds();
            auto st = Rectangle<float>(pb.getX() - 16.0f, pb.getY() - 11.0f, pb.getWidth() + 32.0f, squeeze({0.0f, 737.0f}).y + 15.0f - (pb.getY() - 11.0f));
            Graphics::ScopedSaveState ss(g);
            g.addTransform(AffineTransform::rotation(-0.009f, st.getCentreX(), st.getCentreY()));
            const float rad = 3.0f;
            Path body;
            body.addRoundedRectangle(st, rad);
            for (int i = 3; i >= 1; i--) {   /* (its thin shadow: a vinyl sheet is thin) */
                g.setColour(Colours::black.withAlpha(0.16f * (float)(4 - i) / 3.0f));
                g.fillRoundedRectangle(st.translated(0.35f * (float)i, 0.45f * (float)i), rad);
            }
            ColourGradient vg(Colour(0xff2a2b2f), st.getX(), st.getY(), Colour(0xff1c1d20), st.getRight(), st.getBottom(), false);
            g.setGradientFill(vg);
            g.fillPath(body);
            {
                Graphics::ScopedSaveState s2(g);
                g.reduceClipRegion(body);
                Random rnd(808);   /* (the vinyl's fine satin grain) */
                for (int i = 0; i < (int)(st.getWidth() * st.getHeight() * 0.25f); i++) {
                    g.setColour(rnd.nextBool() ? Colours::white.withAlpha(0.025f) : Colours::black.withAlpha(0.05f));
                    g.fillRect(st.getX() + rnd.nextFloat() * st.getWidth(), st.getY() + rnd.nextFloat() * st.getHeight(), 0.7f, 0.7f);
                }
                /* the lamp's soft sheen across the satin face, from the upper left */
                auto c = Point<float>(st.getX() + st.getWidth() * 0.25f, st.getY());
                g.addTransform(AffineTransform::scale(1.0f, 0.35f, c.x, c.y));
                g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), c.x, c.y, Colours::transparentWhite, c.x + st.getWidth() * 0.6f, c.y, true));
                g.fillEllipse(Rectangle<float>(st.getWidth() * 1.2f, st.getWidth() * 1.2f).withCentre(c));
            }
            /* the cut edge: lit along the top and the left, dark along the bottom and the right */
            g.setColour(Colours::white.withAlpha(0.20f));
            g.drawLine(st.getX() + rad, st.getY() + 0.5f, st.getRight() - rad, st.getY() + 0.5f, 0.8f);
            g.drawLine(st.getX() + 0.5f, st.getY() + rad, st.getX() + 0.5f, st.getBottom() - rad, 0.6f);
            g.setColour(Colours::black.withAlpha(0.55f));
            g.drawRoundedRectangle(st, rad, 0.7f);
            {   /* the lower right corner lifting: its underside's shadow, its curled edge catching the light */
                auto k = Point<float>(st.getRight(), st.getBottom());
                Path lift;
                lift.startNewSubPath(k.x - 9.0f, k.y);
                lift.quadraticTo(k.x - 2.0f, k.y - 1.0f, k.x, k.y - 8.0f);
                lift.lineTo(k.x, k.y);
                lift.closeSubPath();
                g.setColour(Colour(0xff0d0d0f));
                g.fillPath(lift);
                g.setColour(Colours::black.withAlpha(0.45f));
                g.fillPath(lift, AffineTransform::translation(1.2f, 1.4f));
                Path curl;
                curl.startNewSubPath(k.x - 9.5f, k.y - 0.5f);
                curl.quadraticTo(k.x - 2.5f, k.y - 1.6f, k.x - 0.5f, k.y - 8.5f);
                g.setColour(Colours::white.withAlpha(0.30f));
                g.strokePath(curl, PathStrokeType(0.9f));
            }
            Random dr(4141);   /* (dust caught along the edges) */
            for (int i = 0; i < 18; i++) {
                float t = dr.nextFloat();
                int side = dr.nextInt(4);
                Point<float> q = side == 0 ? Point<float>(st.getX() + t * st.getWidth(), st.getY()) : side == 1 ? Point<float>(st.getX() + t * st.getWidth(), st.getBottom())
                               : side == 2 ? Point<float>(st.getX(), st.getY() + t * st.getHeight()) : Point<float>(st.getRight(), st.getY() + t * st.getHeight());
                float sz = 0.5f + dr.nextFloat() * 0.9f;
                g.setColour(Colour(0xffd8d4c8).withAlpha(0.15f + 0.25f * dr.nextFloat()));
                g.fillEllipse(q.x - sz * 0.5f + (dr.nextFloat() - 0.5f) * 1.5f, q.y - sz * 0.5f + (dr.nextFloat() - 0.5f) * 1.5f, sz, sz);
            }
            /* the print: an old off-white, not even - patchy where the ink went on thin, rubbed back by years of
             * fingers (most at the letters' feet), fine scratches through it, pin-holes where it has flaked */
            g.setColour(Colour(0xffd6d1c4));
            g.fillPath(p);
            {
                Graphics::ScopedSaveState s3(g);
                g.reduceClipRegion(p);
                Random wr(77);
                for (int i = 0; i < 70; i++) {   /* (blotches: thinner and thicker ink) */
                    float x = pb.getX() + wr.nextFloat() * pb.getWidth(), y = pb.getY() + wr.nextFloat() * pb.getHeight(), rr = 1.5f + wr.nextFloat() * 5.0f;
                    bool thin = wr.nextFloat() < 0.65f;
                    Colour cc = thin ? Colour(0xff2a2b2f) : Colour(0xfff4f1e8);
                    float al = thin ? 0.10f + 0.22f * wr.nextFloat() : 0.10f + 0.18f * wr.nextFloat();
                    g.setGradientFill(ColourGradient(cc.withAlpha(al), x, y, cc.withAlpha(0.0f), x + rr, y, true));
                    g.fillEllipse(x - rr, y - rr * 0.8f, rr * 2.0f, rr * 1.6f);
                }
                /* rubbed at the feet of the letters, where the hand comes past */
                g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, pb.getY() + pb.getHeight() * 0.5f, Colour(0xff2a2b2f).withAlpha(0.35f), 0.0f, pb.getBottom(), false));
                g.fillRect(pb);
                for (int i = 0; i < 14; i++) {   /* (fine scratches through the ink) */
                    float x = pb.getX() + wr.nextFloat() * pb.getWidth(), y = pb.getY() + wr.nextFloat() * pb.getHeight();
                    float len = 4.0f + wr.nextFloat() * 18.0f, ang = -0.4f + wr.nextFloat() * 0.8f;
                    g.setColour(Colour(0xff2a2b2f).withAlpha(0.35f + 0.35f * wr.nextFloat()));
                    g.drawLine(x, y, x + len * std::cos(ang), y + len * std::sin(ang), 0.5f + wr.nextFloat() * 0.4f);
                }
                for (int i = 0; i < 160; i++) {   /* (pin-holes) */
                    float x = pb.getX() + wr.nextFloat() * pb.getWidth(), y = pb.getY() + wr.nextFloat() * pb.getHeight(), sz = 0.4f + wr.nextFloat() * 1.0f;
                    g.setColour(Colour(0xff26272b).withAlpha(0.45f + 0.4f * wr.nextFloat()));
                    g.fillEllipse(x, y, sz, sz * (0.6f + 0.6f * wr.nextFloat()));
                }
            }
        } else {
            g.setColour(col::legend);
            g.fillPath(p);
        }
        {
            const auto keep = col::legend;   /* (on the sticker: the same worn off-white as the name) */
            if (col::theme == 0) col::legend = Colour(0xffc9c4b7);
            small(Rectangle<float>(at(2015.0f, 500.0f).x - 130.0f, squeeze({0.0f, 737.0f}).y, 260.0f, 12.0f), "6-VOICE  3-VCO  POLYPHONIC SYNTHESIZER",
              Justification::centred, 8.5f);
            col::legend = keep;
        }
        drawTag(g, Rectangle<float>(at(2015.0f, 500.0f).x - 40.0f, squeeze({0.0f, 752.0f}).y, 80.0f, 32.0f));
    }
    for (float x : {(float)wood + 14.0f, (float)W - wood - 14.0f})
        for (float y : {12.0f, (float)H - 12.0f})
            drawScrew(g, {x, y}, 5.5f);
    drawPanelEdge(g, face);
    /* a few years of use (worn round the knobs played most: CUTOFF, RESONANCE, ENV AMT, the LFO's rate, VOLUME), and
     * the lamp's reflection here and there */
    std::vector<Rectangle<float>> keepOut;
    for (auto *c : getChildren())
        if (c->isVisible())
            keepOut.push_back(c->getBounds().toFloat());
    if (col::theme == 4) {   /* (the skin: its knobs drawn into the panel, their lines and the buttons by themselves) */
        drawSkinLight(g, face, keepOut);
        for (auto *c : getChildren())
            if (auto *kn = dynamic_cast<Knob *>(c); kn != nullptr && kn->isVisible())
                drawKnob(g, kn->getBounds().toFloat(), 0.5f, kn->isBipolar(), false, false);
        return;
    }
    rvart::wear(g, face, 1.0f / sc, {at(1440, 92), at(1520, 92), at(1595, 92), at(270, 95), at(95, 95)}, keepOut);
    rvart::lampReflection(g, face, 1.0f / sc);
    /* the knobs and the buttons, rendered with their shadows on the sheet (each a little different); their lines,
     * lights and presses drawn by themselves on top */
    int seed = 1;
    for (auto *c : getChildren()) {
        if (!c->isVisible())
            continue;
        auto bb = c->getBounds().toFloat();
        if (auto *kn = dynamic_cast<Knob *>(c)) {
            drawKnobScale(g, bb, kn->isBipolar());
            rvart::knobBody(g, Knob::capOf(bb), seed++, rvart::BLACK);
        } else if (dynamic_cast<Btn *>(c) != nullptr)
            rvart::buttonBody(g, Btn::capOf(bb), 1, false, seed++);
    }
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    /* (under the section zoom: the whole panel at the size without the zoom, the shown section sharp on top) */
    float full = sharp.full(sc);
    if (!keptTried) {   /* (a window opened again: the picture the last one drew, if it fits) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background; keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::applyLight(const rvart::Light &l, bool render)
{
    rvart::setLight(l);
    if (render) {
        rvart::releaseRendered();
        background = juce::Image();
    }
    winsize::remember("TREEGONE", {{"lightScene", (double)l.scene}, {"lampU", (double)l.u}, {"lampV", (double)l.v}, {"lightWarm", (double)l.warm},
                                 {"lightHard", (double)l.hard}, {"lightCustom", l.custom ? 1.0 : 0.0}});
    repaint();
}

void Panel::skinMenu()
{
    static const char *const NAME[5] = {"GRAPHITE", "CHAMPAGNE", "MIDNIGHT", "FRONTIER", "MEDIA PLAYER"};
    juce::PopupMenu m;
    m.addSectionHeader("SKIN");
    for (int t : {4, 0, 1, 2, 3})
        m.addItem(1 + t, NAME[t], true, rvui::col::theme == t);
    juce::Component::SafePointer<TreegonePanel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withMinimumWidth(180), [self](int r) {
        if (self && r > 0)
            self->setSkin(r - 1);
    });
}
void Panel::setSkin(int t)
{
    if (t == rvui::col::theme)
        return;
    rvui::setTheme(t);
    winsize::remember("TREEGONE", {{"skin", (double)t}});
    for (auto *c : {lightButton, hqButton})   /* (the media player draws its knobs itself: no lamp, no quality) */
        if (c) c->setVisible(t != 4);
    rvart::releaseRendered();
    redrawPanel();
    for (auto *c : getChildren())
        c->repaint();
}

void Panel::openLight()
{
    auto pad = std::make_unique<LightPad>(*this);
    auto where = lightButton != nullptr ? lightButton->getScreenBounds() : getScreenBounds().withSize(20, 20);
    juce::CallOutBox::launchAsynchronously(std::move(pad), where, nullptr);
}

/* over everything: the light's colour (a pool round the lamp), the room's dark, the corners, and in a dim room the
 * LEDs', the lit buttons' and the display's glow on the black */
void Panel::paintOverChildren(juce::Graphics &g)
{
    using juce::Colour;
    const auto &L = rvart::light();
    const auto r = juce::Rectangle<float>(0, 0, (float)W, (float)H);
    const float m = juce::jmin(1.0f, std::hypot(L.u, L.v));
    const juce::Point<float> pool(r.getCentreX() + L.u * (float)W * 0.42f, r.getCentreY() + L.v * (float)H * 0.55f);
    if (std::abs(L.warm) > 0.01f) {
        Colour tc = L.warm > 0 ? Colour(0xffff9440) : Colour(0xff4f98ff);
        float a = std::abs(L.warm);
        g.setGradientFill(juce::ColourGradient(tc.withAlpha(0.10f * a), pool.x, pool.y, tc.withAlpha(0.03f * a), pool.x + (float)W * 0.9f, pool.y, true));
        g.fillRect(r);
    }
    if (L.room < 0.999f) {
        float d = 1.0f - L.room;
        g.setGradientFill(juce::ColourGradient(Colour(0xff050404).withAlpha(juce::jmin(0.5f, d * 0.45f)), pool.x, pool.y,
                                               Colour(0xff050404).withAlpha(juce::jmin(0.9f, d * 1.18f)), pool.x + (float)W * (0.55f + 0.3f * (1.0f - m)), pool.y, true));
        g.fillRect(r);
    }
    if (L.vignette > 0.001f) {
        juce::ColourGradient vg(Colour(0x00000000), r.getCentreX(), r.getCentreY(), Colour(0xff000000).withAlpha(L.vignette * 0.55f),
                                r.getCentreX() + (float)W * 0.62f, r.getCentreY(), true);
        vg.addColour(0.55, Colour(0x00000000));
        g.setGradientFill(vg);
        g.fillRect(r);
    }
    const float dark = 1.0f - L.room;
    if (dark > 0.05f) {
        auto glow = [&](juce::Point<float> p, float lvl, float size) {
            if (lvl < 0.05f) return;
            float rad = size + 16.0f * dark;
            g.setGradientFill(juce::ColourGradient(Colour(0xffff3a1e).withAlpha(juce::jmin(1.0f, 0.5f * lvl * dark)), p.x, p.y, Colour(0x00ff3a1e), p.x + rad, p.y, true));
            g.fillEllipse(p.x - rad, p.y - rad, 2 * rad, 2 * rad);
        };
        for (auto *c : getChildren()) {
            if (auto *l = dynamic_cast<Leds *>(c))
                l->each([&](juce::Point<float> p, float v) { glow(p, v, 7.0f); });
            else if (auto *b = dynamic_cast<Btn *>(c)) {
                if (b->isLit())
                    glow(b->getBounds().toFloat().getCentre(), 1.0f, 16.0f);
            }
        }
        for (auto *c : getChildren())             /* (the red displays' glow) */
            if (dynamic_cast<Seg *>(c) != nullptr || dynamic_cast<NameLine *>(c) != nullptr) {
                auto db = c->getBounds().toFloat();
                g.setGradientFill(juce::ColourGradient(Colour(0xffff2d1c).withAlpha(0.12f * dark), db.getCentreX(), db.getCentreY(), Colour(0x00ff2d1c),
                                                       db.getCentreX() + db.getWidth() * 0.9f, db.getCentreY(), true));
                g.fillRect(db.expanded(60.0f));
            }
    }
}

void Panel::timerCallback()
{
    int ln = proc.learnedNote.exchange(-1);
    if (ln >= 0) {
        proc.setValue(P_SPLIT_POINT, ln);
        if (!proc.value(P_SPLIT_ON))
            proc.setValue(P_SPLIT_ON, 1);
        touch(P_SPLIT_POINT);
    }
    for (auto *l : live)
        l->poll();
}

/* ============================================================================== the editor === */
TreegoneEditor::TreegoneEditor(TreegoneProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, TreegonePanel::W, TreegonePanel::H);
    zoom.setSections(panel.zoomSections());   /* (the section zoom: a click on a section's name) */
    const double W = TreegonePanel::W, H = TreegonePanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.4, 1.6, fit);
    /* the size it was left at, read before the limits below resize the empty window (that resize would otherwise
     * overwrite it with the smallest size); a new instance: the size last used anywhere */
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("TREEGONE", juce::jmin(1.0, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H));
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("TREEGONE"));
    addAndMakeVisible(help);
    help.place(0.946f, 0.957f, 0.011f);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Leds *>(&c)) f = k->tip();
        return f;
    });
    if (welcome::pending("TREEGONE")) {
        welcome::Card::Info wi;
        wi.plugin = "TREEGONE";
        wi.title = "TREEGONE";
        wi.glow = rvui::col::accent;
        for (int i = 1; i < tg::NFACTORY && i <= 3; i++)
            { juce::String n(tg::FACTORY[i].name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<TreegoneEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

void TreegoneEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.946f, 0.957f, 0.011f);
    float s = (float)getWidth() / (float)TreegonePanel::W;
    zoom.resized();                          /* (the panel\'s scale, or the zoomed section\'s) */
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("TREEGONE", (double)s);
}

/* the section zoom's sections: each frame and its name, as the panel's picture draws them */
std::vector<szoom::Section> TreegonePanel::zoomSections()
{
    return szoom::collect([this](juce::Graphics &g) { paintBackground(g, 1.0f); });
}
