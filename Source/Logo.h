#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// The #07654 emblem: the real pencil strokes, lifted off the photo of the drawing (docs/logo_drawing.jpg)
// by tools/logo.py into assets/logo.png (and assets/logo_small.png for the window). The image holds the pencil as opacity only; it is painted here in
// graphite grey, so every stroke keeps its own weight, from the hard stem to the faint hatching.
class Logo : public juce::Component
{
public:
    // 'large': the big version (for checking it against the drawing); otherwise the copy made for the window,
    // already shrunk with proper averaging by tools/logo.py, so fine strokes stay soft instead of breaking into dots
    explicit Logo (bool large = false)
    {
        image = large ? juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize)
                      : juce::ImageCache::getFromMemory (BinaryData::logo_small_png, BinaryData::logo_small_pngSize);
        setInterceptsMouseClicks (false, false);
    }

    void setColour (juce::Colour c) { colour = c; repaint(); }

    void paint (juce::Graphics& g) override
    {
        if (! image.isValid()) return;
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setColour (colour);
        g.drawImageWithin (image, 0, 0, getWidth(), getHeight(), juce::RectanglePlacement::centred, true);   // true: paint the pencil in 'colour'
    }

private:
    juce::Image image;
    juce::Colour colour { 0xff84837f };   // graphite grey
};
