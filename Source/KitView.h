#pragma once
#include <BinaryData.h>
#include "PluginProcessor.h"

// Batería 2.5D sobre la imagen de referencia: platillos que oscilan, parches, pedales y baquetas.
class KitView : public juce::Component, private juce::Timer
{
public:
    explicit KitView (GospelProcessor& p) : proc (p)
    {
        image = juce::ImageCache::getFromMemory (BinaryData::kit_jpg, BinaryData::kit_jpgSize);
        for (int i = 0; i < gdj::numPads; ++i) seen[(size_t) i] = proc.hits[(size_t) i];
        startTimerHz (60);
    }

    std::function<void (int)> onPadClicked;

    int padAt (juce::Point<float> pt) const
    {
        using namespace gdj;
        // De delante hacia atrás; el centro del Ride es la campana
        const int order[] = { RideBell, HatClosed, ElectroPad, Snare, FloorTom, Splash1, Splash2, Splash3,
                              China, Crash3, Ride, Crash1, Crash2, Tom1, Tom2, Kick };
        for (int pad : order)
        {
            const auto s = spot (pad);
            const float dx = (pt.x - s.x) / s.rx, dy = (pt.y - s.y) / s.ry;
            if (dx * dx + dy * dy <= 1.0f) return pad;
        }
        return -1;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int pad = padAt (e.position);
        if (pad < 0) return;
        const auto s = spot (pad);
        // Más fuerte cuanto más cerca del centro
        const float d = juce::jmin (1.0f, std::abs (e.position.x - s.x) / s.rx);
        proc.trigger (pad, 1.0f - 0.5f * d);
        if (onPadClicked) onPadClicked (pad);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace gdj;
        g.drawImageAt (image, 0, 0);
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

        // Platillos: inclinación amortiguada según la velocity
        const std::pair<int, int> cymbals[] = { {Crash1,-1}, {Crash2,-1}, {Splash1,-1}, {Splash2,-1}, {Splash3,-1},
                                                {Ride,RideBell}, {Crash3,-1}, {China,-1}, {HatClosed,HatOpen} };
        for (auto [a, b] : cymbals)
        {
            int pad = a;
            if (b >= 0 && when[(size_t) b] > when[(size_t) a]) pad = b;
            const float t = (float) (now - when[(size_t) pad]);
            const float amp = vel[(size_t) pad] * std::exp (-2.2f * t);
            float lift = 0.0f;
            if (a == HatClosed && when[HatOpen] > juce::jmax (when[HatClosed], when[HatPedal])) lift = -10.0f;
            if ((t > 2.5f || amp < 0.01f) && lift == 0.0f) continue;

            const auto s = spot (a);
            juce::Path clip;
            clip.addEllipse (s.x - s.rx, s.y - s.ry, s.rx * 2, s.ry * 2);
            juce::Graphics::ScopedSaveState state (g);
            auto transform = juce::AffineTransform::rotation (0.11f * amp * std::sin (t * 22.0f), s.x, s.y)
                                 .translated (0.0f, lift + 4.0f * amp * std::sin (t * 31.0f));
            clip.applyTransform (transform);
            g.reduceClipRegion (clip);
            g.drawImageTransformed (image, transform);
        }

        // Parches y golpe: destello y onda
        for (int pad = 0; pad < numPads; ++pad)
        {
            const float t = (float) (now - when[(size_t) pad]);
            if (t > 0.25f) continue;
            const auto s = spot (pad);
            const float k = 1.0f - t / 0.25f, grow = 0.6f + t * 2.0f;
            g.setColour (juce::Colours::red.withAlpha (0.75f * k * vel[(size_t) pad]));
            g.drawEllipse (s.x - s.rx * grow, s.y - s.ry * grow, s.rx * grow * 2, s.ry * grow * 2, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.18f * k));
            g.fillEllipse (s.x - s.rx * 0.6f, s.y - s.ry * 0.6f, s.rx * 1.2f, s.ry * 1.2f);
        }

        // Maza del bombo y pedal de hi-hat
        const float kt = (float) (now - when[Kick]);
        const float press = kt < 0.12f ? std::sin (kt / 0.12f * juce::MathConstants<float>::pi) : 0.0f;
        if (press > 0.0f)
        {
            g.setColour (juce::Colour (0xffe8e8e8));
            g.fillEllipse (608.0f, 418.0f - 22.0f * press, 26.0f, 26.0f);
            g.setColour (juce::Colours::red.withAlpha (0.5f * press));
            g.fillEllipse (585.0f, 515.0f, 75.0f, 55.0f);
        }
        if (now - when[HatPedal] < 0.12)
        {
            g.setColour (juce::Colours::red.withAlpha (0.5f));
            g.fillEllipse (262.0f, 515.0f, 75.0f, 55.0f);
        }

        for (int hand = 0; hand < 2; ++hand) drawStick (g, sticks[(size_t) hand], hand, now);
    }

