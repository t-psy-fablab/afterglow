#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include "TooltipCatalog.h"
#include "RackArt.h"
#include "UiCatalog.h"
#include "DemoPhrases.h"

namespace rackPreview
{
struct Control
{
    const char* name;
    double initial, minimum, maximum, step;
    const char* unit;
};

struct Model
{
    const char* name;
    const char* description;
    std::vector<Control> controls;
};

inline Control percent(const char* name, double value) { return { name, value, 0, 100, 1, " %" }; }
inline Control ms(const char* name, double value, double range) { return { name, value, 0, range, 1, " ms" }; }
inline Control hz(const char* name, double value) { return { name, value, 20, 20000, 1, " Hz" }; }

class PowerButton final : public juce::Button
{
public:
    PowerButton() : juce::Button("Power")
    {
        setClickingTogglesState(true);
        setToggleState(true, juce::dontSendNotification);
    }

    void paintButton(juce::Graphics& g, bool hover, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const auto center = bounds.getCentre();
        const auto color = juce::Colour(getToggleState() ? 0xff83cfff : 0xffff7180);
        g.setColour(juce::Colour(0xff17242b).withAlpha(down ? .95f : .8f));
        g.fillEllipse(bounds);
        g.setColour(color.withAlpha(hover || hasKeyboardFocus(true) ? 1.0f : .66f));
        g.drawEllipse(bounds, 1.0f);
        g.setColour(color);
        juce::Path symbol;
        symbol.addCentredArc(center.x, center.y + .5f, 4.0f, 4.0f, 0.0f, .62f, 5.66f, true);
        symbol.startNewSubPath(center.x, center.y - 5.5f);
        symbol.lineTo(center.x, center.y);
        g.strokePath(symbol, juce::PathStrokeType(1.35f));
    }
};

class Module final : public juce::Component
{
public:
    Module(const char* title, std::vector<Model> options, int initial = 0)
        : heading(title), models(std::move(options)), selected(initial)
    {
        name.setJustificationType(juce::Justification::centred);
        name.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        previous.setTitle("Previous " + heading);
        next.setTitle("Next " + heading);
        previous.onClick = [this] { cycle(-1); };
        next.onClick = [this] { cycle(1); };
        addAndMakeVisible(previous);
        addAndMakeVisible(next);
        addAndMakeVisible(name);
        power.setTitle(heading + " power");
        power.setTooltip(heading + " power. Blue: on. Red: bypassed.");
        addChildComponent(power);
        addChildComponent(sync);
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            labels[i].setJustificationType(juce::Justification::centred);
            labels[i].setFont(juce::FontOptions(11.0f));
            auto& knob = knobs[i];
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 19);
            knob.setMouseDragSensitivity(320);
            knob.setVelocityModeParameters(0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
            addChildComponent(labels[i]);
            addChildComponent(knob);
        }
        applyModel();
    }

    ~Module() override { sync.onStateChange = {}; }

    void paint(juce::Graphics& g) override
    {
        if (const auto bounds = getLocalBounds(); !bounds.isEmpty())
        {
            if (!background.isValid() || background.getBounds() != bounds)
            {
                background = juce::Image(juce::Image::ARGB, bounds.getWidth(), bounds.getHeight(), true,
                                         juce::SoftwareImageType {});
                juce::Graphics backgroundGraphics(background);
                drawPanel(backgroundGraphics);
            }
            g.drawImageAt(background, 0, 0);
        }
    }

