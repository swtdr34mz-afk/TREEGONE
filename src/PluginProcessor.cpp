/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "Sysex.h"
#include "BinaryData.h"
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == "f_env_amt"; }

using namespace tg;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout TreegoneProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; p++) {
        const ParamDef &d = PARAMS[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                char t[40];
                paramText(p, v, t, sizeof t);
                return juce::String(t);
            })));
    }
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"voices", 1}, "Voices",
                                                            juce::StringArray{"6 Voice", "12 Voice"}, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"host_sync", 1}, "Host Sync", true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"quality", 1}, "Quality",
                                                            juce::StringArray{"ECO (2x)", "HIGH (4x)"}, 1));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"transpose", 1}, "Transpose", -2, 2, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"volume", 1}, "Master Volume", juce::NormalisableRange<float>(0.0f, 1.0f), 0.7f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return v <= 0.0001f ? juce::String("-inf") : juce::String(20.0f * std::log10(v * v * 2.0f), 1) + " dB";
        })));
    /* VCM (not part of a sound: the instrument's own voice cards, for every sound; 0 = off) */
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ "vcm", 1 }, "VCM", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f,
                                                           juce::AudioParameterFloatAttributes().withLabel("%")));
    return layout;
}

TreegoneProcessor::TreegoneProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "TREEGONE", createLayout())
{
    for (int p = 0; p < NPARAM; p++)
        params[p] = apvts.getParameter(PARAMS[p].id);
    loadImported();
    keepLegacyBank();
    loadUserPrograms();
    live = FACTORY[0];
    applyProgram(FACTORY[0], true);
    setupRemote();
    setupHardware();
}

/* the hardware link: the Trigon's description (swtd-hw/synths/, shared with 0MN1), its bytes to TREEGONE's sound and
 * back (dsp/Sysex). The way out goes onto the bytes of a sound that came from the Trigon (GET or LOAD first): what
 * TREEGONE does not know of it stays as it was */
void TreegoneProcessor::setupHardware()
{
    juce::String err;
    hw.setProfile(swtd::hw::Profile::fromJson(
        juce::String::fromUTF8(BinaryData::sequentialtrigon6_json, BinaryData::sequentialtrigon6_jsonSize), err));
    jassert(hw.profile() != nullptr);
    hw.hooks.load = [this](const swtd::hw::Dump &d) {
        tg::Program p;
        if (tg::trigonFromRaw(d.raw, p)) {
            applyProgram(p, true);
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
        }
    };
    hw.hooks.current = [this](const swtd::hw::Dump *base, std::vector<uint8_t> &raw) {
        if (base == nullptr || base->raw.size() < 1024)
            return false;
        tg::Program p = currentProgram();
        std::vector<unsigned char> key((const unsigned char *)&p, (const unsigned char *)&p + sizeof p);
        key.insert(key.end(), base->raw.begin(), base->raw.end());
        if (key != hwCacheFor) {
            hwCache = tg::trigonToRaw(p, base->raw);
            hwCacheFor = std::move(key);
        }
        raw.assign(hwCache.begin(), hwCache.end());
        return true;
    };
}

/* the phone remote: filter, envelopes, effects, arp / seq / unison / glide, HOLD, PANIC and the programs (< >) */
void TreegoneProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label] : {std::pair{"cutoff", "Cutoff"}, {"reso", "Resonance"}, {"f_env_amt", "Env Amount"}, {"f_key", "Keyboard"},
                             {"fdbk_drive", "Fdbk / Drive"}, {"distortion", "Distortion"}})
        remote.addParam(id, label, "FILTER");
    for (auto [id, label] : {std::pair{"f_att", "F Attack"}, {"f_dec", "F Decay"}, {"f_sus", "F Sustain"}, {"f_rel", "F Release"},
                             {"a_att", "A Attack"}, {"a_dec", "A Decay"}, {"a_sus", "A Sustain"}, {"a_rel", "A Release"}})
        remote.addParam(id, label, "ENVELOPES");
    for (auto [id, label] : {std::pair{"fxa_mix", "FX A Mix"}, {"fxb_mix", "FX B Mix"}, {"lfo_amt", "LFO Amount"}, {"vintage", "Vintage"},
                             {"pan_spread", "Pan Spread"}, {"pgm_vol", "Volume"}})
        remote.addParam(id, label, "FX");
    remote.addParam("arp_on", "Arp", "PERFORM", K::toggle);
    remote.addParam("seq_on", "Seq", "PERFORM", K::toggle);
    remote.addParam("unison", "Unison", "PERFORM", K::toggle);
    remote.addParam("glide", "Glide", "PERFORM", K::toggle);
    remote.addParam("uni_detune", "Detune", "PERFORM");
    remote.addParam("glide_rate", "Glide Rate", "PERFORM");
    remote.addAction("hold", "Hold", "PERFORM", [this] { command(C_HOLD, holdNow.load() ? 0 : 1); }, K::pad);
    remote.setLitGetter("hold", [this] { return holdNow.load(); });
    remote.addAction("panic", "Panic", "PERFORM", [this] { command(C_PANIC); }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, getCurrentProgram()) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}


