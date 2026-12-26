#include "PluginEditor.h"

namespace cray
{
    FrontPanel::FrontPanel (VocalRiderProcessor& p)
        : processor (p), clock (p.meters), preset (p.presets), graph (p),
          input     ("INPUT",     LedColumn::Style::level, "Level of the voice that enters the plug-in (RMS), with its peak on top."),
          perceived ("PERCEIVED", LedColumn::Style::level, "Perceived level of the voice. The green arrow is TARGET."),
          gain      ("GAIN",      LedColumn::Style::gain,  "Gain applied to the voice now. Up: boost. Down: cut."),
          reduction ("REDUCTION", LedColumn::Style::cut,   "Only the cuts of the rider, from the top down."),
          match         ("MATCH TARGET",   theme::boost, "Sets TARGET to the measured level of this voice, so the rider only corrects the differences. Needs an analyzed take or one second of voice."),
          reset         ("RESET",          theme::amber, "Returns every control to its default value. The analyzed take is kept."),
          bypassTop     ("BYPASS",         theme::cut,   "Turns the rider off with the same latency, so there is no jump in time."),
          perceptual    ("PERCEPTUAL",     theme::amber, "Main mode. Evens out phrases and part of the difference between words, and keeps the expression."),
          ultra         ("ULTRA RIDER",    theme::amber, "Closer control: corrects whole phrases completely and follows each word."),
          analyze       ("ANALYZE",        theme::boost, "Press it and play the song once. The rider learns the complete take and computes a curve that knows what comes next. Press again or stop the song to finish."),
          resetAnalysis ("RESET ANALYSIS", theme::cut,   "Forgets the analyzed take and returns to live detection."),
          live          ("LIVE",           theme::amber, "The rider moves the gain. Nothing is sent to the host."),
          write         ("WRITE",          theme::cut,   "The rider moves the gain and sends it to the host as the parameter RIDER GAIN. You must also turn on automation recording in your DAW. When playback stops it changes to READ."),
          read          ("READ",           theme::boost, "The gain comes only from the host's RIDER GAIN automation, so your edits of the curve are heard."),
          compare       ("A / B",          theme::amber, "Compares two groups of settings. Lit: B. LOOKAHEAD is shared by both."),
          bypass        ("BYPASS",         theme::cut,   "Turns the rider off with the same latency, so there is no jump in time.")
    {
        const auto add = [this] (const char* id, const juce::String& name, juce::StringArray marks, const juce::String& help)
        {
            knobs.add (new RiderKnob (processor.state, id, name, std::move (marks), help));
        };
        add (ids::target,      "TARGET",      { "-40", "-32", "-24", "-16", "-8" }, "Perceived level the voice should have.");
        add (ids::sensitivity, "SENSITIVITY", { "0", "25", "50", "75", "100" },     "How much of the correction is applied. At 0 % the rider does nothing.");
        add (ids::maxBoost,    "MAX BOOST",   { "0", "3", "6", "9", "12" },         "Most the rider can turn the voice up.");
        add (ids::maxCut,      "MAX CUT",     { "0", "3", "6", "9", "12" },         "Most the rider can turn the voice down.");
        add (ids::attack,      "ATTACK",      { "20", "", "85", "", "150" },        "Time to turn the voice down when it gets loud. Used by live detection.");
        add (ids::release,     "RELEASE",     { "80", "", "340", "", "600" },       "Time to turn the voice up when it gets soft. Used by live detection.");
        add (ids::lookahead,   "LOOKAHEAD",   { "5", "", "102", "", "200" },        "How far ahead the rider listens. The host compensates this latency. More time gives a more exact live ride.");
        add (ids::smoothing,   "SMOOTHING",   { "30", "", "165", "", "300" },       "Low: follows every word. High: only slow, wide movements.");

        for (auto* k : knobs)
            addAndMakeVisible (k);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &preset, &cell, &needle, &lamps, &graph, &input, &perceived, &gain, &reduction,
                                                                          &match, &reset, &bypassTop, &perceptual, &ultra, &analyze, &resetAnalysis,
                                                                          &live, &write, &read, &compare, &bypass })
            addAndMakeVisible (c);

        const auto choose = [this] (const char* id, int index) { return [this, id, index] { moveParameter (processor.state, id, (float) index); refresh(); }; };
        perceptual.onClick = choose (ids::mode, 0);
        ultra.onClick      = choose (ids::mode, 1);
        live.onClick       = choose (ids::automation, 0);
        write.onClick      = choose (ids::automation, 1);
        read.onClick       = choose (ids::automation, 2);

        const auto flip = [this] { moveParameter (processor.state, ids::bypass, processor.getBypassParameter()->getValue() > 0.5f ? 0.0f : 1.0f); refresh(); };
        bypass.onClick = bypassTop.onClick = flip;

        match.onClick         = [this] { processor.matchTarget(); refresh(); };
        reset.onClick         = [this] { processor.resetControls(); refresh(); };
        analyze.onClick       = [this] { processor.analyzePressed(); refresh(); };
        resetAnalysis.onClick = [this] { processor.resetAnalysis(); refresh(); };
        compare.onClick       = [this] { processor.toggleCompare(); refresh(); };

        setSize (theme::canvasWidth, theme::canvasHeight);
        place();
        refresh();
        startTimerHz (30);
    }

    FrontPanel::~FrontPanel()   { stopTimer(); }

    void FrontPanel::place()
    {
        preset.setBounds    (606, 24, 300, 44);
        reset.setBounds     (924, 26, 92, 40);
        bypassTop.setBounds (1024, 26, 100, 40);
        cell.setBounds      (450, 18, 150, 56);

        needle.setBounds (54, 90, 250, 178);
        lamps.setBounds  (56, 278, 246, 40);
        match.setBounds  (82, 328, 194, 46);
        graph.setBounds  (310, 90, 572, 288);

        int x = 888;
        for (auto* c : { &input, &perceived, &gain, &reduction })
        {
            c->setBounds (x, 90, 62, 288);
            x += 64;
        }

        for (int i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (56 + 136 * i, 398, 136, 182);

        perceptual.setBounds    (56,  614, 132, 56);
        ultra.setBounds         (194, 614, 132, 56);
        analyze.setBounds       (344, 614, 116, 56);
        resetAnalysis.setBounds (466, 614, 148, 56);
        live.setBounds          (632, 614, 86, 56);
        write.setBounds         (724, 614, 86, 56);
        read.setBounds          (816, 614, 86, 56);
        compare.setBounds       (920, 614, 108, 56);
        bypass.setBounds        (1036, 614, 108, 56);
    }

    void FrontPanel::paint (juce::Graphics& g)
    {
        // The metal is drawn once per zoom level and then reused.
        const float scale = juce::jlimit (0.5f, 4.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! plate.isValid() || std::abs (plateScale - scale) > 0.001f)
        {
            plateScale = scale;
            plate = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
            juce::Graphics pg (plate);
            pg.addTransform (juce::AffineTransform::scale (scale));
            theme::faceplate (pg);

            // Name plate.
            theme::engraved (pg, "CRAY", { 66.0f, 20.0f, 110.0f, 48.0f }, juce::Justification::centredLeft, theme::font (40.0f, true, 0.04f));
            theme::engraved (pg, "LDR",  { 172.0f, 20.0f, 90.0f, 48.0f }, juce::Justification::centredLeft, theme::font (40.0f, true, 0.04f), theme::amber);
            pg.setColour (juce::Colours::black.withAlpha (0.6f));
            pg.fillRect (260.0f, 28.0f, 1.0f, 36.0f);
            pg.setColour (juce::Colours::white.withAlpha (0.12f));
            pg.fillRect (261.0f, 28.0f, 1.0f, 36.0f);
            theme::engraved (pg, "VOCAL RIDER", { 276.0f, 24.0f, 176.0f, 24.0f }, juce::Justification::centredLeft, theme::font (20.0f, true, 0.12f));
            theme::engraved (pg, "PERCEPTUAL GAIN", { 276.0f, 48.0f, 176.0f, 16.0f }, juce::Justification::centredLeft, theme::font (11.0f, false, 0.20f), theme::inkDim);
        }
        g.drawImage (plate, getLocalBounds().toFloat());
    }

    void FrontPanel::refresh()
    {
        const auto now = juce::Time::getMillisecondCounter();
        const float elapsed = lastRefresh == 0 ? 0.033f : juce::jlimit (0.001f, 0.25f, (float) (now - lastRefresh) * 0.001f);
        lastRefresh = now;

        const auto& m = processor.meters;
        const bool playing = clock.isPlaying();
        const bool running = clock.isProcessing();
        const bool bypassed = processor.getBypassParameter()->getValue() > 0.5f;
        const auto settings = processor.getRideSettings();
        const float applied = m.gainDb.load();

        const auto quiet = [running] (float v) { return running ? v : -100.0f; };
        needle.update (quiet (m.perceivedDb.load()), settings.targetDb, elapsed);
        input.update (quiet (m.inputDb.load()), -1000.0f, quiet (m.inputPeakDb.load()));
        perceived.update (quiet (m.perceivedDb.load()), settings.targetDb);
        gain.update (applied);
        reduction.update (juce::jmin (0.0f, applied));
        lamps.update ((SoundClass) m.sound.load(), running);
        graph.update (playing);
        cell.update (bypassed || ! running ? 0.0f : juce::jlimit (0.25f, 1.0f, 0.25f + std::abs (applied) / 8.0f),
                     bypassed ? "BYPASS" : running ? "RUNNING" : "IDLE");
        preset.refresh();

        using Light = LitButton::Light;
        const auto lit = [] (bool on) { return on ? Light::on : Light::off; };

        perceptual.setLight (lit (settings.mode == RideMode::perceptual));
        ultra.setLight (lit (settings.mode == RideMode::ultra));

        const auto state = processor.take.getState();
        analyze.setLight (state == TakeAnalysis::State::armed ? Light::blink : lit (state != TakeAnalysis::State::empty));
        analyze.setCaption (state == TakeAnalysis::State::capturing ? "FINISH" : "ANALYZE");
        resetAnalysis.setEnabled (state != TakeAnalysis::State::empty);

        const auto automation = (AutomationMode) juce::roundToInt (processor.state.getRawParameterValue (ids::automation)->load());
        live.setLight (lit (automation == AutomationMode::live));
        write.setLight (automation != AutomationMode::write ? Light::off : processor.automation.getStatus() == AutomationManager::Status::writing ? Light::on : Light::blink);
        read.setLight (lit (automation == AutomationMode::read));

        compare.setLight (lit (processor.isSlotB()));
        compare.setCaption (processor.isSlotB() ? "A / B : B" : "A / B : A");
        bypass.setLight (lit (bypassed));
        bypassTop.setLight (lit (bypassed));
        match.setEnabled (processor.canMatchTarget());
    }

    //==============================================================================
    VocalRiderEditor::VocalRiderEditor (VocalRiderProcessor& p) : AudioProcessorEditor (p), rider (p), panel (p)
    {
        addAndMakeVisible (panel);
        setLookAndFeel (&look);      // after the panel, so the number boxes of the knobs are rebuilt with it
        setResizable (true, true);
        setResizeLimits (720, 420, 2400, 1400);
        getConstrainer()->setFixedAspectRatio ((double) theme::canvasWidth / theme::canvasHeight);
        setSize (rider.editorSize.x, rider.editorSize.y);
    }

    VocalRiderEditor::~VocalRiderEditor()   { setLookAndFeel (nullptr); }

    void VocalRiderEditor::resized()
    {
        const float scale = juce::jmin ((float) getWidth() / (float) theme::canvasWidth, (float) getHeight() / (float) theme::canvasHeight);
        panel.setTransform (juce::AffineTransform::scale (scale)
                                .translated (((float) getWidth() - theme::canvasWidth * scale) * 0.5f, ((float) getHeight() - theme::canvasHeight * scale) * 0.5f));
        rider.editorSize = { getWidth(), getHeight() };
    }
}