    void drawPanel(juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat().reduced(.5f);
        g.setColour(juce::Colour(0xff1e2d33));
        g.fillRoundedRectangle(area, 10.0f);
        if (skins != nullptr && static_cast<size_t>(selected) < skins->size())
        {
            const auto& image = (*skins)[static_cast<size_t>(selected)];
            if (image.isValid())
            {
                juce::Graphics::ScopedSaveState save(g);
                juce::Path clip;
                clip.addRoundedRectangle(area, 10.0f);
                g.reduceClipRegion(clip);
                g.drawImage(image, area, juce::RectanglePlacement::fillDestination);
                juce::ColourGradient shade(juce::Colours::black.withAlpha(.52f), 0.0f, 0.0f,
                                            juce::Colours::black.withAlpha(.18f), 0.0f, area.getHeight(), false);
                shade.addColour(.53, juce::Colours::black.withAlpha(.23f));
                g.setGradientFill(shade);
                g.fillRect(area);
            }
        }
        g.setColour(juce::Colour(0xff708487));
        g.drawRoundedRectangle(area, 10.0f, 1.0f);
        g.setColour(juce::Colour(0xffbed1cd));
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(heading, 14, 8, getWidth() - 28, 17, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto body = getLocalBounds().reduced(12, 0);
        const bool compactControl = getHeight() < 90 && !models[static_cast<size_t>(selected)].controls.empty();
        const auto compact = compactControl ? body.removeFromRight(76) : juce::Rectangle<int> {};
        power.setBounds(getWidth() - (compactControl ? 112 : 32), 6, 21, 21);
        sync.setBounds(getWidth() - 150, 6, 108, 21);
        body.removeFromTop(30);
        auto selector = body.removeFromTop(26);
        previous.setBounds(selector.removeFromLeft(31));
        next.setBounds(selector.removeFromRight(31));
        name.setBounds(selector);
        if (compactControl)
        {
            auto column = compact.reduced(5, 3);
            labels[0].setBounds(column.removeFromTop(15));
            knobs[0].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 49, 17);
            knobs[0].setBounds(column);
            return;
        }
        body.removeFromTop(5);
        body.removeFromBottom(6);
        const auto count = static_cast<int>(models[static_cast<size_t>(selected)].controls.size());
        for (int i = 0; i < count; ++i)
        {
            const int width = body.getWidth() / (count - i);
            auto column = body.removeFromLeft(width);
            const auto idx = static_cast<size_t>(i);
            knobs[idx].setTextBoxStyle(juce::Slider::TextBoxBelow, false, std::min(67, width - 4), 19);
            labels[idx].setBounds(column.removeFromTop(17));
            knobs[idx].setBounds(column.withSizeKeepingCentre(std::min(column.getWidth(), 94),
                                  column.getHeight()));
        }
    }

    void setSkin(const std::vector<juce::Image>& images)
    {
        skins = &images;
        background = {};
        repaint();
    }

    void setLanguage(int index, const juce::StringArray* translations)
    {
        locale = index;
        translatedTips = translations;
        previous.setTitle(uiCatalog::text(locale, "Previous") + " " + heading);
        next.setTitle(uiCatalog::text(locale, "Next") + " " + heading);
        power.setTitle(heading + " · " + uiCatalog::text(locale, "Bypass"));
        power.setTooltip(heading + " · " + uiCatalog::text(locale, "Bypass") + " (" +
            uiCatalog::text(locale, "Blue") + " = " + uiCatalog::text(locale, "On") + " / " +
            uiCatalog::text(locale, "Red") + " = " + uiCatalog::text(locale, "Off") + ")");
        sync.setButtonText(uiCatalog::text(locale, "Sync") + " BPM");
        applyModel();
    }

    void bindTempo(const juce::String& syncId, const juce::String& divisionId)
    {
        syncAttachment.reset();
        sync.onStateChange = {};
        divisionParameter = divisionId;
        sync.setVisible(true);
        syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(*state, syncId, sync);
        sync.onStateChange = [this]
        {
            if (tempoSynced == sync.getToggleState()) return;
            tempoSynced = sync.getToggleState();
            applyModel();
        };
        tempoSynced = sync.getToggleState();
        applyModel();
    }

    juce::String visibleTooltip() { return name.getTooltip(); }

