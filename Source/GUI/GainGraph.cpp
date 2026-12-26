#include "GainGraph.h"

namespace cray
{
    using juce::Colour;
    namespace Colours = juce::Colours;
    using juce::Rectangle;

    namespace
    {
        juce::String clockText (double seconds)
        {
            const int s = juce::jmax (0, (int) seconds);
            return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        }
    }

    GainGraph::GainGraph (VocalRiderProcessor& p) : processor (p)
    {
        setTitle ("Gain evolution");
        setTooltip ("Orange line: gain applied by the rider. Centre line: 0 dB. Grey line: distance of the voice from TARGET before the rider. "
                    "Dashed lines: MAX BOOST and MAX CUT.");
    }

    Rectangle<float> GainGraph::plot() const
    {
        return getLocalBounds().toFloat().reduced (4.0f).withTrimmedLeft (34.0f).withTrimmedRight (8.0f).withTrimmedTop (26.0f).withTrimmedBottom (26.0f);
    }

    float GainGraph::yFor (float db) const
    {
        const auto r = plot();
        return juce::jmap (juce::jlimit (-rangeDb, rangeDb, db), rangeDb, -rangeDb, r.getY(), r.getBottom());
    }

    void GainGraph::update (bool nowPlaying)
    {
        const auto n = processor.meters.getNumWritten();
        const auto st = processor.take.getState();
        const bool animated = st == TakeAnalysis::State::armed || st == TakeAnalysis::State::capturing;
        if (n != lastPoint || nowPlaying != playing || animated || juce::Time::getMillisecondCounter() / 500 % 2 == 0)
        {
            lastPoint = n;
            playing = nowPlaying;
            repaint();
        }
    }

    void GainGraph::paintGrid (juce::Graphics& g) const
    {
        const auto r = plot();
        g.setFont (theme::font (11.5f));
        for (int db = -12; db <= 12; db += 3)
        {
            const float y = yFor ((float) db);
            const bool labelled = db % 6 == 0;
            g.setColour (theme::ink.withAlpha (db == 0 ? 0.55f : labelled ? 0.13f : 0.06f));
            g.fillRect (r.getX(), y - (db == 0 ? 0.75f : 0.5f), r.getWidth(), db == 0 ? 1.5f : 1.0f);
            if (labelled)
            {
                g.setColour (db == 0 ? theme::ink : theme::inkDim);
                theme::label (g, db > 0 ? "+" + juce::String (db) : juce::String (db), Rectangle<float> (r.getX() - 34.0f, y - 7.0f, 29.0f, 14.0f), juce::Justification::centredRight, false);
            }
        }

        const auto s = processor.getRideSettings();
        const float dash[] { 5.0f, 4.0f };
        for (const auto& limit : { std::pair { s.maxBoostDb, theme::boost }, std::pair { -s.maxCutDb, theme::cut } })
        {
            g.setColour (limit.second.withAlpha (0.55f));
            g.drawDashedLine ({ r.getX(), yFor (limit.first), r.getRight(), yFor (limit.first) }, dash, 2, 1.0f);
        }
    }

    void GainGraph::paintCurve (juce::Graphics& g, const juce::Path& line, float x0, float x1, float strength) const
    {
        const auto r = plot();
        const float zero = yFor (0.0f);
        juce::Path fill (line);
        fill.lineTo (x1, zero);
        fill.lineTo (x0, zero);
        fill.closeSubPath();

        for (const bool up : { true, false })
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion ((up ? r.withBottom (zero) : r.withTop (zero)).getSmallestIntegerContainer());
            const auto c = up ? theme::boost : theme::cut;
            g.setGradientFill ({ c.withAlpha (0.38f * strength), 0.0f, up ? r.getY() : r.getBottom(), c.withAlpha (0.06f * strength), 0.0f, zero, false });
            g.fillPath (fill);
        }

