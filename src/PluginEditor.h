/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
/* The editor: the Trigon-6's front panel without its keys, a desktop module's proportions (1760 x 800,
 * scaled to the window: drag the corner). On top VOLUME and AFTERTOUCH, LFO and POLYMOD, OSCILLATORS, FILTER (with
 * TREEGONE's TYPE: LP1 OTA, LP2 LADDER, SVF and the SVF's MODE) and AMPLIFIER; then CLOCK, EFFECTS, ARPEGGIATOR and
 * the PROGRAMS (the name line, BANK, the display, TENS, the ten number buttons, WRITE, GLOBALS, LOAD
 * SYX, SOURCE); at the bottom TRANSPOSE, HOLD, GLIDE, UNISON, DISTORTION, VINTAGE, PAN SPREAD, PGM VOLUME,
 * P WHL RANGE, KEY MODE.
 *
 * The red displays work as the Trigon's: the program's number, the value of a knob while it turns, the tempo, the
 * effects. A line beside the program display (TREEGONE's) spells out the program's name and what was touched. A
 * Trigon programs loaded in earlier versions stay under the TRIGON .SYX source. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class TreegonePanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1650, H = 750;   /* (the layout drawn closer together: PluginEditor.cpp, at()) */
    explicit TreegonePanel(TreegoneProcessor &);
    ~TreegonePanel() override;
    void paint(juce::Graphics &) override;


    TreegoneProcessor &proc;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    std::vector<szoom::Section> zoomSections();

    /* what the displays show */
    int shownParam = -1;                        /* a parameter in hand (-1: none) */
    juce::RangedAudioParameter *shownGlobal = nullptr;
    double shownAt = 0.0;
    juce::String message;                       /* a line of news (a .syx loaded) */
    double messageAt = 0.0;
    void touch(int p);
    void touchGlobal(juce::RangedAudioParameter *);
    void say(const juce::String &m);
    bool showingValue() const;

    void programMenu(juce::Rectangle<int> screen);
    void globalsMenu(juce::Rectangle<int> screen);
    void choiceMenu(int p, juce::Rectangle<int> screen);
    void writeDialog();
    std::unique_ptr<juce::Component> hwLink;   /* HW LINK (swtd-hw): opened from GLOBALS */
    void selectDigit(int d);
    void stepSource();
    void stepBank();
    void stepTens();

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    /* the light (LIGHT): set, remembered; render: the knobs, buttons and shadows rendered again for it */
    void applyLight(const rvart::Light &l, bool render);
    void openLight();
    void paintOverChildren(juce::Graphics &) override;
    juce::Component *lightButton = nullptr, *hqButton = nullptr;
    /* SKIN: the looks in a list (the media player first, then the four panels of 1.5) */
    void skinMenu();
    void setSkin(int theme);
    /* the panel's picture made again (a knob's scale printed under it changed) */
    void redrawPanel()
    {
        background = juce::Image();
        repaint();
    }

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);

    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;   /* (kept while the plugin is loaded) */
    bool keptTried = false;
    float backgroundScale = 0.0f;
    std::vector<double> taps;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
    template <class T, class... A> T *add(A &&...a);
};

class TreegoneEditor : public juce::AudioProcessorEditor
{
public:
    explicit TreegoneEditor(TreegoneProcessor &);
    void resized() override;
    bool sized = false;                      /* (resizes during the constructor keep nothing) */

private:
    TreegoneProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    TreegonePanel panel;
    szoom::Driver zoom{*this, panel, (float)TreegonePanel::W, (float)TreegonePanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};   /* (the section zoom) */
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "treegone", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "treegone" };
    std::unique_ptr<welcome::Card> welcomeCard;   /* the first start of a new player (SwtdWelcome.h) */
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TreegoneEditor)
};