    void bind(juce::AudioProcessorValueTreeState& newState, const juce::String& modelId,
              std::vector<std::vector<juce::String>> mapping, const juce::String& powerId = {})
    {
        selectorAttachment.reset();
        powerAttachment.reset();
        for (auto& attachment : valueAttachments)
            attachment.reset();
        state = &newState;
        ids = std::move(mapping);
        power.setVisible(powerId.isNotEmpty());
        if (power.isVisible())
            powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(*state, powerId, power);
        if (auto* parameter = state->getParameter(modelId))
        {
            selectorAttachment = std::make_unique<juce::ParameterAttachment>(*parameter, [this](float value)
            {
                selected = std::clamp(juce::roundToInt(value), 0, static_cast<int>(models.size()) - 1);
                applyModel();
            });
            selectorAttachment->sendInitialUpdate();
        }
    }


private:
    void cycle(int direction)
    {
        const int size = static_cast<int>(models.size());
        const int nextIndex = (selected + direction + size) % size;
        if (selectorAttachment != nullptr)
            selectorAttachment->setValueAsCompleteGesture(static_cast<float>(nextIndex));
        else
        {
            selected = nextIndex;
            applyModel();
        }
    }

    void applyModel()
    {
        const auto& model = models[static_cast<size_t>(selected)];
        background = {};
        name.setText(model.name, juce::dontSendNotification);
        updateTooltip();
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            valueAttachments[i].reset();
            const bool visible = i < model.controls.size();
            labels[i].setVisible(visible);
            knobs[i].setVisible(visible);
            if (!visible) continue;
            const auto& control = model.controls[i];
            const bool isDivision = i == 0 && tempoSynced;
            const auto label = uiCatalog::text(locale, isDivision ? "Division" : control.name);
            labels[i].setText(label, juce::dontSendNotification);
            knobs[i].setTitle(label);
            auto& knob = knobs[i];
            if (state == nullptr)
            {
                knob.setRange(control.minimum, control.maximum, control.step);
                knob.setTextValueSuffix(control.unit);
                knob.setValue(control.initial, juce::dontSendNotification);
                continue;
            }

            const auto idx = static_cast<size_t>(selected);
            if (idx >= ids.size() || i >= ids[idx].size())
                continue;
            const auto& id = isDivision ? divisionParameter : ids[idx][i];
            valueAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(*state, id, knob);
            knob.setTextValueSuffix({});
            if (isDivision)
            {
                knob.updateText();
                continue;
            }
            const juce::String unit(control.unit);
            const bool percent = unit == " %";
            const bool highPass = id.startsWith("bloom_hp_");
            const bool lowPass = id.startsWith("bloom_lp_");
            knob.textFromValueFunction = [unit, percent, highPass, lowPass, locale = locale](double value)
            {
                if ((highPass && value == 0.0) || (lowPass && value > 18000.0)) return uiCatalog::text(locale, "Off");
                if (highPass) value = std::max(40.0, value);
                if (unit == " Hz" && value >= 1000.0)
                    return juce::String(value * .001, value >= 10000.0 ? 1 : 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " kHz";
                return juce::String(juce::roundToInt(percent ? value * 100.0 : value)) + unit;
            };
            knob.valueFromTextFunction = [percent, lowPass, unit, locale = locale](const juce::String& text)
            {
                if (lowPass && (text.trim().equalsIgnoreCase(uiCatalog::text(locale, "Off"))
                                || text.trim().equalsIgnoreCase("Off"))) return 18001.0;
                const double value = text.getDoubleValue();
                if (unit == " Hz" && text.containsIgnoreCase("k")) return value * 1000.0;
                return percent ? value * .01 : value;
            };
            knob.updateText();
        }
        resized();
        repaint();
    }

    juce::String heading;
    std::vector<Model> models;
    int selected;
    void updateTooltip()
    {
        const auto translated = translatedTips != nullptr ? (*translatedTips)[selected] : juce::String {};
        name.setTooltip(translated.isNotEmpty() ? translated : models[static_cast<size_t>(selected)].description);
    }
    const juce::StringArray* translatedTips = nullptr;
    const std::vector<juce::Image>* skins = nullptr;
    juce::Image background;
    juce::TextButton previous { "<" }, next { ">" };
    PowerButton power;
    juce::ToggleButton sync;
    juce::String divisionParameter;
    bool tempoSynced = false;
    int locale = 0;
    juce::Label name;
    std::array<juce::Label, 6> labels;
    std::array<juce::Slider, 6> knobs;
    juce::AudioProcessorValueTreeState* state = nullptr;
    std::vector<std::vector<juce::String>> ids;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> valueAttachments;
    std::unique_ptr<juce::ParameterAttachment> selectorAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;
};