int TreegoneProcessor::value(int p) const { return (int)std::lround(params[p]->convertFrom0to1(params[p]->getValue())); }
void TreegoneProcessor::setValue(int p, int v)
{
    auto *q = params[p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void TreegoneProcessor::command(Cmd c, int v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, v};
    fifo.finishedWrite(n1 + n2);
}

/* ------------------------------------------------------------------------------- programs --- */
const Program &TreegoneProcessor::programAt(int index) const
{
    if (index < NFACTORY)
        return FACTORY[index];
    index -= NFACTORY;
    if (index < (int)imported.size())
        return imported[(size_t)index].prog;
    index -= (int)imported.size();
    return userPrograms[(size_t)index];
}
int TreegoneProcessor::sourceOf(int index) const
{
    if (index < NFACTORY)
        return 0;
    return index < NFACTORY + (int)imported.size() ? 1 : 2;
}
int TreegoneProcessor::firstOf(int source) const
{
    if (source == 0)
        return 0;
    if (source == 1)
        return imported.empty() ? -1 : NFACTORY;
    return userPrograms.empty() ? -1 : NFACTORY + (int)imported.size();
}
int TreegoneProcessor::numberInSource(int index) const
{
    int s = sourceOf(index);
    if (s == 1)
        return imported[(size_t)(index - NFACTORY)].bank * 100 + imported[(size_t)(index - NFACTORY)].number;
    return index - (s == 0 ? 0 : NFACTORY + (int)imported.size());
}
juce::String TreegoneProcessor::trigonPlace(int index) const
{
    if (sourceOf(index) != 1)
        return {};
    auto &im = imported[(size_t)(index - NFACTORY)];
    return im.bank < 0 ? juce::String("Edit") : juce::String(im.bank * 100 + im.number).paddedLeft('0', 3);
}

void TreegoneProcessor::applyProgram(const Program &p0, bool toHost)
{
    Program p = p0;
    p.p[P_SEQ_ON] = 0;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

void TreegoneProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())   /* (an empty slot: nothing changes) */
        return;
    program = index;
    applyProgram(programAt(index), true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String TreegoneProcessor::getProgramName(int index)
{
    if (index < 0 || index >= programCount())
        return "-";
    juce::String n(programAt(index).name);
    if (sourceOf(index) == 1)
        return "T" + trigonPlace(index) + " " + n;
    if (sourceOf(index) == 2)
        return "U" + juce::String(numberInSource(index) + 1).paddedLeft('0', 2) + " " + n;
    return n;
}

juce::String TreegoneProcessor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void TreegoneProcessor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}
std::array<int8_t, NCHORD> TreegoneProcessor::chordCopy() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::array<int8_t, NCHORD> c;
    for (int i = 0; i < NCHORD; i++)
        c[(size_t)i] = live.chord[i];
    return c;
}
SeqData TreegoneProcessor::seqCopy() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return live.seq;
}

Program TreegoneProcessor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(i);
    return p;
}

juce::File TreegoneProcessor::programFolder()
{
    return swtd::folder::of("TREEGONE").getChildFile("Programs");
}
juce::File TreegoneProcessor::importFolder()
{
    return swtd::folder::of("TREEGONE").getChildFile("Imported");
}

void TreegoneProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    swtd::reach::mark(x);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    juce::MemoryBlock mb(&p.seq, sizeof p.seq);
    x.setAttribute("seq", mb.toBase64Encoding());
    juce::MemoryBlock cb(p.chord, sizeof p.chord);
    x.setAttribute("chord", cb.toBase64Encoding());
}

bool TreegoneProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    juce::MemoryBlock mb;
    if (mb.fromBase64Encoding(x.getStringAttribute("seq")) && mb.getSize() == sizeof p.seq)
        std::memcpy(&p.seq, mb.getData(), sizeof p.seq);
    juce::MemoryBlock cb;
    if (cb.fromBase64Encoding(x.getStringAttribute("chord")) && cb.getSize() == sizeof p.chord)
        std::memcpy(p.chord, cb.getData(), sizeof p.chord);
    if (p.seq.length > PSEQ_STEPS)
        p.seq.length = PSEQ_STEPS;
    return true;
}

