#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// The #07654 emblem, redrawn from the pencil drawing. Every coordinate below is measured on the
// drawing (in its own pixels, the drawing spans about x 560..1120, y 450..1580) and scaled to fit,
// so the shapes keep the drawing's exact proportions. Drawn in the UI's light colour.
class Logo : public juce::Component
{
public:
    void setColour (juce::Colour c) { colour = c; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const juce::Rectangle<float> art (560.0f, 450.0f, 570.0f, 1130.0f);   // the drawing's extent
        const auto box = getLocalBounds().toFloat().reduced (1.0f);
        const float scale = juce::jmin (box.getWidth() / art.getWidth(), box.getHeight() / art.getHeight());
        const auto toScreen = juce::AffineTransform::translation (-art.getX(), -art.getY())
                                  .scaled (scale)
                                  .translated (box.getCentreX() - art.getWidth() * scale * 0.5f, box.getCentreY() - art.getHeight() * scale * 0.5f);

        // stroke a path drawn in drawing pixels; 'width' is the pencil line's width on the drawing
        auto stroke = [&] (juce::Path p, float width, float alpha = 1.0f)
        {
            p.applyTransform (toScreen);
            g.setColour (colour.withMultipliedAlpha (alpha));
            g.strokePath (p, juce::PathStrokeType (juce::jmax (0.8f, width * scale), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        auto line = [] (float x1, float y1, float x2, float y2) { juce::Path p; p.startNewSubPath (x1, y1); p.lineTo (x2, y2); return p; };

        // a smooth line through points measured on the drawing (Catmull-Rom, turned into cubic curves)
        auto smooth = [] (std::initializer_list<juce::Point<float>> pts)
        {
            std::vector<juce::Point<float>> v (pts);
            juce::Path p;
            p.startNewSubPath (v.front());
            for (size_t i = 0; i + 1 < v.size(); ++i)
            {
                const auto p0 = v[i == 0 ? 0 : i - 1], p1 = v[i], p2 = v[i + 1], p3 = v[juce::jmin (v.size() - 1, i + 2)];
                p.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
            }
            return p;
        };

        // feathered tuft (upper right): fine strokes from the bottom of the tuft fanning up and out
        {
            const float tips[][2] = { { 930, 690 }, { 945, 672 }, { 962, 668 }, { 980, 660 }, { 1000, 655 }, { 1018, 650 }, { 1035, 648 },
                                      { 1052, 652 }, { 1068, 655 }, { 1085, 650 }, { 1100, 645 }, { 1112, 648 }, { 1104, 680 },
                                      { 1095, 712 }, { 1085, 745 }, { 1075, 775 }, { 1065, 805 }, { 1050, 835 } };
            int i = 0;
            for (auto& t : tips)
            {
                const float bx = 968.0f + (float) (i % 3) * 6.0f, by = 955.0f - (float) (i % 4) * 22.0f;   // the strokes start along the circle's edge
                juce::Path p;
                p.startNewSubPath (bx, by);
                p.quadraticTo ((bx + t[0]) * 0.5f - 12.0f, (by + t[1]) * 0.5f + 10.0f, t[0], t[1]);   // a slight bow, like a brush
                stroke (p, 2.2f, 0.55f);
                ++i;
            }
        }

        // the circle
        {
            juce::Path p;
            p.addEllipse (572.0f, 750.0f, 390.0f, 400.0f);
            stroke (p, 5.0f);
        }

        // the long curve: from the top left, through the top cross, hugging the circle's right side, out past the bottom cross
        // (points measured along the pencil line on the drawing)
        stroke (smooth ({ { 625, 530 }, { 689, 560 }, { 738, 590 }, { 778, 620 }, { 810, 650 }, { 838, 680 }, { 860, 705 },
                          { 881, 740 }, { 898, 770 }, { 925, 810 }, { 948, 860 }, { 962, 920 }, { 968, 990 }, { 966, 1050 },
                          { 955, 1090 }, { 940, 1130 }, { 927, 1160 }, { 913, 1190 }, { 901, 1220 }, { 888, 1250 }, { 871, 1280 },
                          { 850, 1310 }, { 826, 1340 }, { 799, 1370 }, { 763, 1397 }, { 728, 1428 }, { 678, 1458 }, { 645, 1476 } }), 6.0f);

        // the small tick inside the circle, near the top right
        {
            juce::Path p;
            p.startNewSubPath (883.0f, 792.0f);
            p.quadraticTo (918.0f, 820.0f, 910.0f, 860.0f);
            stroke (p, 3.0f, 0.85f);
        }

        // the stem and its two crossbars
        {
            stroke (smooth ({ { 736, 455 }, { 742, 700 }, { 750, 1000 }, { 757, 1160 }, { 759, 1568 } }), 8.0f);
            stroke (line (628.0f, 592.0f, 852.0f, 578.0f), 7.0f);
            stroke (line (650.0f, 1396.0f, 880.0f, 1387.0f), 6.0f);
        }

        // the three lines fanning down to a point under the circle: the left one heavier at the top, like the pencil stroke
        {
            juce::Path left;
            left.startNewSubPath (626.0f, 664.0f);
            left.lineTo (645.0f, 655.0f);
            left.lineTo (760.0f, 1235.0f);
            left.lineTo (754.0f, 1236.0f);
            left.closeSubPath();
            left.applyTransform (toScreen);
            g.setColour (colour);
            g.fillPath (left);
            stroke (line (636.0f, 662.0f, 757.0f, 1235.0f), 5.0f);
            stroke (line (872.0f, 645.0f, 758.0f, 1215.0f), 6.0f);
        }
    }

private:
    juce::Colour colour { 0xffe4e6ea };
};
