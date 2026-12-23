#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <chrono>
#include "RackProposal.h"
#include <iostream>
#include "BlockProfile.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialise;
    if (argc == 2 && juce::String(argv[1]) == "--routing-check")
    {
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        const auto find = [&](const juce::String& id)
        {
            for (auto* candidate : processor->getParameters())
                if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(candidate); p != nullptr && p->getParameterID() == id)
                    return p;
            return static_cast<juce::RangedAudioParameter*>(nullptr);
        };
        auto* channel1 = find("audio_output_1");
        auto* channel2 = find("audio_output_2");
        const auto originalLayout = processor->getBusesLayout();
        if (processor->getBusCount(false) != 16 || processor->getTotalNumOutputChannels() != 2
            || channel1 == nullptr || channel2 == nullptr || channel1->getValue() != 0.0f)
            return 65;
        auto layout = originalLayout;
        layout.outputBuses.set(1, juce::AudioChannelSet::stereo());
        layout.outputBuses.set(15, juce::AudioChannelSet::stereo());
        if (!processor->setBusesLayout(layout)) return 66;
        auto monoLayout = layout;
        monoLayout.outputBuses.set(15, juce::AudioChannelSet::mono());
        if (processor->setBusesLayout(monoLayout)) return 67;

        const auto render = [&](int first, int second)
        {
            channel1->setValueNotifyingHost(channel1->convertTo0to1(static_cast<float>(first)));
            channel2->setValueNotifyingHost(channel2->convertTo0to1(static_cast<float>(second)));
            processor->prepareToPlay(44100, 256);
            juce::MidiBuffer notes;
            notes.addEvent(juce::MidiMessage::noteOn(1, 44, .75f), 0);
            notes.addEvent(juce::MidiMessage::noteOn(2, 60, .75f), 0);
            juce::AudioBuffer<float> audio(processor->getTotalNumOutputChannels(), 256);
            processor->processBlock(audio, notes);
            notes.clear();
            for (int i = 0; i < 80; ++i) processor->processBlock(audio, notes);
            return audio;
        };
        const auto separate = render(1, 15);
        if (separate.getMagnitude(0, 0, 256) != 0.0f || separate.getMagnitude(1, 0, 256) != 0.0f)
            return 68;
        for (int channel = 2; channel < 6; ++channel)
            if (separate.getMagnitude(channel, 0, 256) <= 0.0001f) return 69;
        const auto grouped = render(15, 15);
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = 0; sample < 256; ++sample)
                if (grouped.getSample(channel + 4, sample)
                    != separate.getSample(channel + 2, sample) + separate.getSample(channel + 4, sample))
                    return 70;

        juce::MemoryBlock saved;
        processor->getStateInformation(saved);
        if (!processor->setBusesLayout(originalLayout)) return 71;
        const auto fallback = render(1, 15);
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = 0; sample < 256; ++sample)
                if (fallback.getSample(channel, sample) != grouped.getSample(channel + 4, sample))
                    return 72;
        processor->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        if (channel1->convertFrom0to1(channel1->getValue()) != 15.0f) return 73;
        const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
        auto oldTree = juce::ValueTree::fromXml(*xml);
        for (int index = oldTree.getNumChildren(); --index >= 0;)
            if (oldTree.getChild(index).getProperty("id").toString().startsWith("audio_output_"))
                oldTree.removeChild(index, nullptr);
        juce::MemoryBlock oldState;
        juce::AudioProcessor::copyXmlToBinary(*oldTree.createXml(), oldState);
        processor->setStateInformation(oldState.getData(), static_cast<int>(oldState.getSize()));
        if (channel1->getValue() != 0.0f || channel2->getValue() != 0.0f) return 74;

        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
        auto* rack = dynamic_cast<rackPreview::Preview*>(editor->getChildComponent(0));
        if (rack == nullptr || rack->audioOutput.getNumItems() != 16) return 75;
        rack->audioOutput.setSelectedId(16, juce::sendNotificationSync);
        rack->channel.setSelectedId(2, juce::sendNotificationSync);
        if (channel1->convertFrom0to1(channel1->getValue()) != 15.0f || rack->audioOutput.getSelectedId() != 1)
            return 76;
        std::cout << "16 stereo outputs, individual and grouped routing, inactive bus fallback and state migration passed.\n";
        return 0;
    }
    if (argc == 2 && juce::String(argv[1]) == "--tempo-check")
    {
        struct TestPlayHead final : juce::AudioPlayHead
        {
            double tempo = 120.0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo info;
                info.setBpm(tempo);
                return info;
            }
        };
        const auto render = [](double bpm, float wet, float feedback)
        {
            TestPlayHead head;
            head.tempo = bpm;
            std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
            for (auto* candidate : processor->getParameters())
            {
                const auto* p = dynamic_cast<juce::RangedAudioParameter*>(candidate);
                if (p == nullptr) continue;
                const auto id = p->getParameterID();
                if (id == "delay_sync_1") candidate->setValueNotifyingHost(1.0f);
                if (id == "delay_division_1") candidate->setValueNotifyingHost(p->convertTo0to1(2.0f));
                if (id == "delay_model_1" || id == "space") candidate->setValueNotifyingHost(0.0f);
                if (id == "echo") candidate->setValueNotifyingHost(wet);
                if (id == "feedback") candidate->setValueNotifyingHost(feedback);
            }
            processor->setPlayHead(&head);
            processor->prepareToPlay(44100, 256);
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            std::vector<float> signal;
            for (int block = 0; block < 700; ++block)
            {
                if (block == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 44, .9f), 0);
                if (block == 60) midi.addEvent(juce::MidiMessage::noteOff(1, 44), 0);
                processor->processBlock(audio, midi);
                midi.clear();
                signal.insert(signal.end(), audio.getReadPointer(0), audio.getReadPointer(0) + audio.getNumSamples());
            }
            return signal;
        };
        for (const double bpm : {120.0, 90.0})
        {
            const auto dry = render(bpm, 0.0f, 0.0f);
            const auto wet = render(bpm, 1.0f, 0.0f);
            const auto mismatch = std::mismatch(dry.begin(), dry.end(), wet.begin());
            const auto firstEcho = std::distance(dry.begin(), mismatch.first);
            const int expected = juce::roundToInt(44100.0 * 30.0 / bpm);
            if (firstEcho < expected || firstEcho > expected + 10) return 58;
        }
        const auto fullFeedback = render(120.0, 1.0f, 1.0f);
        if (std::any_of(fullFeedback.begin(), fullFeedback.end(),
                        [](float sample) { return !std::isfinite(sample) || std::abs(sample) > 2.0f; }))
            return 59;
        if (uiCatalog::rows().empty() || tooltipCatalog::languages().size() != 15) return 60;
        for (const auto& entry : uiCatalog::rows())
            if (entry.second.size() != 15 || entry.second.contains({})) return 61;
        for (const auto& category : demoPhrases::phrases)
            for (const auto& phrase : category)
                for (int i = 0; i < phrase.size; ++i)
                {
                    const auto& note = phrase.notes[static_cast<size_t>(i)];
                    if (note.start < 0 || note.length < 1 || note.start + note.length > 96
                        || note.pitch < 24 || note.pitch > 84) return 62;
                }
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
        auto* rack = dynamic_cast<rackPreview::Preview*>(editor->getChildComponent(0));
        if (rack == nullptr || rack->category.getNumItems() != 7 || rack->demoStyle.getNumItems() != 4)
            return 63;
        const auto locale = tooltipCatalog::indexOf("fr");
        rack->language.setSelectedId(locale + 1, juce::sendNotificationSync);
        for (auto* component : rack->delay.getChildren())
            if (auto* toggle = dynamic_cast<juce::ToggleButton*>(component))
                toggle->setToggleState(true, juce::sendNotificationSync);
        bool showsDivision = false;
        for (auto* component : rack->delay.getChildren())
            if (auto* knob = dynamic_cast<juce::Slider*>(component); knob != nullptr && knob->isVisible())
                showsDivision |= knob->getTitle() == "Division" && knob->getTextFromValue(knob->getValue()) == "1/8.";
        if (!showsDivision || rack->demoStyle.getItemText(0) != uiCatalog::text(locale, "Arpeggio"))
            return 64;
        std::cout << "Host delay sync at 90 and 120 BPM, bounded 100% feedback, 15 locales and 20 MIDI phrases passed.\n";
        return 0;
    }
    if (argc == 2 && juce::String(argv[1]) == "--power-check")
    {
        const auto find = [](juce::AudioProcessor& processor, const juce::String& id)
        {
            for (auto* candidate : processor.getParameters())
                if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(candidate); p != nullptr && p->getParameterID() == id)
                    return p;
            return static_cast<juce::RangedAudioParameter*>(nullptr);
        };
        const std::array<const char*, 7> switches { "exciter", "motion", "envelope", "filter", "drive", "delay", "reverb" };
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        auto* amount = find(*processor, "exciter_amount_1");
        if (amount == nullptr || amount->getValue() != .5f) return 52;
        for (auto* name : switches)
        {
            auto* power = find(*processor, juce::String(name) + "_enabled_1");
            if (power == nullptr || !power->isBoolean() || power->getValue() != 1.0f) return 53;
        }
        const auto render = [&](float level, const juce::String& bypass)
        {
            std::unique_ptr<juce::AudioProcessor> instance(createPluginFilter());
            find(*instance, "exciter_amount_1")->setValueNotifyingHost(level);
            if (bypass.isNotEmpty())
                find(*instance, bypass + "_enabled_1")->setValueNotifyingHost(0.0f);
            instance->prepareToPlay(44100, 256);
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            std::vector<float> signal;
            for (int block = 0; block < 320; ++block)
            {
                if (block == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.8f), 0);
                if (block == 40) midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0);
                instance->processBlock(audio, midi);
                midi.clear();
                signal.insert(signal.end(), audio.getReadPointer(0), audio.getReadPointer(0) + audio.getNumSamples());
            }
            return signal;
        };
        auto normal = render(.5f, {});
        const auto zero = render(0.0f, {});
        if (normal == zero || normal == render(1.0f, {}) || zero != render(.5f, "exciter"))
            return 54;
        for (auto* name : switches)
            if (normal == render(.5f, name)) return 55;
        const auto gated = render(.5f, "envelope");
        if (std::any_of(gated.begin() + 43 * 256, gated.begin() + 50 * 256,
                       [](float x) { return !std::isfinite(x); })) return 56;

        amount->setValueNotifyingHost(1.0f);
        find(*processor, "exciter_enabled_1")->setValueNotifyingHost(0.0f);
        juce::MemoryBlock state;
        processor->getStateInformation(state);
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        auto tree = juce::ValueTree::fromXml(*xml);
        tree.removeChild(tree.getChildWithProperty("id", "exciter_amount_1"), nullptr);
        tree.removeChild(tree.getChildWithProperty("id", "exciter_enabled_1"), nullptr);
        juce::MemoryBlock legacy;
        juce::AudioProcessor::copyXmlToBinary(*tree.createXml(), legacy);
        processor->setStateInformation(legacy.getData(), static_cast<int>(legacy.getSize()));
        if (amount->getValue() != .5f || find(*processor, "exciter_enabled_1")->getValue() != 1.0f) return 57;
        std::cout << "Exciter scaling, seven DSP bypasses and legacy defaults passed.\n";
        return 0;
    }
    if ((argc == 3 || argc == 5) && juce::String(argv[1]) == "--block-profile")
    {
        constexpr int rate = 44100;
        const juce::File source = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        juce::FileInputStream input(source);
        juce::MidiFile song;
        if (!input.openedOk() || !song.readFrom(input))
            return 50;
        song.convertTimestampTicksToSeconds();
        juce::MemoryBlock savedState;
        const int requestedSize = argc == 5 ? juce::String(argv[4]).getIntValue() : 0;
        if (argc == 5 &&
            (!juce::File::getCurrentWorkingDirectory().getChildFile(argv[3]).loadFileAsData(savedState)
             || (requestedSize != 64 && requestedSize != 128 && requestedSize != 256)))
            return 51;
        juce::MidiMessageSequence events;
        for (int track = 0; track < song.getNumTracks(); ++track)
            events.addSequence(*song.getTrack(track), 0.0);
        std::cout << "repeat,block_size,reverb,block,time_ms,midi_events,active_notes,elapsed_us";
#if AFTERGLOW_BLOCK_PROFILING
        std::cout << ",voices_us,effects_us";
#endif
        std::cout << '\n';
        for (int repeat = 0; repeat < 3; ++repeat)
        for (int frames : { 64, 128, 256 })
        for (bool wet : { true, false })
        {
            if (requestedSize != 0 && frames != requestedSize)
                continue;
            std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
            if (savedState.getSize() != 0)
                processor->setStateInformation(savedState.getData(), static_cast<int>(savedState.getSize()));
            if (!wet)
                for (int part = 0; part < 16; ++part)
                    processor->getParameters()[part * 11 + 9]->setValueNotifyingHost(0);
            processor->prepareToPlay(rate, frames);
            juce::AudioBuffer<float> audio(2, frames);
            juce::MidiBuffer midi;
            midi.ensureSize(4096);
            using Micros = std::chrono::duration<double, std::micro>;
            struct Result { int midiEvents; int activeNotes; double elapsed; blockProfile::Times stages; };
            const int blocks = static_cast<int>((events.getEndTime() + 6.0) * rate) / frames;
            std::vector<Result> results;
            results.reserve(static_cast<size_t>(blocks));
            int next = 0;
            int notes = 0;
            for (int block = 0; block < blocks; ++block)
            {
                const int start = block * frames;
                midi.clear();
                while (next < events.getNumEvents())
                {
                    const auto& message = events.getEventPointer(next)->message;
                    const int sample = juce::roundToInt(message.getTimeStamp() * rate);
                    if (sample >= start + frames)
                        break;
                    ++next;
                    if (message.getChannel() == 0)
                        continue;
                    midi.addEvent(message, sample - start);
                    notes += static_cast<int>(message.isNoteOn()) - static_cast<int>(message.isNoteOff());
                }
                const int eventCount = midi.getNumEvents();
                blockProfile::Times stages;
#if AFTERGLOW_BLOCK_PROFILING
                blockProfile::current = &stages;
#endif
                const auto before = std::chrono::steady_clock::now();
                processor->processBlock(audio, midi);
                const auto elapsed = std::chrono::steady_clock::now() - before;
                blockProfile::current = nullptr;
                results.push_back({eventCount, notes, Micros(elapsed).count(), stages});
            }
            for (int block = 0; block < blocks; ++block)
            {
                const auto& result = results[static_cast<size_t>(block)];
                std::cout << repeat << ',' << frames << ',' << wet << ',' << block << ','
                          << block * frames * 1000.0 / rate << ',' << result.midiEvents << ','
                          << result.activeNotes << ',' << result.elapsed;
#if AFTERGLOW_BLOCK_PROFILING
                std::cout << ',' << Micros(result.stages.voices).count() << ',' << Micros(result.stages.effects).count();
#endif
                std::cout << '\n';
            }
        }
        return 0;
    }
    if (argc == 2 && juce::String(argv[1]) == "--perf-check")
    {
        constexpr int rate = 44100, frames = 128, runs = 3;
        for (int wet : { 0, 1 })
            for (int repeat = 0; repeat < runs; ++repeat)
            {
                std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
                auto parameters = processor->getParameters();
                if (wet == 0)
                    for (int i = 0; i < 14; ++i)
                        parameters[i * 11 + 9]->setValueNotifyingHost(0);
                processor->prepareToPlay(rate, frames);
                juce::AudioBuffer<float> audio(2, frames);
                juce::MidiBuffer midi;
                double renderTime = 0, tailTime = 0;
                for (int block = 0; block < 4200; ++block)
                {
                    if (block == 0 || block == 500)
                        for (int channel = 1; channel <= 14; ++channel)
                            midi.addEvent(block == 0 ? juce::MidiMessage::noteOn(channel, 37 + channel, .55f)
                                                    : juce::MidiMessage::noteOff(channel, 37 + channel), 0);
                    const auto a = std::chrono::steady_clock::now();
                    processor->processBlock(audio, midi);
                    const auto b = std::chrono::steady_clock::now();
                    const auto elapsed = std::chrono::duration<double>(b - a).count();
                    if (block < 500) renderTime += elapsed;
                    if (block >= 2100) tailTime += elapsed;
                    midi.clear();
                }
                std::cout << "wet=" << wet << " voices=" << renderTime << " late-tail=" << tailTime << '\n';
            }
        return 0;
    }
    if (argc == 2 && juce::String(argv[1]) == "--software-check")
    {
        juce::Image image(juce::Image::ARGB, 16, 16, true);
        if (image.getPixelData()->createType()->getTypeID() != juce::SoftwareImageType().getTypeID())
            return 41;
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorIfNeeded());
        editor->addToDesktop(0);
        auto* peer = editor->getPeer();
        if (peer == nullptr
            || peer->getAvailableRenderingEngines()[peer->getCurrentRenderingEngine()] != "Software Renderer")
            return 42;
        editor->removeFromDesktop();
        std::cout << "Native Windows editor peer: Software Renderer. Image backing: software.\n";
        return 0;
    }
    if (argc == 2 && juce::String(argv[1]) == "--shutdown-check")
    {
        for (int pass = 0; pass < 24; ++pass)
        {
            std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
            processor->prepareToPlay(44100, 256);
            std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorIfNeeded());
            auto* rack = dynamic_cast<rackPreview::Preview*>(editor->getChildComponent(0));
            if (rack == nullptr) return 40;
            rack->demo.onClick();
            juce::AudioBuffer<float> audio(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(2, 60, .7f), 0);
            processor->processBlock(audio, midi);
            if (pass % 2 == 0) processor->releaseResources();
            editor.reset();
            if (pass % 2 != 0) processor->releaseResources();
        }
        std::cout << "24 editor + processor shutdown cycles completed with active notes and demo.\n";
        return 0;
    }
    if (argc == 3 && juce::String(argv[1]) == "--proposal")
    {
        rackPreview::Preview preview;
        constexpr std::array<size_t, 9> counts { 9, 9, 6, 3, 3, 3, 3, 4, 2 };
        const auto& textures = rackArt::textures();
        for (size_t group = 0; group < counts.size(); ++group)
        {
            if (textures[group].size() != counts[group]) return 29;
            for (const auto& image : textures[group])
                if (!image.isValid()) return 30;
        }
        const auto& locales = tooltipCatalog::languages();
        if (locales.size() != 15) return 26;
        const std::array<rackPreview::Module*, 9> tooltipPanels {
            &preview.osc, &preview.exciter, &preview.motion, &preview.envelope, &preview.filter,
            &preview.drive, &preview.delay, &preview.reverb, &preview.master
        };
        bool allTranslated = true;
        for (size_t language = 1; language < locales.size(); ++language)
        {
            preview.language.setSelectedId(static_cast<int>(language + 1), juce::sendNotificationSync);
            for (size_t module = 0; module < tooltipPanels.size(); ++module)
            {
                const auto tip = tooltipPanels[module]->visibleTooltip();
                allTranslated &= tip.isNotEmpty() && locales[language].tips[module].contains(tip);
            }
        }
        if (!allTranslated) return 28;
        preview.language.setSelectedId(tooltipCatalog::indexOf("fr") + 1, juce::sendNotificationSync);
        if (!preview.motion.visibleTooltip().contains("petits pas")) return 27;
        const auto snapshot = preview.createComponentSnapshot(preview.getLocalBounds(), true, 2.0f);
        juce::File destination(juce::String::fromUTF8(argv[2]));
        if (destination.existsAsFile() && !destination.deleteFile())
            return 19;
        auto stream = destination.createOutputStream();
        return stream && juce::PNGImageFormat().writeImageToStream(snapshot, *stream) ? 0 : 20;
    }
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    if (argc == 2 && juce::String(argv[1]) != "--state-check")
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
        auto* rack = dynamic_cast<rackPreview::Preview*>(editor->getChildComponent(0));
        if (rack == nullptr) return 18;
        rack->channel.setSelectedId(2, juce::sendNotificationSync);
        rack->language.setSelectedId(tooltipCatalog::indexOf("fr") + 1, juce::sendNotificationSync);
        auto* nextReverb = dynamic_cast<juce::TextButton*>(rack->reverb.getChildComponent(1));
        if (nextReverb == nullptr) return 18;
        for (int step = 0; step < 3; ++step) nextReverb->onClick();
        const auto snapshot = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.0f);
        juce::File destination(juce::String::fromUTF8(argv[1]));
        if (destination.existsAsFile() && !destination.deleteFile())
            return 19;
        auto stream = destination.createOutputStream();
        return stream && juce::PNGImageFormat().writeImageToStream(snapshot, *stream) ? 0 : 20;
    }
    auto parameters = processor->getParameters();
    if (parameters.size() != 576 + 16 * 11 || !processor->acceptsMidi() || !processor->hasEditor())
        return 1;

    const auto render = [&](unsigned channels)
    {
        processor->prepareToPlay(44100, 127);
        juce::AudioBuffer<float> buffer(2, 256);
        std::vector<float> output;
        for (int block = 0; block < 400; ++block)
        {
            juce::MidiBuffer midi;
            for (int i = 0; i < 16; ++i)
            {
                if ((channels & (1u << i)) == 0) continue;
                if (block == 0)
                    midi.addEvent(juce::MidiMessage::noteOn(i + 1, 52, 0.8f), 150);
                if (block == 180 + i)
                    midi.addEvent(juce::MidiMessage::noteOff(i + 1, 52), 30);
            }
            processor->processBlock(buffer, midi);
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                for (int channel = 0; channel < 2; ++channel)
                    output.push_back(buffer.getSample(channel, sample));
        }
        return output;
    };
    const auto together = render(0x800f);
    std::vector<float> sum(together.size());
    std::array<double, 4> energies {};
    for (int channel : { 0, 1, 2, 3, 15 })
    {
        const auto solo = render(1u << channel);
        double energy = 0.0;
        for (size_t i = 0; i < solo.size(); ++i)
        {
            sum[i] += solo[i];
            energy += solo[i] * solo[i];
        }
        if (energy < 1.0) return 2;
        if (channel < 4) energies[static_cast<size_t>(channel)] = energy;
        std::cout << "Channel " << channel + 1 << " energy: " << energy << '\n';
    }
    for (size_t i = 0; i < energies.size(); ++i)
        for (size_t j = i + 1; j < energies.size(); ++j)
            if (std::abs(energies[i] - energies[j]) < 0.1) return 3;
    for (size_t i = 0; i < together.size(); ++i)
        if (!std::isfinite(together[i]) || std::abs(together[i] - sum[i]) > 0.00005f) return 4;

    processor->prepareToPlay(44100, 256);
    juce::AudioBuffer<float> stress(2, 256);
    double peak = 0.0;
    const auto start = std::chrono::steady_clock::now();
    for (int block = 0; block < 700; ++block)
    {
        juce::MidiBuffer notes;
        for (int channel = 1; channel <= 4; ++channel)
            for (int pitch : { 45, 50, 57, 62 })
            {
                if (block == 0)
                    notes.addEvent(juce::MidiMessage::noteOn(channel, pitch, 0.65f), 0);
                if (block == 540)
                    notes.addEvent(juce::MidiMessage::noteOff(channel, pitch), 0);
            }
        processor->processBlock(stress, notes);
        for (int ch = 0; ch < 2; ++ch)
            for (int j = 0; j < stress.getNumSamples(); ++j)
            {
                const double sample = stress.getSample(ch, j);
                if (!std::isfinite(sample)) return 8;
                peak = std::max(peak, std::abs(sample));
            }
    }
    const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::cout << "16 voices, offline seconds: " << elapsed << ", audio seconds: "
              << 700.0 * 256.0 / 44100.0 << ", peak: " << peak << '\n';

    constexpr int channelFourDelay = 3 * 11 + 6;
    parameters[channelFourDelay]->setValueNotifyingHost(0.73f);
    juce::MemoryBlock saved;
    processor->getStateInformation(saved);
    std::unique_ptr<juce::AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    if (std::abs(restored->getParameters()[channelFourDelay]->getValue() - 0.73f) > 0.0001f)
        return 5;
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    auto legacyState = juce::ValueTree::fromXml(*xml);
    for (int i = legacyState.getNumChildren(); --i >= 0;)
        if (legacyState.getChild(i).getProperty("id").toString().containsChar('_'))
            legacyState.removeChild(i, nullptr);
    juce::MemoryBlock legacy;
    juce::AudioProcessor::copyXmlToBinary(*legacyState.createXml(), legacy);
    restored->setStateInformation(legacy.getData(), static_cast<int>(legacy.getSize()));
    if (std::abs(restored->getParameters()[6]->getValue() - restored->getParameters()[15 * 11 + 6]->getValue()) > 0.0001f)
        return 7;
    std::unique_ptr<juce::AudioProcessorEditor> editor(restored->createEditor());
    if (!editor || editor->getWidth() <= 0) return 6;
    auto* rack = dynamic_cast<rackPreview::Preview*>(editor->getChildComponent(0));
    if (rack == nullptr) return 9;
    auto* preset = &rack->sound;
    auto* category = &rack->category;
    auto* demo = &rack->demo;
    const int french = tooltipCatalog::indexOf("fr");
    rack->language.setSelectedId(french + 1, juce::sendNotificationSync);
    const auto frenchTip = rack->motion.visibleTooltip();
    if (!tooltipCatalog::languages()[static_cast<size_t>(french)].tips[2].contains(frenchTip))
        return 31;
    juce::MemoryBlock localized;
    restored->getStateInformation(localized);
    const auto localizedXml = juce::AudioProcessor::getXmlFromBinary(localized.getData(),
                                                                      static_cast<int>(localized.getSize()));
    if (localizedXml == nullptr || localizedXml->getStringAttribute("tooltipLanguage") != "fr")
        return 32;
    std::cout << "Tooltip language saved in plugin state.\n";
    if (argc == 2 && juce::String(argv[1]) == "--state-check")
    {
        std::cout << "MIDI parts, settings round trip and legacy state restoration passed.\n";
        return 0;
    }

    const auto selectPreset = [&](int id)
    {
        category->setSelectedId(id <= 25 ? (id - 1) / 5 + 1 : id <= 35 ? (id - 26) / 2 + 1 : (id - 36) / 13 + 1, juce::sendNotificationSync);
        preset->setSelectedId(id, juce::sendNotificationSync);
    };
    category->setSelectedId(1, juce::sendNotificationSync);
    if (preset->getNumItems() != 20 || preset->getItemText(0) != "Grave Anchor") return 21;
    category->setSelectedId(2, juce::sendNotificationSync);
    if (preset->getNumItems() != 20 || preset->getItemText(0) != "Cathedral Ash"
        || preset->getSelectedId() != 0) return 22;
    restored->prepareToPlay(44100, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    selectPreset(1);
    demo->onClick();
    double beforeSwitch = 0.0;
    for (int block = 0; block < 16; ++block)
    {
        juce::MidiBuffer empty;
        restored->processBlock(buffer, empty);
        beforeSwitch += buffer.getMagnitude(0, buffer.getNumSamples());
    }
    if (beforeSwitch <= 0.01) return 13;
    selectPreset(8);
    for (int block = 0; block < 16; ++block)
    {
        juce::MidiBuffer empty;
        restored->processBlock(buffer, empty);
        if (buffer.getMagnitude(0, buffer.getNumSamples()) > 0) return 14;
    }
    std::cout << "Changing the preset stopped the playing demo.\n";

    auto* oscillatorNext = dynamic_cast<juce::TextButton*>(rack->osc.getChildComponent(1));
    if (oscillatorNext == nullptr) return 15;
    constexpr int firstOscillatorParameter = 192;
    const auto originalOscillator = restored->getParameters()[firstOscillatorParameter]->getValue();
    oscillatorNext->onClick();
    const auto customOscillator = restored->getParameters()[firstOscillatorParameter]->getValue();
    if (std::abs(customOscillator - originalOscillator) < 0.01f) return 16;
    juce::MemoryBlock rackState;
    restored->getStateInformation(rackState);
    processor->setStateInformation(rackState.getData(), static_cast<int>(rackState.getSize()));
    if (std::abs(processor->getParameters()[firstOscillatorParameter]->getValue() - customOscillator) > 0.0001f)
        return 17;

    const std::array<rackPreview::Module*, 6> treatment {
        &rack->envelope, &rack->filter, &rack->drive, &rack->delay, &rack->reverb, &rack->master
    };
    for (auto* module : treatment)
    {
        auto* next = dynamic_cast<juce::TextButton*>(module->getChildComponent(1));
        if (next == nullptr) return 23;
        next->onClick();
    }
    demo->onClick();
    double rackEnergy = 0;
    juce::AudioBuffer<float> rackAudio(2, 256);
    for (int i = 0; i < 1500; ++i)
    {
        if (i == 350 || i == 700)
        {
            for (size_t j = 0; j < treatment.size() - 1; ++j)
                dynamic_cast<juce::TextButton*>(treatment[j]->getChildComponent(1))->onClick();
        }
        juce::MidiBuffer empty;
        restored->processBlock(rackAudio, empty);
        for (int j = 0; j < rackAudio.getNumSamples(); ++j)
        {
            const float sample = rackAudio.getSample(0, j);
            if (!std::isfinite(sample) || std::abs(sample) > 2.0f) return 24;
            rackEnergy += sample * sample;
        }
    }
    if (rackEnergy < 1.0) return 25;
    demo->onClick();
    {
        juce::MidiBuffer empty;
        restored->processBlock(rackAudio, empty);
    }
    std::cout << "Rack algorithms rendered across the three Bloom modes.\n";

    double previousEnergy = -1.0;
    for (int id = 1; id <= 100; ++id)
    {
        selectPreset(id);
        demo->onClick();
        double energy = 0.0;
        for (int block = 0; block < 3350; ++block)
        {
            juce::MidiBuffer empty;
            restored->processBlock(buffer, empty);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const double sample = buffer.getSample(0, i);
                if (!std::isfinite(sample) || std::abs(sample) > 1.0) return 10;
                energy += sample * sample;
            }
        }
        if (energy < 0.2 || std::abs(previousEnergy - energy) < 0.001) return 11;
        if (buffer.getMagnitude(0, buffer.getNumSamples()) > 0) return 12;
        previousEnergy = energy;
        std::cout << "Bank preset " << id << ", demo energy: " << energy << '\n';
    }
}
