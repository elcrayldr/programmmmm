#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cray::theme
{
    // Everything is drawn in code on a fixed 1200 x 700 canvas that the editor scales. No bitmaps, no borrowed artwork.
    inline constexpr int canvasWidth = 1200, canvasHeight = 700;

    inline const juce::Colour ink      { 0xffe2dccd };     // engraved, paint-filled lettering
    inline const juce::Colour inkDim   { 0xff9a958a };
    inline const juce::Colour amber    { 0xffffa928 };     // CRAY LDR light: the gain itself
    inline const juce::Colour boost    { 0xff5fd9ad };
    inline const juce::Colour cut      { 0xffff6b3d };
    inline const juce::Colour glass    { 0xff0b0d0e };
    inline const juce::Colour metalHi  { 0xff3a3d42 };
    inline const juce::Colour metalLo  { 0xff1a1c1f };

    juce::Font font (float height, bool bold = false, float tracking = 0.0f);

    /** Lettering cut into the metal: a light lower lip under the paint. */
    void engraved (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification, const juce::Font&, juce::Colour = ink);

    /** Text in the current font. While textAudit points to a list, every text wider than its place is added to it: that is
        how the tests make sure nothing is cut. */
    void label (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification, bool mayShorten = false);
    extern juce::StringArray* textAudit;

    /** Sunken window with a bevel, used behind displays and meters. */
    void recess (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour fill = glass);

    /** Reflection of the glass in front of a display. */
    void glassShine (juce::Graphics&, juce::Rectangle<float>, float corner);

    void screw (juce::Graphics&, juce::Point<float> centre, float radius, float angle);

    /** Round indicator lamp. level 0..1 */
    void lamp (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour, float level);

    /** Brushed metal grain, generated once. */
    const juce::Image& brushedGrain();

    /** The complete static front panel. */
    void faceplate (juce::Graphics&);

    juce::String signedDb (float db, int decimals = 1);
}
