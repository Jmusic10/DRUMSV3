#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace gdj;

static const char* const padFields[9] = { "vol","pan","tune","att","rel","start","end","sens","rev" };

juce::AudioProcessor::BusesProperties GospelProcessor::buses()
{
    auto b = juce::AudioProcessor::BusesProperties().withOutput ("Master", juce::AudioChannelSet::stereo(), true);
    for (auto* n : groupNames) b = b.withOutput (n, juce::AudioChannelSet::stereo(), true);
    return b;
}

juce::AudioProcessorValueTreeState::ParameterLayout GospelProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&l] (juce::String id, juce::String name, float lo, float hi, float def, float step = 0.01f)
    { l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
             juce::NormalisableRange<float> (lo, hi, step), def)); };
    auto toggle = [&l] (juce::String id, juce::String name)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, false)); };

    for (auto& i : padInfo)
    {
        const juce::String p = juce::String (i.id) + "_", n = juce::String (i.name) + " ";
        add (p + "vol", n + "Volume", -48, 12, 0, 0.1f);
        add (p + "pan", n + "Pan", -1, 1, 0);
        add (p + "tune", n + "Pitch", -12, 12, 0, 0.1f);
        add (p + "att", n + "Attack", 0, 200, 0, 0.1f);
        add (p + "rel", n + "Release", 5, 3000, 250, 1);
        add (p + "start", n + "Start", 0, 0.99f, 0, 0.001f);
        add (p + "end", n + "End", 0.01f, 1, 1, 0.001f);
        add (p + "sens", n + "Velocity Curve", 0, 3, 1.0f);
        add (p + "eqLow", n + "EQ Low", -15, 15, 0, 0.1f);
        add (p + "eqMid", n + "EQ Mid", -15, 15, 0, 0.1f);
        add (p + "eqFreq", n + "EQ Mid Freq", 150, 8000, 1000, 1);
        add (p + "eqHigh", n + "EQ High", -15, 15, 0, 0.1f);
        toggle (p + "rev", n + "Reverse");
    }
    for (int g = 0; g < numGroups; ++g)
    {
        const juce::String p = "g" + juce::String (g) + "_", n = juce::String (groupNames[g]) + " Bus ";
        add (p + "vol", n + "Volume", -60, 12, 0, 0.1f);
        add (p + "pan", n + "Pan", -1, 1, 0);
        toggle (p + "mute", n + "Mute");
        toggle (p + "solo", n + "Solo");
    }
    toggle ("multi", "Multi Salida");
    add ("keyVel", "Velocity Teclado", 1, 127, 100, 1);
    add ("master", "Master", -60, 6, 0, 0.1f);
    add ("masterPan", "Panorama", -1, 1, 0);
    add ("revMix", "Reverb", 0, 1, 0.15f); add ("revSize", "Reverb Size", 0, 1, 0.5f); add ("revDamp", "Reverb Damping", 0, 1, 0.5f);
    add ("dlyMix", "Delay", 0, 1, 0); add ("dlyTime", "Delay Time", 20, 1000, 300, 1); add ("dlyFb", "Delay Feedback", 0, 0.9f, 0.3f);
    add ("cmpMix", "Compressor", 0, 1, 0); add ("cmpThr", "Comp Threshold", -48, 0, -18, 0.1f); add ("cmpRatio", "Comp Ratio", 1, 20, 4, 0.1f);
    add ("cmpAtt", "Comp Attack", 0.1f, 100, 5, 0.1f); add ("cmpRel", "Comp Release", 10, 1000, 100, 1); add ("cmpGain", "Comp Makeup", 0, 24, 0, 0.1f);
    return l;
}