void TreegoneProcessor::loadImported()
{
    imported.clear();
    auto files = importFolder().findChildFiles(juce::File::findFiles, false, "*.syx");
    files.sort();
    for (auto &f : files) {
        juce::MemoryBlock mb;
        if (!f.loadFileAsData(mb))
            continue;
        auto ps = readSyx((const unsigned char *)mb.getData(), mb.getSize());
        for (auto &sp : ps)
            imported.push_back({sp.prog, sp.bank, sp.number, f.getFileNameWithoutExtension()});
    }
}

void TreegoneProcessor::clearImported()
{
    for (auto &f : importFolder().findChildFiles(juce::File::findFiles, false, "*.syx"))
        f.deleteFile();
    const int src = sourceOf(program), gone = (int)imported.size();
    imported.clear();
    if (src == 1)
        program = 0;
    else if (src == 2)
        program -= gone;   /* (a user program: the list before it got shorter) */
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had TREEGONE before keeps the rest,
 * written once as their own programs into Programs/Legacy (new players start without it). Their own programs are
 * never touched. */
void TreegoneProcessor::keepLegacyBank()
{
    bool usedBefore = winsize::file("TREEGONE").existsAsFile() || swtd::folder::of("TREEGONE").isDirectory();
    if (!welcome::firstRun("TREEGONE", usedBefore))
        return;
    auto folder = programFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    for (int i = 0; i < NLEGACY; i++) {
        juce::XmlElement x("TREEGONEPROGRAM");
        programToXml(LEGACY[i], x);
        auto f = folder.getChildFile(juce::String(i + 1).paddedLeft('0', 3) + " "
                                     + juce::File::createLegalFileName(juce::String(LEGACY[i].name)) + ".treegone");
        if (!f.existsAsFile())
            x.writeTo(f);
    }
}

void TreegoneProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(programFolder(), "*.treegone");
    for (auto &f : files)
        if (auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount))
            if (xml->hasTagName("TREEGONEPROGRAM")) {
                Program p;
                if (programFromXml(*xml, p)) {
                    userPrograms.push_back(p);
                    userCategories.push_back(swtd::presets::categoryOf(f, programFolder()));
                }
            }
}