private:
    struct Spot { float x, y, rx, ry; };
    static Spot spot (int pad)
    {
        static const Spot spots[gdj::numPads] = {
            {620,470,105,75}, {472,262,98,26}, {472,283,100,20}, {520,171,72,26}, {688,178,75,26}, {842,278,112,34},
            {277,216,104,16}, {300,545,45,30}, {277,206,104,16},
            {267,95,116,31}, {438,42,115,30}, {918,130,106,36},
            {785,66,120,45}, {785,58,32,15},
            {595,74,62,17}, {492,108,56,16}, {620,116,55,15},
            {985,178,75,34}, {118,330,70,20}, {118,330,70,20}, {118,272,90,28} };
        return spots[pad];
    }

    struct Stick { juce::Point<float> rest, target, pos; double start; };

    // Baqueta de madera: cuerpo cónico, cuello y punta ovalada; gira desde la mano
    void drawStick (juce::Graphics& g, const Stick& s, int hand, double now)
    {
        const float t = (float) (now - s.start);
        const float lift = (t >= 0.0f && t < 0.18f) ? std::sin (t / 0.18f * juce::MathConstants<float>::pi) : 0.0f;
        const float side = hand == 0 ? -1.0f : 1.0f;
        const juce::Point<float> contact = s.pos;
        const juce::Point<float> grip = contact + juce::Point<float> (side * 78.0f, 62.0f);
        const auto swing = juce::AffineTransform::rotation (-side * 0.55f * lift, grip.x, grip.y);
        const auto tip = contact.transformedBy (swing);
        const auto dir = (grip - tip) / juce::jmax (1.0f, grip.getDistanceFrom (tip));
        const juce::Point<float> normal (-dir.y, dir.x);
        const auto at = [&] (float along, float half) { return tip + dir * along + normal * half; };

        juce::Path stick;
        stick.startNewSubPath (at (7.0f, 1.9f));
        stick.lineTo (at (34.0f, 3.4f));
        stick.lineTo (at (130.0f, 4.4f));
        stick.quadraticTo (at (137.0f, 0.0f), at (130.0f, -4.4f));
        stick.lineTo (at (34.0f, -3.4f));
        stick.lineTo (at (7.0f, -1.9f));
        stick.closeSubPath();
        juce::Path bead;
        bead.addEllipse (-6.0f, -3.8f, 12.0f, 7.6f);
        bead.applyTransform (juce::AffineTransform::rotation (std::atan2 (dir.y, dir.x))
                                 .translated (at (3.0f, 0.0f).x, at (3.0f, 0.0f).y));

        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillPath (stick, juce::AffineTransform::translation (5.0f, 9.0f));
        const auto a = at (70.0f, 5.0f), b = at (70.0f, -5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6d9a6), a.x, a.y,
                                                 juce::Colour (0xff8a5a2b), b.x, b.y, false));
        g.fillPath (stick);
        g.fillPath (bead);
        g.setColour (juce::Colour (0xff4a2e14).withAlpha (0.8f));
        g.strokePath (stick, juce::PathStrokeType (0.8f));
        g.strokePath (bead, juce::PathStrokeType (0.8f));
    }

    void timerCallback() override
    {
        using namespace gdj;
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        for (int i = 0; i < numPads; ++i)
        {
            const int h = proc.hits[(size_t) i];
            if (h == seen[(size_t) i]) continue;
            seen[(size_t) i] = h;
            when[(size_t) i] = now;
            vel[(size_t) i] = proc.lastVelocity[(size_t) i];
            if (i == Kick || i == HatPedal) continue;
            // Golpe repetido en la misma pieza: izquierda, derecha, izquierda...
            const bool repeat = i == lastPad && now - lastTime < 0.45;
            int hand = repeat ? 1 - lastHand : 0;
            if (! repeat && now - sticks[0].start < 0.03) hand = 1;   // dos piezas a la vez
            lastPad = i; lastHand = hand; lastTime = now;
            const auto s = spot (i);
            sticks[(size_t) hand].target = { s.x + (hand == 0 ? -12.0f : 12.0f), s.y };
            sticks[(size_t) hand].start = now;
        }
        for (auto& s : sticks)
        {
            if (now - s.start > 0.7) s.target = s.rest;
            s.pos += (s.target - s.pos) * 0.6f;
        }
        repaint();
    }

    GospelProcessor& proc;
    juce::Image image;
    std::array<int, gdj::numPads> seen {};
    std::array<double, gdj::numPads> when {};
    std::array<float, gdj::numPads> vel {};
    std::array<Stick, 2> sticks { Stick { {495,235}, {495,235}, {495,235}, -10.0 },
                                  Stick { {590,235}, {590,235}, {590,235}, -10.0 } };
    int lastPad = -1, lastHand = 0;
    double lastTime = -10.0;
};