GospelProcessor::GospelProcessor() : AudioProcessor (buses()), params (*this, nullptr, "PARAMS", layout())
{
    for (int i = 0; i < numPads; ++i)
        for (int f = 0; f < 9; ++f)
            padPtr[(size_t) i].p[f] = params.getRawParameterValue (juce::String (padInfo[i].id) + "_" + padFields[f]);
    const char* const eqFields[4] = { "eqLow", "eqMid", "eqFreq", "eqHigh" };
    for (int i = 0; i < numPads; ++i)
        for (int f = 0; f < 4; ++f)
            eqPtr[(size_t) i][(size_t) f] = params.getRawParameterValue (juce::String (padInfo[i].id) + "_" + eqFields[f]);
    for (int g = 0; g < numGroups; ++g)
    {
        const juce::String p = "g" + juce::String (g) + "_";
        groupPtr[(size_t) g] = { params.getRawParameterValue (p + "vol"), params.getRawParameterValue (p + "pan"),
                                 params.getRawParameterValue (p + "mute"), params.getRawParameterValue (p + "solo") };
    }
    defaultKit();
    defaultMaps();
}

juce::File GospelProcessor::dataFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("GospelDrumsJJ");
    f.createDirectory();
    return f;
}

void GospelProcessor::defaultKit()
{
    for (int i = 0; i < numPads; ++i)
    {
        engine.clearPad (i);
        engine.addLayer (i, "factory:" + juce::String (padInfo[i].id)); // sin WAV (Claps, Percussion): queda vacío
    }
}

void GospelProcessor::defaultMaps()
{
    for (auto& n : noteMap) n = -1;
    for (int i = 0; i < numPads; ++i) noteMap[(size_t) padInfo[i].note] = i;
    noteMap[40] = Snare; noteMap[41] = FloorTom; noteMap[47] = Tom2; noteMap[50] = Tom1; noteMap[59] = Ride;

    keyMap = { {'q',Crash1}, {'w',Crash2}, {'e',Splash1}, {'r',Splash2}, {'t',Splash3}, {'y',RideBell},
               {'u',Ride}, {'i',Crash3}, {'o',China}, {'z',HatOpen}, {'x',HatClosed}, {'n',HatPedal},
               {'c',Snare}, {'v',Snare}, {'f',Tom1}, {'g',Tom2}, {'h',FloorTom}, {'j',FloorTom},
               {'k',RimShot}, {'b',Kick}, {'d',ElectroPad} };
}

void GospelProcessor::prepareToPlay (double rate, int block)
{
    engine.prepare (rate);
    for (auto& b : groupBuffers) b.setSize (2, juce::jmax (block, 8192));
    for (auto& b : padBuffers) b.setSize (2, juce::jmax (block, 8192));
    for (auto& pad : eq) for (auto& band : pad) for (auto& f : band) f.reset();
    delayLine.setSize (2, (int) rate + 1);
    delayLine.clear();
    delayPos = 0;
    reverb.setSampleRate (rate);
    reverb.reset();
    compressor.prepare ({ rate, (juce::uint32) juce::jmax (block, 8192), 2 });
    compressor.reset();
}

bool GospelProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (auto& set : l.outputBuses)
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void GospelProcessor::trigger (int pad, float velocity)
{
    const int velocity127 = juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f));
    if (take.size() < 20000)
        take.push_back ({ juce::Time::getMillisecondCounterHiRes(), noteForPad (pad), velocity127 });

    int s1, n1, s2, n2;
    fifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) queue[(size_t) s1] = { pad, velocity };
    fifo.finishedWrite (n1);
}

int GospelProcessor::noteForPad (int pad) const
{
    if (noteMap[(size_t) padInfo[pad].note] == pad) return padInfo[pad].note;
    for (int i = 0; i < 128; ++i) if (noteMap[(size_t) i] == pad) return i;
    return padInfo[pad].note;
}

juce::File GospelProcessor::exportTake() const
{
    if (take.empty()) return {};
    const double tempo = bpm.load();
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / tempo)), 0.0);
    for (auto& c : take)
    {
        const double tick = (c.ms - take.front().ms) * 0.001 * tempo / 60.0 * 960.0;
        seq.addEvent (juce::MidiMessage::noteOn (1, c.note, (juce::uint8) c.velocity), tick);
        seq.addEvent (juce::MidiMessage::noteOff (1, c.note), tick + 120.0);
    }
    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (960);
    midi.addTrack (seq);
    auto folder = dataFolder().getChildFile ("MIDI");
    folder.createDirectory();
    auto file = folder.getNonexistentChildFile ("Gospel_toma", ".mid");
    if (auto out = file.createOutputStream())
    {
        midi.writeTo (*out);
        out->flush();
        return file;
    }
    return {};
}