inline std::vector<Model> bloomModels()
{
    const auto controls = [](double wet)
    {
        return std::vector<Control> { percent("Level", wet), ms("Pre", 20, 60), hz("HP", 120), hz("LP", 8000),
                                      hz("Mid Hz", 900), { "Cut", -3, -9, 0, 1, " dB" } };
    };
    return {
        { "Afterglow Space", "Original Afterglow reverb: short on bass sounds and long on other sources.", {percent("Level", 29)} },
        { "Bloom Room", "A short, diffuse room with pre-delay and a cut-only EQ.", controls(20) },
        { "Bloom Plate", "A denser tail with pre-delay and a cut-only EQ.", controls(27) },
        { "Bloom Ether", "A long, drifting stereo tail with pre-delay and a cut-only EQ.", controls(34) }
    };
}

class PresetCombo final : public juce::ComboBox
{
public:
    std::function<void()> openMenu;

    void mouseEnter(const juce::MouseEvent& event) override
    {
        juce::ComboBox::mouseEnter(event);
        if (isShowing() && ! juce::Component::isCurrentlyBlockedByAnotherModalComponent())
            grabKeyboardFocus();
    }

    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (wheel.deltaY == 0.0f || wheel.isInertial || isPopupActive())
            return;
        if (!wheel.isSmooth)
        {
            const int direction = wheel.deltaY > 0.0f ? -1 : 1;
            const int selected = getSelectedItemIndex();
            const int next = selected < 0 && direction < 0 ? getNumItems() - 1 : selected + direction;
            if (juce::isPositiveAndBelow(next, getNumItems()))
                setSelectedItemIndex(next, juce::sendNotificationSync);
            return;
        }
        juce::ComboBox::mouseWheelMove(event, wheel);
    }

    void showPopup() override
    {
        if (openMenu) openMenu();
        else juce::ComboBox::showPopup();
    }
};

