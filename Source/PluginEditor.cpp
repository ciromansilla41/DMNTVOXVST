#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
    constexpr float designW = 1402.0f, designH = 1122.0f;

    const juce::Colour red      (0xffff1f1f);
    const juce::Colour redHot   (0xffff4545);
    const juce::Colour redDark  (0xff3a0808);
    const juce::Colour panelTop (0xff170606);
    const juce::Colour panelBot (0xff080202);

    juce::Font uiFont (float h, int style = juce::Font::plain)
    {
        return juce::Font ("Bahnschrift", h, style);
    }

    juce::String formatValue (const char* unit, double v)
    {
        const juce::String u (unit);
        if (u == "%")  return juce::String (juce::roundToInt (v * 100.0)) + " %";
        if (u == "ms") return (v < 10.0 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms";
        if (u == "Hz") return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz" : (v < 10.0 ? juce::String (v, 2) : juce::String (juce::roundToInt (v))) + " Hz";
        if (u == "dB") return juce::String (v, 1) + " dB";
        if (u == "st") return juce::String (v, 1) + " st";
        if (u == ":1") return juce::String (v, 1) + ":1";
        return juce::String (v, 2);
    }

    void neonBorder (juce::Graphics& g, juce::Rectangle<float> r, float radius, float thick)
    {
        g.setColour (red.withAlpha (0.07f)); g.drawRoundedRectangle (r, radius, thick + 10.0f);
        g.setColour (red.withAlpha (0.16f)); g.drawRoundedRectangle (r, radius, thick + 5.0f);
        g.setColour (red);                   g.drawRoundedRectangle (r, radius, thick);
    }

    void panelFill (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        g.setGradientFill (juce::ColourGradient (panelTop, 0.0f, r.getY(), panelBot, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
    }

    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 20.0f)
    {
        panelFill (g, r, radius);
        neonBorder (g, r, radius, 2.0f);
    }

    void insetBox (juce::Graphics& g, juce::Rectangle<float> r, float radius = 10.0f)
    {
        g.setColour (juce::Colour (0xff0b0404));
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colour (0xff4a0d0d));
        g.drawRoundedRectangle (r, radius, 1.2f);
    }
}

// ============================================================================ LookAndFeel
class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxLookAndFeel()
    {
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff120505));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffb01010));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (21.0f); }
    juce::Font getPopupMenuFont() override { return uiFont (20.0f); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override
    {
        const float r  = (float) juce::jmin (width, height) * 0.5f;
        const float cx = (float) x + (float) width * 0.5f;
        const float cy = (float) y + (float) height * 0.5f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const float arcR = r - 5.0f;

        juce::Path track;
        track.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (redDark);
        g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, angle, true);
        g.setColour (red.withAlpha (0.25f));
        g.strokePath (val, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (red);
        g.strokePath (val, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r * 0.70f;
        g.setColour (juce::Colours::black);
        g.fillEllipse (cx - br - 2.0f, cy - br - 2.0f, (br + 2.0f) * 2.0f, (br + 2.0f) * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55555a), cx, cy - br,
                                                 juce::Colour (0xff0a0a0c), cx, cy + br, false));
        g.fillEllipse (cx - br, cy - br, br * 2.0f, br * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawEllipse (cx - br + 1.0f, cy - br + 1.0f, br * 2.0f - 2.0f, br * 2.0f - 2.0f, 1.2f);
        const float ir = br * 0.72f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1c20), cx, cy - ir,
                                                 juce::Colour (0xff050506), cx, cy + ir, false));
        g.fillEllipse (cx - ir, cy - ir, ir * 2.0f, ir * 2.0f);

        juce::Path p;
        p.addRoundedRectangle (-1.8f, -br + 3.0f, 3.6f, br * 0.36f, 1.8f);
        g.setColour (redHot);
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (cx, cy));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        const auto id = b.getComponentID();
        const bool on = b.getToggleState();
        auto area = b.getLocalBounds().toFloat();

        auto led = [&] (juce::Point<float> c, float rad)
        {
            if (on)
            {
                g.setColour (red.withAlpha (0.30f)); g.fillEllipse (c.x - rad * 1.9f, c.y - rad * 1.9f, rad * 3.8f, rad * 3.8f);
                g.setColour (red.withAlpha (0.35f)); g.fillEllipse (c.x - rad * 1.4f, c.y - rad * 1.4f, rad * 2.8f, rad * 2.8f);
            }
            g.setGradientFill (juce::ColourGradient (on ? juce::Colour (0xffff7a7a) : juce::Colour (0xff4a1c1c), c.x, c.y - rad,
                                                     on ? juce::Colour (0xffc40000) : juce::Colour (0xff1a0707), c.x, c.y + rad, false));
            g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.8f));
            g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.5f);
        };

        if (id == "led")
        {
            led (area.getCentre(), juce::jmin (area.getWidth(), area.getHeight()) * 0.30f);
        }
        else if (id == "pill")
        {
            insetBox (g, area.reduced (1.0f), 12.0f);
            if (on) { g.setColour (red.withAlpha (0.6f)); g.drawRoundedRectangle (area.reduced (1.0f), 12.0f, 1.5f); }
            led ({ area.getX() + 26.0f, area.getCentreY() }, 8.0f);
            g.setColour (on ? juce::Colour (0xffff5252) : juce::Colour (0xff8a4a4a));
            g.setFont (uiFont (21.0f));
            g.drawText (b.getButtonText(), area.withTrimmedLeft (46.0f), juce::Justification::centredLeft);
        }
        else // "tab" | "mode"
        {
            const bool tab = (id == "tab");
            const float rad = tab ? 8.0f : 7.0f;
            auto r = area.reduced (1.5f);
            if (on)
            {
                g.setColour (red.withAlpha (0.20f)); g.fillRoundedRectangle (r.expanded (3.0f), rad + 3.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe01414), 0.0f, r.getY(), juce::Colour (0xff7d0404), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, rad);
                g.setColour (redHot); g.drawRoundedRectangle (r, rad, 1.6f);
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a0a0a), 0.0f, r.getY(), juce::Colour (0xff0a0303), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, rad);
                g.setColour (highlighted ? juce::Colour (0xff7a1c1c) : juce::Colour (0xff3d1111));
                g.drawRoundedRectangle (r, rad, 1.4f);
            }
            g.setColour (on ? juce::Colours::white : juce::Colour (0xffd9cfcf));
            g.setFont (uiFont (tab ? 22.0f : 22.0f, juce::Font::plain));
            g.drawText (b.getButtonText(), r, juce::Justification::centred);
        }
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
        const bool en = box.isEnabled();
        g.setColour (juce::Colour (0xff0d0505)); g.fillRoundedRectangle (r, 9.0f);
        g.setColour (en ? juce::Colour (0xff8a1414) : juce::Colour (0xff3a1212)); g.drawRoundedRectangle (r, 9.0f, 1.5f);
        juce::Path arrow;
        const float ax = (float) w - 24.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 7.0f, ay - 3.5f, ax + 7.0f, ay - 3.5f, ax, ay + 5.0f);
        g.setColour (en ? juce::Colours::white : juce::Colour (0xff6a4a4a));
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (12, 1, box.getWidth() - 40, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
};

