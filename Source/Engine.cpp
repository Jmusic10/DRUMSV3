#include "Engine.h"
#include <BinaryData.h>
#include <algorithm>

namespace gdj
{
static std::shared_ptr<const Sample> loadSample (const juce::String& source)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader;
    auto s = std::make_shared<Sample>();
    s->source = source;

    if (source.startsWith ("factory:"))
    {
        const auto id = source.fromFirstOccurrenceOf (":", false, false);
        int size = 0;
        if (auto* data = BinaryData::getNamedResource ((id + "_wav").toRawUTF8(), size))
            reader.reset (formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false)));
        s->name = id;
    }
    else
    {
        const juce::File file (source);
        reader.reset (formats.createReaderFor (file));
        s->name = file.getFileNameWithoutExtension();
    }

    if (reader == nullptr || reader->lengthInSamples < 2 || reader->lengthInSamples > reader->sampleRate * 60)
        return {};

    s->rate = reader->sampleRate;
    s->audio.setSize (juce::jmin (2, (int) reader->numChannels), (int) reader->lengthInSamples);
    reader->read (&s->audio, 0, (int) reader->lengthInSamples, 0, true, true);
    return s;
}

std::vector<Layer> Engine::getLayers (int pad) const { return pads[(size_t) pad]; } // solo escribe el hilo de mensajes

void Engine::publish (int pad, std::vector<Layer> next)
{
    for (auto& l : pads[(size_t) pad])
        if (std::find (retired.begin(), retired.end(), l.sample) == retired.end())
            retired.push_back (l.sample);
    {
        const juce::SpinLock::ScopedLockType l (lock);
        pads[(size_t) pad].swap (next);
    }
    next.clear();
    // Libera los samples que ya no usa ningún pad ni ninguna voz
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                   [] (const auto& p) { return p.use_count() == 1; }), retired.end());
}

bool Engine::addLayer (int pad, const juce::String& source, int lo, int hi, bool replace)
{
    auto sample = loadSample (source);
    if (sample == nullptr) return false;
    auto next = replace ? std::vector<Layer>() : getLayers (pad);
    next.push_back ({ sample, lo, hi });
    publish (pad, std::move (next));
    return true;
}

void Engine::setRange (int pad, int index, int lo, int hi)
{
    auto next = getLayers (pad);
    if (! juce::isPositiveAndBelow (index, (int) next.size())) return;
    next[(size_t) index].lo = juce::jmin (lo, hi);
    next[(size_t) index].hi = juce::jmax (lo, hi);
    publish (pad, std::move (next));
}

void Engine::removeLayer (int pad, int index)
{
    auto next = getLayers (pad);
    if (! juce::isPositiveAndBelow (index, (int) next.size())) return;
    next.erase (next.begin() + index);
    publish (pad, std::move (next));
}

void Engine::clearPad (int pad) { publish (pad, {}); }

void Engine::noteOn (int pad, float velocity, const PadParams& p)
{
    const juce::SpinLock::ScopedLockType l (lock);
    const auto& layers = pads[(size_t) pad];
    const int vel = juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f));

    // Round robin entre todas las capas que cubren esta velocity
    int matches = 0;
    for (auto& layer : layers) if (vel >= layer.lo && vel <= layer.hi) ++matches;
    if (matches == 0) return;
    int pick = roundRobin[(size_t) pad]++ % matches;
    std::shared_ptr<const Sample> sample;
    for (auto& layer : layers)
        if (vel >= layer.lo && vel <= layer.hi && pick-- == 0) { sample = layer.sample; break; }

    Voice* voice = &voices[0];
    for (auto& v : voices)
    {
        if (v.layer == nullptr) { voice = &v; break; }
        if (v.age < voice->age) voice = &v;
    }

    const int length = sample->audio.getNumSamples();
    const double a = juce::jlimit (0.0f, 0.99f, p.start) * (length - 1);
    const double b = juce::jmax (a + 1.0, (double) juce::jlimit (0.01f, 1.0f, p.end) * (length - 1));
    const double step = sample->rate / sr * std::pow (2.0, p.tune / 12.0);
    const float gain = juce::Decibels::decibelsToGain (p.gainDb) * std::pow (vel / 127.0f, p.sens);

    voice->layer = sample;
    voice->pad = pad;
    voice->first = a; voice->last = b;
    voice->pos = p.reverse ? b : a;
    voice->inc = p.reverse ? -step : step;
    voice->gainL = gain * juce::jmin (1.0f, 1.0f - p.pan);
    voice->gainR = gain * juce::jmin (1.0f, 1.0f + p.pan);
    voice->attackStep = (float) (1.0 / juce::jmax (1.0, p.attackMs * 0.001 * sr));
    voice->releaseStep = (float) (1.0 / juce::jmax (1.0, p.releaseMs * 0.001 * sr));
    voice->env = 0.0f;
    voice->releasing = false;
    voice->age = ++counter;
}

void Engine::choke (int pad, float ms)
{
    for (auto& v : voices)
        if (v.layer != nullptr && v.pad == pad)
        {
            v.releasing = true;
            v.releaseStep = (float) (1.0 / juce::jmax (1.0, ms * 0.001 * sr));
        }
}

void Engine::render (std::array<juce::AudioBuffer<float>, numPads>& out, int num)
{
    const juce::SpinLock::ScopedLockType l (lock);
    for (auto& v : voices)
    {
        if (v.layer == nullptr) continue;
        const auto& in = v.layer->audio;
        const int last = in.getNumSamples() - 1;
        const float* srcL = in.getReadPointer (0);
        const float* srcR = in.getReadPointer (in.getNumChannels() > 1 ? 1 : 0);
        auto& bus = out[(size_t) v.pad];
        float* dstL = bus.getWritePointer (0);
        float* dstR = bus.getWritePointer (1);

        // Interpolación cúbica Hermite
        const auto read = [last] (const float* s, int i, float t)
        {
            const float y0 = s[juce::jlimit (0, last, i - 1)], y1 = s[juce::jlimit (0, last, i)],
                        y2 = s[juce::jlimit (0, last, i + 1)], y3 = s[juce::jlimit (0, last, i + 2)];
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3,
                        c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        };

        for (int n = 0; n < num; ++n)
        {
            if (v.pos < v.first || v.pos > v.last) { v.layer.reset(); break; }
            if (v.releasing) { v.env -= v.releaseStep; if (v.env <= 0.0f) { v.layer.reset(); break; } }
            else
            {
                v.env = juce::jmin (1.0f, v.env + v.attackStep);
                // El release actúa como desvanecimiento antes del punto final
                if (std::abs ((v.inc > 0 ? v.last : v.first) - v.pos) <= std::abs (v.inc) / v.releaseStep)
                    v.releasing = true;
            }
            const int i = (int) v.pos;
            const float t = (float) (v.pos - i);
            dstL[n] += read (srcL, i, t) * v.gainL * v.env;
            dstR[n] += read (srcR, i, t) * v.gainR * v.env;
            v.pos += v.inc;
        }
    }
}
}