class Preview final : public juce::Component
{
public:
    Preview()
    {
        setLookAndFeel(&skin);
        skin.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff26343a));
        skin.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff506164));
        skin.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff8ae1c2));
        skin.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff3d5053));
        skin.setColour(juce::Slider::thumbColourId, juce::Colour(0xffd0fff0));
        skin.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff17252c));
        skin.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff26343a));
        skin.setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff293a3e));
        for (auto* component : std::array<juce::Component*, 18> {
                 &channel, &category, &sound, &reload, &demo, &demoStyle, &language, &about, &osc, &exciter, &motion, &envelope,
                 &filter, &drive, &delay, &reverb, &master, &audioOutput })
            addAndMakeVisible(component);
        language.setTitle("Tooltip language");
        about.setTitle("About Afterglow");
        const auto& locales = tooltipCatalog::languages();
        for (size_t i = 0; i < locales.size(); ++i)
            language.addItem(locales[i].name, static_cast<int>(i + 1));
        language.setSelectedId(1, juce::dontSendNotification);
        language.onChange = [this] { updateTooltipLanguage(); };
        channel.addItem("MIDI Channel 2", 1);
        category.addItem("Ambiant", 1);
        sound.addItem("Cathedral Ash", 1);
        for (auto* box : std::array<juce::ComboBox*, 3> { &channel, &category, &sound })
            box->setSelectedId(1, juce::dontSendNotification);
        demo.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff345951));
        const std::array<Module*, 9> styled {
            &osc, &exciter, &motion, &envelope, &filter, &drive, &delay, &reverb, &master
        };
        const auto& textures = rackArt::textures();
        for (size_t i = 0; i < styled.size(); ++i)
            styled[i]->setSkin(textures[i]);
        setSize(768, 800);
    }

    ~Preview() override { setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff10191d));
        g.setColour(juce::Colour(0xffedf6f1));
        g.setFont(juce::FontOptions(27.0f, juce::Font::bold));
        g.drawText("Afterglow", 22, 7, 300, 38, juce::Justification::centredLeft);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText("Home Made Audio", 414, 7, 218, 38, juce::Justification::centredRight);
    }

    void resized() override
    {
        about.setBounds(449, 13, 73, 24);
        language.setBounds(640, 13, 108, 24);
        channel.setBounds(20, 49, 136, 28);
        category.setBounds(164, 49, 124, 28);
        sound.setBounds(296, 49, 179, 28);
        reload.setBounds(483, 49, 83, 28);
        demoStyle.setBounds(574, 49, 102, 28);
        demo.setBounds(684, 49, 64, 28);
        osc.setBounds(18, 89, 360, 70);
        exciter.setBounds(390, 89, 360, 70);
        motion.setBounds(18, 169, 360, 147);
        envelope.setBounds(390, 169, 360, 147);
        filter.setBounds(18, 326, 360, 147);
        drive.setBounds(390, 326, 360, 147);
        delay.setBounds(18, 483, 732, 146);
        reverb.setBounds(18, 639, 360, 145);
        master.setBounds(390, 639, 360, 145);
        audioOutput.setBounds(602, 645, 135, 23);
    }

    void updateTooltipLanguage()
    {
        const auto& locales = tooltipCatalog::languages();
        const auto index = static_cast<size_t>(std::clamp(language.getSelectedId() - 1, 0,
                                                          static_cast<int>(locales.size()) - 1));
        const auto& translated = locales[index].tips;
        const int locale = static_cast<int>(index);
        const int chosen = std::max(1, demoStyle.getSelectedId());
        demoStyle.clear(juce::dontSendNotification);
        demoStyle.setTitle(uiCatalog::text(locale, "Demo phrase"));
        for (size_t i = 0; i < demoPhrases::names.size(); ++i)
            demoStyle.addItem(uiCatalog::text(locale, demoPhrases::names[i]), static_cast<int>(i + 1));
        demoStyle.setSelectedId(chosen, juce::dontSendNotification);
        language.setTitle(uiCatalog::text(locale, "Tooltip language"));
        about.setButtonText(uiCatalog::text(locale, "About"));
        reload.setButtonText(uiCatalog::text(locale, "Reload"));
        const std::array<Module*, 9> panels { &osc, &exciter, &motion, &envelope, &filter,
                                               &drive, &delay, &reverb, &master };
        for (size_t i = 0; i < panels.size(); ++i)
            panels[i]->setLanguage(locale, index == 0 ? nullptr : &translated[i]);
    }

private:
    juce::LookAndFeel_V4 skin;
    juce::TooltipWindow tooltip { this, 380 };