// ============================================================================ Botones con icono
class IconButton : public juce::Button
{
public:
    enum Type { Gear, Save, Load };
    explicit IconButton (Type t) : juce::Button ("icon"), type (t) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        g.setGradientFill (juce::ColourGradient (down ? juce::Colour (0xff3a0a0a) : juce::Colour (0xff1c0a0a), 0.0f, r.getY(),
                                                 juce::Colour (0xff080303), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (over ? redHot : juce::Colour (0xff8a1414));
        g.drawRoundedRectangle (r, 9.0f, 1.6f);

        const auto c = r.getCentre();
        g.setColour (juce::Colours::white);
        if (type == Gear)
        {
            g.drawEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f, 3.0f);
            for (int i = 0; i < 8; ++i)
            {
                juce::Path t; t.addRoundedRectangle (-2.5f, -13.0f, 5.0f, 6.0f, 1.2f);
                g.fillPath (t, juce::AffineTransform::rotation (juce::MathConstants<float>::twoPi * (float) i / 8.0f).translated (c.x, c.y));
            }
        }
        else if (type == Save)
        {
            juce::Path p; p.addRoundedRectangle (c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f, 2.5f);
            g.strokePath (p, juce::PathStrokeType (2.2f));
            g.fillRect (c.x - 6.0f, c.y - 11.0f, 12.0f, 7.0f);
            g.fillRect (c.x - 7.0f, c.y + 2.0f, 14.0f, 9.0f);
        }
        else
        {
            juce::Path p;
            p.startNewSubPath (c.x - 12.0f, c.y - 9.0f); p.lineTo (c.x - 3.0f, c.y - 9.0f); p.lineTo (c.x + 1.0f, c.y - 5.0f);
            p.lineTo (c.x + 12.0f, c.y - 5.0f); p.lineTo (c.x + 12.0f, c.y + 10.0f); p.lineTo (c.x - 12.0f, c.y + 10.0f); p.closeSubPath();
            g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered));
        }
    }
private:
    Type type;
};