void GospelProcessor::hit (int pad, float velocity)
{
    if (pad == HatClosed || pad == HatPedal) engine.choke (HatOpen);

    PadParams p;
    auto v = [this, pad] (int f) { return padPtr[(size_t) pad].p[f]->load(); };
    p.gainDb = v (0); p.pan = v (1); p.tune = v (2); p.attackMs = v (3); p.releaseMs = v (4);
    p.start = v (5); p.end = v (6); p.sens = v (7); p.reverse = v (8) > 0.5f;
    engine.noteOn (pad, velocity, p);

    lastVelocity[(size_t) pad] = velocity;
    hits[(size_t) pad]++;
}

void GospelProcessor::renderSegment (int start, int num)
{
    if (num <= 0) return;
    std::array<juce::AudioBuffer<float>, numPads> views;
    for (int i = 0; i < numPads; ++i)
        views[(size_t) i].setDataToReferTo (padBuffers[(size_t) i].getArrayOfWritePointers(), 2, start, num);
    engine.render (views, num);
}

void GospelProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples();
    buffer.clear();
    if (num > groupBuffers[0].getNumSamples()) return;
    for (auto& b : groupBuffers) b.clear (0, num);
    for (auto& b : padBuffers) b.clear (0, num);
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            if (auto hostBpm = position->getBpm())
                if (*hostBpm > 1.0) bpm = *hostBpm;
    juce::MidiBuffer played;   // golpes del teclado/ratón que salen por la salida MIDI
    const auto uiHit = [this, &played, num] (const std::pair<int, float>& e)
    {
        hit (e.first, e.second);
        const int note = noteForPad (e.first);
        played.addEvent (juce::MidiMessage::noteOn (1, note, e.second), 0);
        played.addEvent (juce::MidiMessage::noteOff (1, note), juce::jmax (0, num - 1));
    };

    int s1, n1, s2, n2;
    fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) uiHit (queue[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) uiHit (queue[(size_t) (s2 + i)]);
    fifo.finishedRead (n1 + n2);

    // MIDI con precisión de muestra
    int done = 0;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int at = juce::jlimit (0, num, meta.samplePosition);
        renderSegment (done, at - done);
        done = at;

        if (m.isController() && m.getControllerNumber() == 4)
        {
            if (m.getControllerValue() >= 90 && cc4 < 90) engine.choke (HatOpen);
            cc4 = m.getControllerValue();
        }
        else if (m.isNoteOn())
        {
            const int learn = midiLearnPad.exchange (-1);
            if (learn >= 0) noteMap[(size_t) m.getNoteNumber()] = learn;
            int pad = noteMap[(size_t) m.getNoteNumber()];
            if (pad == HatClosed && cc4 >= 0 && cc4 < 64) pad = HatOpen;
            if (pad >= 0) hit (pad, m.getFloatVelocity());
        }
        // Note Off se ignora: los golpes de batería suenan completos
    }
    renderSegment (done, num - done);
    midi.swapWith (played);

    // EQ de 3 bandas por pieza y suma a su canal
    const double rate = getSampleRate();
    for (int i = 0; i < numPads; ++i)
    {
        auto& src = padBuffers[(size_t) i];
        const auto& e = eqPtr[(size_t) i];
        const float low = e[0]->load(), mid = e[1]->load(), freq = e[2]->load(), high = e[3]->load();
        const auto lin = [] (float db) { return juce::Decibels::decibelsToGain (db); };
        for (int c = 0; c < 2; ++c)
        {
            auto* data = src.getWritePointer (c);
            auto& f = eq[(size_t) i];
            if (low != 0.0f)  { f[0][(size_t) c].setCoefficients (juce::IIRCoefficients::makeLowShelf (rate, 120.0, 0.707, lin (low)));
                                f[0][(size_t) c].processSamples (data, num); }
            if (mid != 0.0f)  { f[1][(size_t) c].setCoefficients (juce::IIRCoefficients::makePeakFilter (rate, freq, 1.0, lin (mid)));
                                f[1][(size_t) c].processSamples (data, num); }
            if (high != 0.0f) { f[2][(size_t) c].setCoefficients (juce::IIRCoefficients::makeHighShelf (rate, 6000.0, 0.707, lin (high)));
                                f[2][(size_t) c].processSamples (data, num); }
            groupBuffers[(size_t) padInfo[i].group].addFrom (c, 0, src, c, 0, num);
        }
    }

    bool anySolo = false;
    for (auto& g : groupPtr) anySolo = anySolo || g.solo->load() > 0.5f;

    auto master = getBusBuffer (buffer, false, 0);
    for (int g = 0; g < numGroups; ++g)
    {
        auto& src = groupBuffers[(size_t) g];
        const auto& p = groupPtr[(size_t) g];
        const bool audible = p.mute->load() < 0.5f && (! anySolo || p.solo->load() > 0.5f);
        const float gain = audible ? juce::Decibels::decibelsToGain (p.gain->load(), -60.0f) : 0.0f;
        const float pan = p.pan->load();
        src.applyGain (0, 0, num, gain * juce::jmin (1.0f, 1.0f - pan));
        src.applyGain (1, 0, num, gain * juce::jmin (1.0f, 1.0f + pan));
        meters[(size_t) g] = juce::jmax (src.getMagnitude (0, num), meters[(size_t) g] * 0.9f);

        auto* bus = getBus (false, g + 1);
        auto target = (value ("multi") > 0.5f && bus != nullptr && bus->isEnabled()) ? getBusBuffer (buffer, false, g + 1) : master;
        for (int c = 0; c < 2; ++c) target.addFrom (c, 0, src, c, 0, num);
    }

    // FX del master (no afectan a las salidas independientes)
    float* L = master.getWritePointer (0);
    float* R = master.getWritePointer (1);

    const float cm = value ("cmpMix");
    compressor.setThreshold (value ("cmpThr")); compressor.setRatio (value ("cmpRatio"));
    compressor.setAttack (value ("cmpAtt")); compressor.setRelease (value ("cmpRel"));
    const float makeup = juce::Decibels::decibelsToGain (value ("cmpGain"));
    for (int n = 0; n < num; ++n)
    {
        const float wl = compressor.processSample (0, L[n]), wr = compressor.processSample (1, R[n]);
        L[n] += cm * (wl * makeup - L[n]);
        R[n] += cm * (wr * makeup - R[n]);
    }

    const int size = delayLine.getNumSamples();
    const int offset = juce::jlimit (1, size - 1, (int) (value ("dlyTime") * 0.001f * getSampleRate()));
    const float fb = value ("dlyFb"), dm = value ("dlyMix");
    float* dl = delayLine.getWritePointer (0);
    float* dr = delayLine.getWritePointer (1);
    for (int n = 0; n < num; ++n)
    {
        const int read = (delayPos + size - offset) % size;
        const float a = dl[read], b = dr[read];
        dl[delayPos] = L[n] + a * fb;
        dr[delayPos] = R[n] + b * fb;
        L[n] += a * dm;
        R[n] += b * dm;
        delayPos = (delayPos + 1) % size;
    }

    juce::Reverb::Parameters rp;
    rp.roomSize = value ("revSize"); rp.damping = value ("revDamp");
    rp.wetLevel = value ("revMix") * 0.35f; rp.dryLevel = 0.5f;
    reverb.setParameters (rp);
    reverb.processStereo (L, R, num);

    const float mg = juce::Decibels::decibelsToGain (value ("master"), -60.0f), mp = value ("masterPan");
    master.applyGain (0, 0, num, mg * juce::jmin (1.0f, 1.0f - mp));
    master.applyGain (1, 0, num, mg * juce::jmin (1.0f, 1.0f + mp));
    for (int n = 0; n < num; ++n)   // protección suave contra saturación
        for (auto* d : { L, R })
            if (std::abs (d[n]) > 0.9f)
                d[n] = std::copysign (0.9f + 0.1f * std::tanh ((std::abs (d[n]) - 0.9f) * 10.0f), d[n]);
    masterMeter = juce::jmax (master.getMagnitude (0, num), masterMeter * 0.9f);
}