public:
    juce::ComboBox channel, language, demoStyle, audioOutput;
    PresetCombo category, sound;
    juce::TextButton reload { "Reload" }, demo { "Demo" }, about { "About" };
    Module osc { "OSCILLATOR", {
        { "Additive", "Builds the voice from a fundamental and selected partials.", {} },
        { "Twin Saw", "Two saw waves give a dense, detuned core.", {} },
        { "Hollow Pulse", "A pulse blended with a sine for body and a hollow midrange.", {} },
        { "Phase Fold", "Bends a sine wave's phase to add harmonics.", {} },
        { "Bell PM", "Phase modulation creates shining, bell-like sidebands.", {} },
        { "Sub Octave", "A low, rounded source with a strong fundamental.", {} },
        { "Metal Ring", "Multiplies two tones to create metallic sum and difference frequencies.", {} },
        { "Vowel Stack", "Stacks selected harmonics for a vocal tone colour.", {} },
        { "Fractured Phase", "A strongly bent waveform with a pulse edge.", {} }
    }, 7 };
    Module exciter { "EXCITER", {
        { "Off", "Disables the pitched attack layer.", {percent("Amount", 50)} },
        { "String Pick", "A short burst of pitched partials suggests a plucked string.", {percent("Amount", 50)} },
        { "Tine Strike", "Bright partials decay quickly after a concentrated strike.", {percent("Amount", 50)} },
        { "Bow Swell", "A pitched resonance grows as the note starts.", {percent("Amount", 50)} },
        { "Reed Speak", "The attack rises with a softer, breath-like pitch edge.", {percent("Amount", 50)} },
        { "Metal Impact", "Bright, slightly detuned resonances decay at different rates.", {percent("Amount", 50)} },
        { "Reverse Bloom", "The pitched attack rises slowly before fading.", {percent("Amount", 50)} },
        { "Split Hammer", "A short accent and a softer second impulse shape the attack.", {percent("Amount", 50)} },
        { "Flex Hit", "Two resonances interact through a moving intensity curve.", {percent("Amount", 50)} }
    }, 3 };
    Module motion { "MOTION", {
        { "Still", "Uses no random motion.", {percent("Amount", 0)} },
        { "Smooth Drift", "Glides between unpredictable targets.", {percent("Amount", 70)} },
        { "Random Walk", "Moves by small random steps around the current value.", {percent("Amount", 70)} },
        { "Slewed Steps", "Holds a random value, then slides quickly to the next.", {percent("Amount", 63)} },
        { "Random Bursts", "Adds brief irregular swells with quiet gaps.", {percent("Amount", 58)} },
        { "Note Scatter", "Draws a different steady offset for each note.", {percent("Amount", 42)} }
    }, 2 };
    Module envelope { "ENVELOPE", {
        { "ADSR", "Rise, decay, held level and release are adjustable separately.",
            {ms("Attack", 650, 4000), ms("Decay", 430, 4000), percent("Sustain", 78), ms("Release", 870, 5000)} },
        { "One Shot", "Plays an attack and fall even if you hold the key.",
            {ms("Attack", 14, 4000), ms("Hold", 85, 2000), ms("Fall", 810, 5000), ms("Key Off", 75, 1200)} },
        { "Swell", "Rises into the note with a shaped swell and falls after release.",
            {ms("Rise", 920, 4000), percent("Curve", 58), percent("Peak", 90), ms("Release", 1200, 5000)} }
    } };
    Module filter { "FILTER", {
        { "Low-pass", "Softens frequencies above Cutoff. Resonance emphasises its edge.",
            {hz("Cutoff", 2400), percent("Resonance", 21)} },
        { "Band-pass", "Keeps a band around Centre. Resonance narrows the band.",
            {hz("Centre", 1700), percent("Resonance", 38)} },
        { "High-pass", "Reduces frequencies below Cutoff. Resonance emphasises its edge.",
            {hz("Cutoff", 320), percent("Resonance", 13)} }
    } };
    Module drive { "DRIVE", {
        { "Soft Clip", "Rounds peaks and adds gradual harmonic colour.",
            {percent("Drive", 18), percent("Mix", 100)} },
        { "Wavefold", "Folds peaks back into the wave for a bright, metallic edge.",
            {percent("Drive", 28), percent("Mix", 72)} },
        { "Hard Clip", "Cuts peaks more abruptly for a raw, compressed edge.",
            {percent("Drive", 32), percent("Mix", 72)} }
    } };
    Module delay { "DELAY", {
        { "Ping-Pong", "Alternates repeats between left and right.",
            {ms("Time", 380, 1000), percent("Feedback", 32), percent("Level", 19)} },
        { "Stereo", "Repeats on the same side as the input.",
            {ms("Time", 280, 1000), percent("Feedback", 30), percent("Level", 18)} },
        { "Slap", "A short echo close to the source.",
            {ms("Time", 90, 180), percent("Feedback", 12), percent("Level", 22)} }
    } };
    Module reverb { "REVERB", bloomModels(), 3 };
    Module master { "MASTER / PART", {
        { "Stereo", "Keeps the stereo image and sets the output of this MIDI part.",
            {percent("Width", 100), percent("Level", 64)} },
        { "Mono", "Centres the selected MIDI part before it reaches the common output.",
            {percent("Level", 64)} }
    } };
};
}