int TreegoneProcessor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("TREEGONEPROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".treegone")))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean) {
            program = NFACTORY + (int)imported.size() + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ------------------------------------------------------------------------------- the block --- */
bool TreegoneProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TreegoneProcessor::prepareToPlay(double sampleRate, int)
{
    glide.prepare(sampleRate, params);
    engine.prepare(sampleRate);
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = cur;
    }
    pendingSet.store(true);
    sentVoices = -1;
    lastGain = -1.0f;
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void TreegoneProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    if (m.isNoteOn() && splitLearn.load()) {     /* SET: this key is the split point (it plays above it) */
        learnedNote = juce::jlimit(0, 127, m.getNoteNumber() + 12 * transpose);
        splitLearn = false;
        return;
    }
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    engine.setMpe(mpeOn.load());
    if (m.isNoteOn()) {
        engine.noteChannel(ch);
        engine.noteOn(juce::jlimit(0, 127, m.getNoteNumber() + 12 * transpose), m.getFloatVelocity());
        engine.noteChannel(0);
    }
    else if (m.isNoteOff())
        engine.noteOff(juce::jlimit(0, 127, m.getNoteNumber() + 12 * transpose));
    else if (m.isPitchWheel())
        engine.mpeBend(ch, (float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())
        engine.mpePressure(ch, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())
        engine.pressure((float)m.getAfterTouchValue() / 127.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
        engine.sustain(m.isSustainPedalOn());
    else if (m.isController()) {
        int cc = m.getControllerNumber();
        float v = (float)m.getControllerValue() / 127.0f;
        if (cc == 74 && mpeOn.load() && ch >= 2) { engine.mpeSlide(ch, mpeSlide.map(v)); return; }   /* (MPE slide: that note's) */
        switch (cc) {
        case 1: engine.modWheel(v); break;
        case 120: engine.panic(); break;
        case 123: engine.allOff(); break;
        case 121:
            engine.bend(0.0f);
            engine.modWheel(0.0f);
            engine.pressure(0.0f);
            engine.sustain(false);
            break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
        std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void TreegoneProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    if (auto *vcmp = apvts.getRawParameterValue("vcm")) engine.setVcm(vcmp->load() / 100.0f);   /* (VCM) */
    const int n = buffer.getNumSamples();
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(buffer.getNumChannels() > 1 ? 1 : 0);

    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int i = 0; i < NPARAM; i++) {
                sent[i] = p.p[i];
                glide.to(i, (float)p.p[i], true);      /* (a whole program: no gliding) */
            }
        }
    }
    for (int i = 0; i < NPARAM; i++) {
        int v = value(i);
        if (v != sent[i]) {
            if (i == P_SEQ_ON)
                engine.seqPlay(v != 0);
            if (!glide.to(i, (float)v))
                engine.setParam(i, (float)v);
            sent[i] = (int16_t)v;
        }
    }
    glide.settle([&](int i, float v) { engine.setParam(i, v); });
    int voices = apvts.getRawParameterValue("voices")->load() > 0.5f ? 12 : 6;
    if (voices != sentVoices) {
        engine.setVoices(voices);
        sentVoices = voices;
    }
    transpose = (int)std::lround(apvts.getRawParameterValue("transpose")->load());
    engine.setQuality(apvts.getRawParameterValue("quality")->load() > 0.5f ? 1 : 0);

    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            switch (c.c) {
            case C_PLAY: engine.seqPlay(c.v != 0); break;
            case C_RECORD: engine.seqRecord(c.v != 0); break;
            case C_REST: engine.seqRest(); break;
            case C_TIE: engine.seqTie(); break;
            case C_BACK: engine.seqBack(); break;
            case C_HOLD: engine.hold(c.v != 0); break;
            case C_CHORD: engine.unisonChord(); break;
            case C_PANIC: engine.panic(); break;
            default: break;
            }
        };
        for (int i = 0; i < n1; i++)
            run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++)
            run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }

    bool sync = apvts.getRawParameterValue("host_sync")->load() > 0.5f;
    double bpm = 120.0, ppq = 0.0;
    bool hostPlaying = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm())
                bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition())
                ppq = *q;
        }
    engine.host(hostPlaying, ppq, bpm, sync);


    int done = 0;
    auto render = [&](int from, int len) {
        glide.render(len, [&](int i, float v) { engine.setParam(i, v); },
                     [&](int at, int k) { engine.render(L + from + at, R + from + at, k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            render(done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        render(done, n - done);

    for (int v = 0; v < MAXV; v++)
        voiceLevel[v].store(engine.voiceLevel(v), std::memory_order_relaxed);
    seqStepNow.store(engine.seqStep(), std::memory_order_relaxed);
    recStepNow.store(engine.seqRecStep(), std::memory_order_relaxed);
    recording.store(engine.seqRecording(), std::memory_order_relaxed);
    playingNow.store(engine.seqPlaying(), std::memory_order_relaxed);
    beatLed.store(engine.clockBeat(), std::memory_order_relaxed);
    lfoNow.store(engine.lfoShown(), std::memory_order_relaxed);
    bpmNow.store(engine.bpmShown(), std::memory_order_relaxed);
    holdNow.store(engine.holding(), std::memory_order_relaxed);
    {
        const Program &ep = engine.program();
        juce::SpinLock::ScopedTryLockType lock(progLock);
        if (lock.isLocked() && !pendingSet.load()) {
            live.seq = ep.seq;
            std::memcpy(live.chord, ep.chord, sizeof live.chord);
        }
    }

    float vol = apvts.getRawParameterValue("volume")->load();
    float gain = vol * vol * 2.0f;
    if (lastGain < 0.0f)
        lastGain = gain;
    buffer.applyGainRamp(0, 0, n, lastGain, gain);
    if (buffer.getNumChannels() > 1)
        buffer.applyGainRamp(1, 0, n, lastGain, gain);
    lastGain = gain;
    for (int c = 2; c < buffer.getNumChannels(); c++)
        buffer.clear(c, 0, n);
}

/* ------------------------------------------------------------------------------ state --- */
void TreegoneProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("mpe", mpeOn.load(), nullptr);
    mpeSlide.save(state);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("TREEGONEPROGRAM");
    programToXml(currentProgram(), *pg);
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, destData);
}

void TreegoneProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, sizeInBytes), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("TREEGONEPROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    mpeOn = (bool)state.getProperty("mpe", false);
    mpeSlide.load(state);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<swtdkeep::Face> r0;
    juce::SharedResourcePointer<rvui::UiResources> r1;
};

} // namespace

juce::AudioProcessorEditor *TreegoneProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new TreegoneEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new TreegoneProcessor(); }