bool GospelProcessor::importSample (int pad, const juce::File& file, bool replace)
{
    auto folder = dataFolder().getChildFile ("Samples");
    folder.createDirectory();
    auto copy = folder.getChildFile (file.getFileName());
    if (copy != file)
    {
        if (copy.existsAsFile() && ! copy.hasIdenticalContentTo (file))
            copy = copy.getNonexistentSibling();
        if (! copy.existsAsFile() && ! file.copyFileTo (copy)) return false;
    }
    const bool ok = engine.addLayer (pad, copy.getFullPathName(), 1, 127, replace);
    if (ok) sendChangeMessage();
    return ok;
}

std::unique_ptr<juce::XmlElement> GospelProcessor::createState()
{
    auto root = std::make_unique<juce::XmlElement> ("GOSPELDRUMS");
    root->setAttribute ("preset", presetName);
    root->addChildElement (params.copyState().createXml().release());
    for (int i = 0; i < numPads; ++i)
    {
        auto* pad = root->createNewChildElement ("PAD");
        pad->setAttribute ("id", padInfo[i].id);
        for (auto& l : engine.getLayers (i))
        {
            auto* e = pad->createNewChildElement ("LAYER");
            e->setAttribute ("src", l.sample->source);
            e->setAttribute ("lo", l.lo);
            e->setAttribute ("hi", l.hi);
        }
    }
    for (auto& k : keyMap)
    {
        auto* e = root->createNewChildElement ("KEY");
        e->setAttribute ("code", (int) k.first);
        e->setAttribute ("pad", k.second);
    }
    juce::StringArray notes;
    for (auto& n : noteMap) notes.add (juce::String (n.load()));
    root->createNewChildElement ("MIDI")->setAttribute ("map", notes.joinIntoString (" "));
    return root;
}