// ============================================================================ Contenido
class VoxContent : public juce::Component, private juce::Timer
{
public:
    explicit VoxContent (VoxDmntProcessor& p) : proc (p)
    {
        setLookAndFeel (&laf);
        setSize ((int) designW, (int) designH);

        logoBig   = juce::ImageCache::getFromMemory (BinaryData::logo_big_jpg,   BinaryData::logo_big_jpgSize);
        logoSmall = juce::ImageCache::getFromMemory (BinaryData::logo_small_jpg, BinaryData::logo_small_jpgSize);

        buildLayout();

        for (int i = 0; i < vp::NUM_PARAMS; ++i)
        {
            const vp::Def& d = vp::defs[i];
            const juce::String id (d.id);

            switch (d.kind)
            {
                case vp::Knob:
                case vp::Stepped:
                {
                    auto& s = knobs[i];
                    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
                    s.setMouseDragSensitivity (220);
                    addAndMakeVisible (s);
                    sliderAtt[i] = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id, s);
                    if (auto* param = proc.apvts.getParameter (id))
                        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
                    if (d.choices != nullptr)
                        labels[i] = juce::StringArray::fromTokens (d.choices, "|", "");
                    break;
                }
                case vp::Toggle:
                    toggles[i].setComponentID (i == vp::LIM_ON ? "pill" : "led");
                    if (i == vp::LIM_ON) toggles[i].setButtonText ("LIMITER");
                    addAndMakeVisible (toggles[i]);
                    buttonAtt[i] = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id, toggles[i]);
                    break;
                case vp::Choice:
                    combos[i].addItemList (juce::StringArray::fromTokens (d.choices, "|", ""), 1);
                    addAndMakeVisible (combos[i]);
                    comboAtt[i] = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, id, combos[i]);
                    break;
                case vp::Radio:
                    combos[i].addItemList (juce::StringArray::fromTokens (d.choices, "|", ""), 1);
                    comboAtt[i] = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, id, combos[i]);
                    break;
            }
        }

        // botones de modo (radio) ligados al parametro MODE
        const char* modeNames[3] = { "CLASSIC", "AUTO", "CHROMA" };
        for (int i = 0; i < 3; ++i)
        {
            modeBtn[i].setComponentID ("mode");
            modeBtn[i].setButtonText (modeNames[i]);
            modeBtn[i].setRadioGroupId (1001);
            modeBtn[i].onClick = [this, i] { if (modeBtn[i].getToggleState()) combos[vp::MODE].setSelectedItemIndex (i, juce::sendNotificationSync); };
            addAndMakeVisible (modeBtn[i]);
        }
        combos[vp::MODE].onChange = [this] { syncMode(); };
        syncMode();

        // pestanas: cambian la pagina del panel izquierdo
        const char* tabNames[4] = { "AUTOTUNE", "CLEAN", "EQ", "DYNAMICS" };
        for (int i = 0; i < 4; ++i)
        {
            tabs[i].setComponentID ("tab");
            tabs[i].setButtonText (tabNames[i]);
            tabs[i].setRadioGroupId (1002);
            tabs[i].onClick = [this, i] { if (tabs[i].getToggleState()) setPage (i); };
            addAndMakeVisible (tabs[i]);
        }
        tabs[0].setToggleState (true, juce::dontSendNotification);

        // presets
        for (int i = 0; i < vp::numPresets; ++i)
            presetBox.addItem (vp::presets[i].name, i + 1);
        presetBox.setSelectedId (1, juce::dontSendNotification);
        presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0) proc.applyPreset (id - 1); };
        addAndMakeVisible (presetBox);

        gearBtn.onClick = [this] { showSettingsMenu(); };
        saveBtn.onClick = [this] { savePreset(); };
        loadBtn.onClick = [this] { loadPreset(); };
        addAndMakeVisible (gearBtn); addAndMakeVisible (saveBtn); addAndMakeVisible (loadBtn);

        for (auto& v : histDet) v = -1.0f;
        for (auto& v : histOut) v = -1.0f;
        setPage (0);
        resized();   // el contenedor ya tiene su tamano final: hay que colocar los controles a mano
        startTimerHz (30);
    }

    ~VoxContent() override { setLookAndFeel (nullptr); }

    void resized() override
    {
        for (int i = 0; i < vp::NUM_PARAMS; ++i)
        {
            if (vp::defs[i].kind == vp::Knob || vp::defs[i].kind == vp::Stepped)
                knobs[i].setBounds (knobRect[i].toNearestInt());
            else if (vp::defs[i].kind == vp::Toggle)
                toggles[i].setBounds (toggleRect[i]);
            else if (vp::defs[i].kind == vp::Choice)
                combos[i].setBounds (comboRect[i]);
        }
        for (int i = 0; i < 3; ++i) modeBtn[i].setBounds (63, 355 + i * 53, 132, 44);
        const juce::Rectangle<int> tabRects[4] = { { 357, 42, 150, 48 }, { 519, 42, 150, 48 }, { 681, 42, 150, 48 }, { 843, 42, 150, 48 } };
        for (int i = 0; i < 4; ++i) tabs[i].setBounds (tabRects[i]);
        gearBtn.setBounds (1050, 44, 44, 44);
        presetBox.setBounds (1115, 44, 155, 44);
        saveBtn.setBounds (1283, 44, 44, 44);
        loadBtn.setBounds (1330, 44, 44, 44);
    }

    void paint (juce::Graphics& g) override
    {
        // fondo
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0202), 0.0f, 0.0f, juce::Colour (0xff030000), 0.0f, designH, false));
        g.fillAll();
        neonBorder (g, juce::Rectangle<float> (6.0f, 6.0f, designW - 12.0f, designH - 12.0f), 30.0f, 3.0f);

        // barra superior
        drawPanel (g, { 20.0f, 18.0f, 1362.0f, 104.0f }, 24.0f);
        g.drawImage (logoSmall, 36, 22, 264, 100, 0, 0, logoSmall.getWidth(), logoSmall.getHeight());

        // onda
        drawPanel (g, { 28.0f, 128.0f, 1347.0f, 108.0f }, 22.0f);
        paintWave (g, waveRect);

        // paneles
        drawPanel (g, { 28.0f, 246.0f, 892.0f, 478.0f }, 24.0f);
        for (int i = 0; i < 4; ++i) drawPanel (g, rightPanel[i], 22.0f);
        const char* pageTitles[4] = { "AUTOTUNE", "CLEAN", "EQ + AIR", "DYNAMICS" };
        panelTitle (g, { 46.0f, 254.0f, 850.0f, 36.0f }, pageTitles[page], { 77.0f, 272.0f });
        const char* titles[4] = { "DOUBLER", "CHORUS", "DELAY", "REVERB" };
        for (int i = 0; i < 4; ++i)
            panelTitle (g, { rightPanel[i].getX() + 14.0f, rightPanel[i].getY() + 8.0f, rightPanel[i].getWidth() - 28.0f, 34.0f },
                        titles[i], { rightPanel[i].getX() + 30.0f, rightPanel[i].getY() + 25.0f });

        if (page == 0)
        {
            // MODE / KEY / SCALE
            insetBox (g, { 50.0f, 312.0f, 160.0f, 200.0f }, 12.0f);
            insetBox (g, { 218.0f, 312.0f, 164.0f, 200.0f }, 12.0f);
            g.setColour (juce::Colours::white);
            g.setFont (uiFont (22.0f));
            g.drawText ("MODE",  50, 318, 160, 28, juce::Justification::centred);
            g.drawText ("KEY",   218, 318, 164, 28, juce::Justification::centred);
            g.drawText ("SCALE", 218, 419, 164, 28, juce::Justification::centred);

            // grafico de tono
            paintGraph (g, graphRect);

            // fila de perillas del autotune
            insetBox (g, { 45.0f, 528.0f, 860.0f, 186.0f }, 14.0f);
        }
        else
        {
            for (const auto& gr : pageGroups[page])
            {
                insetBox (g, gr.r, 14.0f);
                g.setColour (juce::Colours::white);
                g.setFont (uiFont (23.0f, juce::Font::bold | juce::Font::italic));
                g.drawText (gr.title, gr.r.withHeight (44.0f).withTrimmedLeft (gr.on >= 0 ? 52.0f : 18.0f), juce::Justification::centredLeft);
                g.setColour (juce::Colour (0xff3a0e0e));
                g.fillRect (gr.r.getX() + 12.0f, gr.r.getY() + 44.0f, gr.r.getWidth() - 24.0f, 1.0f);
            }
        }

        // nombres y valores de las perillas
        g.setFont (uiFont (19.0f));
        for (int i = 0; i < vp::NUM_PARAMS; ++i)
        {
            if (vp::defs[i].kind != vp::Knob && vp::defs[i].kind != vp::Stepped) continue;
            if (! knobs[i].isVisible()) continue;
            g.setColour (juce::Colours::white);
            g.setFont (uiFont (vp::defs[i].kind == vp::Knob && i >= vp::IN_GAIN && i <= vp::MIX ? 22.0f : 19.0f));
            g.drawText (juce::String (vp::defs[i].name).toUpperCase(), nameRect[i], juce::Justification::centred);
            paintValue (g, i);
        }

        // arte inferior
        {
            const juce::Rectangle<float> art (28.0f, 742.0f, 912.0f, 258.0f);
            panelFill (g, art, 22.0f);
            juce::Path clip; clip.addRoundedRectangle (art.reduced (3.0f), 19.0f);
            g.saveState();
            g.reduceClipRegion (clip);
            g.drawImage (logoBig, 40, 750, 892, 242, 0, 0, logoBig.getWidth(), logoBig.getHeight());
            g.restoreState();
            neonBorder (g, art, 22.0f, 2.0f);
        }

        // barra inferior
        drawPanel (g, { 28.0f, 1020.0f, 1347.0f, 80.0f }, 22.0f);
        g.setColour (juce::Colours::white);
        g.setFont (uiFont (23.0f));
        g.drawText ("INPUT",  72, 1030, 100, 40, juce::Justification::centredLeft);
        g.drawText ("OUTPUT", 400, 1028, 110, 40, juce::Justification::centredLeft);
        g.drawText ("MIX",    745, 1028, 70, 40, juce::Justification::centredLeft);
    }

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    // ------------------------------------------------------------ geometria (en unidades de diseno)
    void buildLayout()
    {
        for (int& p : pageOf) p = -1;

        // ---- pagina 0: autotune
        const float atX[4] = { 193.0f, 405.0f, 603.0f, 797.0f };
        const int atP[4] = { vp::RETUNE, vp::FLEX, vp::HUMAN, vp::SHIFT };
        for (int k = 0; k < 4; ++k)
        {
            placeKnob (atP[k], atX[k], 622.0f, 116.0f, { atX[k] - 100.0f, 540.0f, 200.0f, 26.0f },
                       { atX[k] - 58.0f, 678.0f, 116.0f, 34.0f });
            pageOf[atP[k]] = 0;
        }
        toggleRect[vp::AT_ON] = { 28 + 35 - 14, 272 - 14, 28, 28 };
        comboRect[vp::KEY]   = { 229, 353, 136, 48 };
        comboRect[vp::SCALE] = { 229, 455, 136, 48 };
        pageOf[vp::AT_ON] = pageOf[vp::KEY] = pageOf[vp::SCALE] = 0;

        // ---- paginas 1..3: grupos de perillas
        auto group = [this] (int pg, const char* title, int onParam, juce::Rectangle<float> r, std::vector<int> ks)
        {
            pageGroups[pg].push_back ({ title, onParam, r, ks });
            if (onParam >= 0)
            {
                toggleRect[onParam] = { (int) r.getX() + 12, (int) r.getY() + 8, 28, 28 };
                pageOf[onParam] = pg;
            }
            const float bodyY = r.getY() + 46.0f, bodyH = r.getHeight() - 46.0f;
            const float slot = r.getWidth() / (float) ks.size();
            const float d = juce::jmin (104.0f, bodyH - 70.0f, slot - 28.0f);
            const float contentH = d + 4.0f + 26.0f + 4.0f + 32.0f;
            const float top = bodyY + (bodyH - contentH) * 0.5f;
            for (size_t k = 0; k < ks.size(); ++k)
            {
                const float cx = r.getX() + slot * ((float) k + 0.5f);
                placeKnob (ks[k], cx, top + d * 0.5f, d,
                           { cx - slot * 0.5f + 4.0f, top + d + 4.0f, slot - 8.0f, 26.0f },
                           { cx - 54.0f, top + d + 34.0f, 108.0f, 32.0f });
                pageOf[ks[k]] = pg;
            }
        };
        group (1, "NOISE REMOVER", vp::NR_ON, { 46.0f, 300.0f, 276.0f, 412.0f }, { vp::NR_AMT, vp::NR_SENS });
        group (1, "R-VOX",         vp::RV_ON, { 336.0f, 300.0f, 276.0f, 412.0f }, { vp::RV_COMP, vp::RV_GATE });
        group (1, "DE-ESSER",      vp::DS_ON, { 626.0f, 300.0f, 276.0f, 412.0f }, { vp::DS_FREQ, vp::DS_AMT });
        group (2, "EQ",            vp::EQ_ON, { 46.0f, 300.0f, 566.0f, 412.0f }, { vp::EQ_HPF, vp::EQ_LOW, vp::EQ_MUD, vp::EQ_PRES });
        group (2, "AIR / FRESH",   vp::AIR_ON, { 626.0f, 300.0f, 276.0f, 412.0f }, { vp::AIR_AMT, vp::AIR_FRESH });
        group (3, "COMPRESSOR",    vp::COMP_ON, { 46.0f, 300.0f, 856.0f, 204.0f }, { vp::COMP_THR, vp::COMP_RATIO, vp::COMP_ATK, vp::COMP_REL, vp::COMP_GAIN, vp::COMP_MIX });
        group (3, "LIMITER",       -1,          { 46.0f, 512.0f, 856.0f, 202.0f }, { vp::LIM_GAIN, vp::LIM_CEIL });

        // ---- columna derecha
        const float py[4] = { 246.0f, 452.0f, 650.0f, 842.0f }, ph[4] = { 198.0f, 190.0f, 184.0f, 170.0f };
        const int pp[4][3] = { { vp::DBL_SPREAD, vp::DBL_WIDTH, vp::DBL_MIX }, { vp::CHO_RATE, vp::CHO_DEPTH, vp::CHO_MIX },
                               { vp::DLY_TIME, vp::DLY_FB, vp::DLY_MIX }, { vp::VERB_SIZE, vp::VERB_DAMP, vp::VERB_MIX } };
        const int onP[4] = { vp::DBL_ON, vp::CHO_ON, vp::DLY_ON, vp::VERB_ON };
        const float cx[3] = { 1037.0f, 1167.0f, 1293.0f };
        for (int m = 0; m < 4; ++m)
        {
            rightPanel[m] = { 948.0f, py[m], 424.0f, ph[m] };
            toggleRect[onP[m]] = { 948 + 16, (int) py[m] + 11, 28, 28 };
            for (int k = 0; k < 3; ++k)
                placeKnob (pp[m][k], cx[k], py[m] + 0.50f * ph[m], m == 3 ? 76.0f : 82.0f,
                           { cx[k] - 62.0f, py[m] + 0.76f * ph[m] - 13.0f, 124.0f, 26.0f },
                           { cx[k] - 52.0f, py[m] + 0.88f * ph[m] - 13.0f, 104.0f, 26.0f });
        }

        // ---- barra inferior
        placeKnob (vp::IN_GAIN,  188.0f, 1050.0f, 70.0f, juce::Rectangle<float>(), { 228.0f, 1032.0f, 102.0f, 36.0f });
        placeKnob (vp::OUT_GAIN, 519.0f, 1049.0f, 70.0f, juce::Rectangle<float>(), { 560.0f, 1031.0f, 102.0f, 36.0f });
        placeKnob (vp::MIX,      826.0f, 1049.0f, 70.0f, juce::Rectangle<float>(), { 882.0f, 1031.0f, 88.0f, 36.0f });
        nameRect[vp::IN_GAIN] = nameRect[vp::OUT_GAIN] = nameRect[vp::MIX] = {};   // se dibujan a la izquierda
        toggleRect[vp::LIM_ON] = { 1167, 1038, 141, 42 };

        graphRect = { 394.0f, 313.0f, 508.0f, 194.0f };
        waveRect  = { 42.0f, 138.0f, 1320.0f, 88.0f };
    }

    void setPage (int p)
    {
        page = juce::jlimit (0, 3, p);
        for (int i = 0; i < vp::NUM_PARAMS; ++i)
        {
            const bool vis = pageOf[i] < 0 || pageOf[i] == page;
            switch (vp::defs[i].kind)
            {
                case vp::Knob: case vp::Stepped: knobs[i].setVisible (vis); break;
                case vp::Toggle:                 toggles[i].setVisible (vis); break;
                case vp::Choice:                 combos[i].setVisible (vis); break;
                case vp::Radio:                  break;
            }
        }
        for (int i = 0; i < 3; ++i) modeBtn[i].setVisible (page == 0);
        repaint();
    }

    void placeKnob (int param, float cx, float cy, float d, juce::Rectangle<float> name, juce::Rectangle<float> value)
    {
        knobRect[param]  = { cx - d * 0.5f, cy - d * 0.5f, d, d };
        nameRect[param]  = name;
        valueRect[param] = value;
    }

    // ------------------------------------------------------------ dibujo
    void panelTitle (juce::Graphics& g, juce::Rectangle<float> bar, const char* title, juce::Point<float>)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d0808), 0.0f, bar.getY(), juce::Colour (0xff0b0303), 0.0f, bar.getBottom(), false));
        g.fillRoundedRectangle (bar, 12.0f);
        g.setColour (juce::Colour (0xff5a1010));
        g.drawRoundedRectangle (bar, 12.0f, 1.2f);
        g.setColour (juce::Colours::white);
        g.setFont (uiFont (bar.getHeight() > 35.0f ? 31.0f : 30.0f, juce::Font::bold | juce::Font::italic));
        g.drawText (title, bar.withTrimmedLeft (50.0f), juce::Justification::centredLeft);
    }

    void paintValue (juce::Graphics& g, int i)
    {
        insetBox (g, valueRect[i], 8.0f);
        g.setColour (juce::Colours::white);
        g.setFont (uiFont (valueRect[i].getHeight() > 30.0f ? 24.0f : 21.0f));
        g.drawText (valueText (i), valueRect[i], juce::Justification::centred);
    }

    juce::String valueText (int i) const
    {
        const vp::Def& d = vp::defs[i];
        const double v = knobs[i].getValue();
        if (d.kind == vp::Stepped)
        {
            const int idx = juce::jlimit (0, juce::jmax (0, labels[i].size() - 1), (int) std::lround (v));
            return labels[i][idx];
        }
        return formatValue (d.unit, v);
    }

    void paintWave (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int pos = proc.wavePos.load (std::memory_order_acquire);
        const float colW = r.getWidth() / (float) VoxDmntProcessor::waveSize;
        const float mid = r.getCentreY();
        g.setColour (red.withAlpha (0.10f));
        g.fillRect (r.getX(), mid - 0.5f, r.getWidth(), 1.0f);
        for (int i = 0; i < VoxDmntProcessor::waveSize; ++i)
        {
            const int idx = (pos + i) % VoxDmntProcessor::waveSize;
            const float peak = proc.wave[idx].load (std::memory_order_relaxed);
            const float amp = juce::jlimit (0.0f, 1.0f, std::pow (peak, 0.6f)) * (r.getHeight() * 0.5f);
            const float x = r.getX() + (float) i * colW;
            g.setColour (red.withAlpha (0.28f));
            g.fillRect (x, mid - amp - 1.5f, juce::jmax (1.5f, colW - 0.4f), amp * 2.0f + 3.0f);
            g.setColour (redHot);
            g.fillRect (x, mid - amp, juce::jmax (1.5f, colW - 0.8f), juce::jmax (1.5f, amp * 2.0f));
        }
    }

    void paintGraph (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colour (0xff070202));
        g.fillRoundedRectangle (r, 8.0f);

        g.saveState();
        g.reduceClipRegion (r.toNearestInt());

        const float semis = 18.0f, rowH = r.getHeight() / semis;
        const float lowMidi = std::floor (graphCenter) - semis * 0.5f;

        // rejilla: un renglon por semitono, mas fuerte en cada Do
        for (int s = 0; s <= (int) semis; ++s)
        {
            const float y = r.getBottom() - (float) s * rowH;
            const int midi = (int) lowMidi + s;
            g.setColour (red.withAlpha (((midi % 12 + 12) % 12) == 0 ? 0.35f : 0.13f));
            g.fillRect (r.getX(), y - 0.5f, r.getWidth(), 1.0f);
        }
        for (int v = 1; v < 12; ++v)
        {
            g.setColour (red.withAlpha (0.12f));
            g.fillRect (r.getX() + r.getWidth() * (float) v / 12.0f - 0.5f, r.getY(), 1.0f, r.getHeight());
        }

        auto toY = [&] (float midi) { return r.getBottom() - (midi - lowMidi) * rowH; };
        auto buildPath = [&] (const float* h)
        {
            juce::Path p; bool pen = false;
            for (int i = 0; i < histN; ++i)
            {
                const float m = h[(histPos + 1 + i) % histN];
                const float x = r.getX() + r.getWidth() * (float) i / (float) (histN - 1);
                if (m < 0.0f) { pen = false; continue; }
                const float y = toY (m);
                if (! pen) { p.startNewSubPath (x, y); pen = true; } else p.lineTo (x, y);
            }
            return p;
        };

        const auto det = buildPath (histDet), out = buildPath (histOut);
        g.setColour (juce::Colour (0xffff7a7a).withAlpha (0.40f));
        g.strokePath (det, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        g.setColour (red.withAlpha (0.28f));
        g.strokePath (out, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (redHot);
        g.strokePath (out, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.restoreState();

        g.setColour (juce::Colour (0xff6a1414));
        g.drawRoundedRectangle (r, 8.0f, 1.5f);

        // nota objetivo + tonalidad detectada
        g.setColour (juce::Colours::white);
        g.setFont (uiFont (22.0f, juce::Font::bold));
        if (noteLabel.isNotEmpty())
            g.drawText (noteLabel, r.removeFromTop (30.0f).withTrimmedRight (12.0f), juce::Justification::centredRight);
        if (autoLabel.isNotEmpty())
        {
            g.setColour (juce::Colour (0xffff8a8a));
            g.setFont (uiFont (18.0f));
            g.drawText (autoLabel, (int) graphRect.getX() + 10, (int) graphRect.getY() + 4, 300, 26, juce::Justification::centredLeft);
        }
    }

    // ------------------------------------------------------------ logica
    void syncMode()
    {
        const int m = juce::jlimit (0, 2, combos[vp::MODE].getSelectedItemIndex());
        for (int i = 0; i < 3; ++i) modeBtn[i].setToggleState (i == m, juce::dontSendNotification);
        const bool manual = (m == 0);
        combos[vp::KEY].setEnabled (manual);
        combos[vp::SCALE].setEnabled (manual);
        combos[vp::KEY].setAlpha (manual ? 1.0f : 0.45f);
        combos[vp::SCALE].setAlpha (manual ? 1.0f : 0.45f);
        repaint (graphRect.toNearestInt());
    }

    void timerCallback() override
    {
        const int modeNow = combos[vp::MODE].getSelectedItemIndex();
        if (modeNow != lastMode) { lastMode = modeNow; syncMode(); }

        histPos = (histPos + 1) % histN;
        histDet[histPos] = proc.uiDetected.load();
        histOut[histPos] = proc.uiOutput.load();

        // centro vertical del grafico: promedio reciente, suavizado
        float sum = 0.0f; int cnt = 0;
        for (int i = 0; i < 40; ++i) { const float v = histOut[(histPos - i + histN) % histN]; if (v >= 0.0f) { sum += v; ++cnt; } }
        if (cnt > 0) graphCenter += ((sum / (float) cnt) - graphCenter) * 0.08f;

        const float tgt = proc.uiTarget.load();
        juce::String nl = tgt >= 0.0f ? juce::MidiMessage::getMidiNoteName ((int) std::lround (tgt), true, true, 5) : juce::String();
        juce::String al;
        if (combos[vp::MODE].getSelectedItemIndex() == 1)
        {
            const int k = proc.uiAutoKey.load();
            static const char* names[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
            al = k >= 0 ? juce::String ("AUTO: ") + names[k] + (proc.uiAutoScale.load() == 0 ? " MAJOR" : " MINOR") : juce::String ("AUTO: LISTENING...");
        }
        noteLabel = nl; autoLabel = al;

        if (page == 0) repaint (graphRect.toNearestInt());
        repaint (waveRect.toNearestInt());
        for (int i = 0; i < vp::NUM_PARAMS; ++i)
            if ((vp::defs[i].kind == vp::Knob || vp::defs[i].kind == vp::Stepped) && knobs[i].isVisible())
            {
                const juce::String t = valueText (i);
                if (t != lastText[i]) { lastText[i] = t; repaint (valueRect[i].toNearestInt()); }
            }
    }

    juce::File presetDir() const
    {
        auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VOX DMNT");
        d.createDirectory();
        return d;
    }

    void savePreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save preset", presetDir().getChildFile ("My Preset.vdmnt"), "*.vdmnt");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  f = f.withFileExtension ("vdmnt");
                                  if (auto xml = proc.apvts.copyState().createXml())
                                      f.replaceWithText (xml->toString());
                              });
    }

    void loadPreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load preset", presetDir(), "*.vdmnt");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (! f.existsAsFile()) return;
                                  if (auto xml = juce::parseXML (f))
                                      if (xml->hasTagName (proc.apvts.state.getType()))
                                          proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
                              });
    }

    void showSettingsMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Reset all (including key / scale)");
        m.addItem (2, "About VOX DMNT");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearBtn), [this] (int r)
        {
            if (r == 1) { proc.applyPreset (0, true); presetBox.setSelectedId (1, juce::dontSendNotification); }
            else if (r == 2)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "VOX DMNT",
                    "Vocal chain: Noise Remover, Autotune, R-Vox, EQ, Compressor, De-Esser, Air, Doubler, Chorus, Delay, Reverb, Limiter.\nDelay time follows the host tempo.");
        });
    }

    // ------------------------------------------------------------ miembros
    VoxDmntProcessor& proc;
    VoxLookAndFeel laf;
    juce::Image logoBig, logoSmall;

    juce::Slider knobs[vp::NUM_PARAMS];
    juce::ToggleButton toggles[vp::NUM_PARAMS];
    juce::ComboBox combos[vp::NUM_PARAMS];
    std::unique_ptr<APVTS::SliderAttachment> sliderAtt[vp::NUM_PARAMS];
    std::unique_ptr<APVTS::ButtonAttachment> buttonAtt[vp::NUM_PARAMS];
    std::unique_ptr<APVTS::ComboBoxAttachment> comboAtt[vp::NUM_PARAMS];
    juce::StringArray labels[vp::NUM_PARAMS];
    juce::String lastText[vp::NUM_PARAMS];

    juce::Rectangle<float> knobRect[vp::NUM_PARAMS], nameRect[vp::NUM_PARAMS], valueRect[vp::NUM_PARAMS];
    juce::Rectangle<int> toggleRect[vp::NUM_PARAMS], comboRect[vp::NUM_PARAMS];
    juce::Rectangle<float> rightPanel[4], graphRect, waveRect;

    struct Group { const char* title; int on; juce::Rectangle<float> r; std::vector<int> knobs; };
    std::vector<Group> pageGroups[4];
    int pageOf[vp::NUM_PARAMS];
    int page = 0;

    juce::ToggleButton modeBtn[3], tabs[4];
    juce::ComboBox presetBox;
    IconButton gearBtn { IconButton::Gear }, saveBtn { IconButton::Save }, loadBtn { IconButton::Load };
    std::unique_ptr<juce::FileChooser> chooser;

    static constexpr int histN = 200;
    float histDet[histN], histOut[histN];
    int histPos = 0;
    float graphCenter = 60.0f;
    int lastMode = -1;
    juce::String noteLabel, autoLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxContent)
};

// ============================================================================ Editor
VoxDmntEditor::VoxDmntEditor (VoxDmntProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    content = std::make_unique<VoxContent> (p);
    addAndMakeVisible (*content);

    setResizable (true, true);
    setResizeLimits (701, 561, 1402, 1122);
    getConstrainer()->setFixedAspectRatio ((double) designW / (double) designH);
    setSize (935, 748);
}

VoxDmntEditor::~VoxDmntEditor() = default;

void VoxDmntEditor::resized()
{
    const float s = (float) getWidth() / designW;
    content->setTransform (juce::AffineTransform::scale (s));
    content->setBounds (0, 0, (int) designW, (int) designH);
}