        const auto style = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
        g.setColour (theme::amber.withAlpha (0.13f * strength));
        g.strokePath (line, style (7.0f));
        g.setColour (theme::amber.withAlpha (strength));
        g.strokePath (line, style (2.0f));
    }

    void GainGraph::paintLive (juce::Graphics& g)
    {
        const auto r = plot();
        const auto& meters = processor.meters;
        const auto written = meters.getNumWritten();
        const bool ahead = playing && meters.usingCurve.load();
        const float nowX = ahead ? r.getX() + r.getWidth() * 0.70f : r.getRight();

        constexpr float secondsShown = 10.0f;
        const float pixelsPerHop = r.getWidth() / (secondsShown / (float) hopSeconds);
        constexpr std::uint32_t stride = 4;

        // Vertical lines every second, moving with the audio.
        g.setColour (theme::ink.withAlpha (0.055f));
        for (float x = nowX - (float) (written % 200) * pixelsPerHop; x > r.getX(); x -= 200.0f * pixelsPerHop)
            g.fillRect (x, r.getY(), 1.0f, r.getHeight());

        const auto room = (std::uint32_t) ((nowX - r.getX()) / pixelsPerHop);
        const auto count = juce::jmin (written, room, (std::uint32_t) MeteringSystem::historySize - 64);
        if (count > stride * 2)
        {
            const float target = processor.getRideSettings().targetDb;
            const auto last = written - 1;
            auto index = last - (count - 1);
            index += (stride - index % stride) % stride;          // whole multiples, so the shape does not shimmer while it scrolls

            juce::Path line, voice;
            bool voiceOpen = false, first = true;
            float firstX = 0.0f, lastX = 0.0f;
            for (; index <= last; index = index + stride > last && index != last ? last : index + stride)
            {
                const auto p = meters.getPoint (index);
                const float x = nowX - (float) (last - index) * pixelsPerHop;
                const float y = yFor (p.gainDb);
                if (first)       // a path with a single point still counts as empty in JUCE
                {
                    line.startNewSubPath (x, y);
                    firstX = x;
                    first = false;
                }
                else
                {
                    line.lineTo (x, y);
                }
                lastX = x;

                if (p.voice)
                {
                    const float vy = yFor (p.levelDb - target);
                    if (voiceOpen)  voice.lineTo (x, vy);
                    else            voice.startNewSubPath (x, vy);
                }
                voiceOpen = p.voice;
            }

            g.setColour (theme::ink.withAlpha (0.50f));
            g.strokePath (voice, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            paintCurve (g, line, firstX, lastX, 1.0f);
        }

        if (ahead)
        {
            const double now = meters.songSeconds.load();
            juce::Path next;
            float endX = nowX;
            for (float x = nowX; x <= r.getRight(); x += 3.0f)
            {
                float db = 0.0f;
                if (! processor.take.getCurveAt (now + (x - nowX) / pixelsPerHop * hopSeconds, db))
                    break;
                if (x == nowX)  next.startNewSubPath (x, yFor (db));
                else            next.lineTo (x, yFor (db));
                endX = x;
            }
            if (endX > nowX + 3.0f)
                paintCurve (g, next, nowX, endX, 0.32f);
            g.setColour (theme::ink.withAlpha (0.65f));
            g.fillRect (nowX - 0.75f, r.getY(), 1.5f, r.getHeight());
        }
    }

    void GainGraph::paintOverview (juce::Graphics& g)
    {
        const auto r = plot();
        const double start = processor.take.getStartSeconds(), end = processor.take.getEndSeconds();
        const double length = juce::jmax (0.1, end - start);

        const double steps[] { 1, 2, 5, 10, 15, 30, 60, 120, 300 };
        double step = 600;
        for (const double s : steps)
            if (length / s <= 9.0) { step = s; break; }

        g.setFont (theme::font (10.5f));
        for (double t = std::ceil (start / step) * step; t < end; t += step)
        {
            const float x = r.getX() + (float) ((t - start) / length) * r.getWidth();
            g.setColour (theme::ink.withAlpha (0.08f));
            g.fillRect (x, r.getY(), 1.0f, r.getHeight());
            g.setColour (theme::inkDim);
            if (x < r.getRight() - 34.0f)
                theme::label (g, clockText (t), Rectangle<float> (x + 3.0f, r.getBottom() - 13.0f, 36.0f, 12.0f), juce::Justification::centredLeft, false);
        }

        juce::Path line;
        for (float x = 0.0f; x <= r.getWidth(); x += 1.0f)
        {
            float db = 0.0f;
            processor.take.getCurveAt (start + length * x / r.getWidth(), db);
            if (x == 0.0f)  line.startNewSubPath (r.getX() + x, yFor (db));
            else            line.lineTo (r.getX() + x, yFor (db));
        }
        paintCurve (g, line, r.getX(), r.getRight(), isReading() ? 0.38f : 1.0f);
    }

    bool GainGraph::isReading() const
    {
        const auto status = processor.automation.getStatus();
        return status == AutomationManager::Status::reading || status == AutomationManager::Status::readWithoutData;
    }

    juce::String GainGraph::statusText (Colour& colour) const
    {
        const auto& take = processor.take;
        const auto state = take.getState();
        const bool timeline = processor.meters.hasTimeline.load();
        colour = theme::amber;

        if (processor.getBypassParameter()->getValue() > 0.5f)
        {
            colour = theme::inkDim;
            return "BYPASS: GAIN 0 dB, SAME LATENCY";
        }
        if (state == TakeAnalysis::State::armed)
            return playing && ! timeline ? "ANALYZE: THE HOST GIVES NO SONG POSITION" : "ANALYZE READY: PLAY THE SONG FROM THE START";
        if (state == TakeAnalysis::State::capturing)
            return "ANALYZING " + clockText (take.getCapturedSeconds()) + ": STOP WHEN THE VOICE ENDS";
        if (processor.lastFailedAnalysis != 0 && juce::Time::getMillisecondCounter() - processor.lastFailedAnalysis < 8000)
        {
            colour = theme::cut;
            return "ANALYZE: NO VOICE FOUND IN THAT PASS";
        }

        const juce::String source = take.hasCurve() ? "ANALYZED TAKE " + clockText (take.getEndSeconds() - take.getStartSeconds()) : juce::String ("LIVE DETECTION");
        switch (processor.automation.getStatus())
        {
            case AutomationManager::Status::writeArmed:
                return "WRITE: RECORD AUTOMATION IN YOUR DAW AND PLAY";
            case AutomationManager::Status::writing:
                colour = theme::cut;
                return "SENDING RIDER GAIN TO THE HOST: " + juce::String (processor.automation.getValuesSentInPass()) + " VALUES";
            case AutomationManager::Status::reading:
                colour = theme::boost;
                return "READ: FOLLOWING THE HOST'S RIDER GAIN";
            case AutomationManager::Status::readWithoutData:
                colour = theme::cut;
                return "READ: NO AUTOMATION ARRIVING FROM THE HOST";
            case AutomationManager::Status::live:
            default:
                colour = take.hasCurve() ? theme::boost : theme::inkDim;
                return source;
        }
    }

    void GainGraph::paint (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat().reduced (4.0f);
        theme::recess (g, area, 7.0f);
        paintGrid (g);

        const bool overview = ! playing && processor.take.hasCurve();
        if (overview)  paintOverview (g);
        else           paintLive (g);

        // Header: title, legend and current gain.
        const auto head = area.withHeight (26.0f).reduced (12.0f, 0.0f);
        g.setFont (theme::font (12.5f, true, 0.10f));
        g.setColour (theme::ink);
        theme::label (g, ! overview ? "GAIN" : isReading() ? "ANALYZED CURVE (NOT USED IN READ)" : "GAIN CURVE OF THE TAKE", head, juce::Justification::centredLeft, false);

        if (! overview)
        {
            const float x = head.getX() + 62.0f;
            g.setFont (theme::font (11.0f));
            g.setColour (theme::amber);
            g.fillRect (x, head.getCentreY() - 1.0f, 16.0f, 2.0f);
            g.setColour (theme::ink.withAlpha (0.45f));
            g.fillRect (x + 72.0f, head.getCentreY() - 0.6f, 16.0f, 1.2f);
            g.setColour (theme::inkDim);
            theme::label (g, "Applied", Rectangle<float> (x + 21.0f, head.getY(), 50.0f, head.getHeight()), juce::Justification::centredLeft, false);
            theme::label (g, "Voice vs target", Rectangle<float> (x + 93.0f, head.getY(), 100.0f, head.getHeight()), juce::Justification::centredLeft, false);
        }

        const float db = processor.meters.gainDb.load();
        g.setFont (theme::font (18.0f, true));
        g.setColour (db > 0.05f ? theme::boost : db < -0.05f ? theme::cut : theme::ink);
        theme::label (g, theme::signedDb (db) + " dB", head, juce::Justification::centredRight, false);

        Colour statusColour;
        const auto text = statusText (statusColour);
        const auto foot = area.withTop (area.getBottom() - 25.0f).reduced (12.0f, 0.0f);
        theme::lamp (g, { foot.getX() + 4.0f, foot.getCentreY() }, 3.6f, statusColour, 1.0f);
        g.setFont (theme::font (12.5f, true, 0.05f));
        g.setColour (statusColour);
        theme::label (g, text, foot.withTrimmedLeft (16.0f), juce::Justification::centredLeft);

        theme::glassShine (g, area, 7.0f);
    }
}