void GospelProcessor::restoreState (const juce::XmlElement& root)
{
    if (! root.hasTagName ("GOSPELDRUMS")) return;
    presetName = root.getStringAttribute ("preset", presetName);
    if (auto* p = root.getChildByName (params.state.getType())) params.replaceState (juce::ValueTree::fromXml (*p));

    for (auto* pad : root.getChildWithTagNameIterator ("PAD"))
        for (int i = 0; i < numPads; ++i)
            if (pad->getStringAttribute ("id") == padInfo[i].id)
            {
                engine.clearPad (i);
                for (auto* l : pad->getChildIterator())
                    engine.addLayer (i, l->getStringAttribute ("src"), l->getIntAttribute ("lo", 1), l->getIntAttribute ("hi", 127));
            }

    keyMap.clear();
    for (auto* k : root.getChildWithTagNameIterator ("KEY"))
    {
        const int pad = k->getIntAttribute ("pad", -1);
        if (juce::isPositiveAndBelow (pad, (int) numPads)) keyMap[(juce::juce_wchar) k->getIntAttribute ("code")] = pad;
    }
    if (auto* m = root.getChildByName ("MIDI"))
    {
        auto notes = juce::StringArray::fromTokens (m->getStringAttribute ("map"), " ", "");
        for (int i = 0; i < juce::jmin (128, notes.size()); ++i)
            noteMap[(size_t) i] = juce::jlimit (-1, numPads - 1, notes[i].getIntValue());
    }
    sendChangeMessage();
}

void GospelProcessor::getStateInformation (juce::MemoryBlock& data) { copyXmlToBinary (*createState(), data); }

void GospelProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) restoreState (*xml);
}

juce::AudioProcessorEditor* GospelProcessor::createEditor() { return new GospelEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GospelProcessor(); }
