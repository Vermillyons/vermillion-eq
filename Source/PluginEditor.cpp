#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;
namespace
{
constexpr int W = 1280; constexpr float pif = MathConstants<float>::pi;
const Colour ink (0xfff1e8d9), warm (0xfffff1dc), red (0xffff5b36), glassText (0xffcfc8bc), dim (0xffa39c90), offDot (0xff4c494c);
const Colour bandColour[4] { Colour (0xffff4f6c), Colour (0xffff5b36), Colour (0xffff9a70), Colour (0xffffd09a) };
const char* const bandName[4] { "Low", "Low mid", "High mid", "High" };
Point<float> polar (Point<float> c, float r, float deg) { const auto t = deg * pif / 180.0f; return { c.x + r * std::sin (t), c.y - r * std::cos (t) }; }
void disc (Graphics& g, Point<float> c, float r) { g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c)); }
void write (Graphics& g, const String& s, float x, float baseline, const Font& f, Justification j = Justification::centred, float w = 400)
{ g.setFont (f); const float left = j == Justification::left ? x : j == Justification::right ? x - w : x - w * 0.5f; g.drawText (s, Rectangle<float> (left, baseline - f.getAscent(), w, f.getHeight()), j.getOnlyHorizontalFlags() | Justification::top, false); }
void engrave (Graphics& g, const String& s, float x, float y, const Font& f, Colour c = ink, Justification j = Justification::centred, float w = 400)
{ g.setColour (Colours::black.withAlpha (0.7f * c.getFloatAlpha())); write (g, s, x, y - 1, f, j, w); g.setColour (c); write (g, s, x, y, f, j, w); }
void glow (Graphics& g, Point<float> c, float r, Colour col, float alpha) { g.setGradientFill (ColourGradient (col.withAlpha (alpha), c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true)); disc (g, c, r); }
void lampDot (Graphics& g, Point<float> c, Colour col, bool on) { if (on) glow (g, c, 13, col, 0.75f); g.setColour (on ? col : offDot); disc (g, c, 4.5f); if (on) { g.setColour (Colours::white.withAlpha (0.55f)); g.fillEllipse (c.x - 2.2f, c.y - 3.2f, 4.4f, 2.6f); } }
void ring (Graphics& g, Point<float> c, float r, int n, float zero, float v, Colour col, float size)
{
    for (int i = 0; i < n; ++i)
    {
        const float q = (float) i / (float) (n - 1), half = 0.5f / (float) (n - 1); const bool lit = std::abs (v - zero) > 0.004f && q >= jmin (v, zero) - half && q <= jmax (v, zero) + half, hub = std::abs (q - zero) < 0.6f * half;
        const auto p = polar (c, r, -135 + 270 * q); if (lit && size > 2) glow (g, p, size * 3.2f, col, 0.5f);
        g.setColour (lit ? col : hub ? Colour (0xffe9dfcd) : offDot); disc (g, p, lit || hub ? size : size * 0.72f);
    }
}
String pretty (String s) { return s.replaceCharacter ('-', (juce_wchar) 0x2212); }
void focusRing (Graphics& g, const Component& c, float r = 8) { if (c.hasKeyboardFocus (false) && ! c.isMouseOverOrDragging()) { g.setColour (red.withAlpha (0.9f)); g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1.5f), r, 1.5f); } }
constexpr float X (double hz) { return (float) (std::log (hz / 14) / std::log (3000.0)); }
struct ValueRole : AccessibilityValueInterface
{
    ValueRole (RangedAudioParameter& p, std::function<void (float)> f) : param (p), setter (std::move (f)) {}
    bool isReadOnly() const override { return false; } double getCurrentValue() const override { return param.convertFrom0to1 (param.getValue()); } String getCurrentValueAsString() const override { return param.getCurrentValueAsText(); }
    void setValue (double v) override { setter ((float) v); } void setValueAsString (const String& s) override { setter (param.convertFrom0to1 (param.getValueForText (s))); }
    AccessibleValueRange getRange() const override { const auto r = param.getNormalisableRange(); return { { r.start, r.end }, jmax (0.01, (double) r.interval) }; }
    RangedAudioParameter& param; std::function<void (float)> setter;
};
}

Look::Look()
{
    medium = Typeface::createSystemTypefaceFor (BinaryData::Barlow_500Medium_ttf, BinaryData::Barlow_500Medium_ttfSize); semi = Typeface::createSystemTypefaceFor (BinaryData::Barlow_600SemiBold_ttf, BinaryData::Barlow_600SemiBold_ttfSize);
    tenor = Typeface::createSystemTypefaceFor (BinaryData::TenorSans_400Regular_ttf, BinaryData::TenorSans_400Regular_ttfSize);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1b1a1c)); setColour (PopupMenu::textColourId, Colour (0xfff5f0e8)); setColour (PopupMenu::headerTextColourId, glassText);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff39363a)); setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1b1a1c)); setColour (TooltipWindow::textColourId, ink); setColour (TooltipWindow::outlineColourId, Colour (0xff403d40));
    setColour (TextEditor::backgroundColourId, Colour (0xff0c0b0d)); setColour (TextEditor::textColourId, warm); setColour (TextEditor::outlineColourId, red); setColour (TextEditor::focusedOutlineColourId, red); setColour (TextEditor::highlightColourId, red.withAlpha (0.4f)); setColour (CaretComponent::caretColourId, red);
}
Font Look::text (float px, bool bold) const { return Font (FontOptions().withTypeface (bold ? semi : medium).withPointHeight (px)); }
Font Look::title (float px) const { return Font (FontOptions().withTypeface (tenor).withPointHeight (px)); }

//============================================================================== knob faces
void KnobArt::make (float diameter, int ridges, float pixels)
{
    d = diameter; const int n = jmax (8, roundToInt (diameter * pixels * 1.5f));
    face = Image (Image::ARGB, n, n, true); edge = Image (Image::ARGB, n, n, true);
    static const Colour metal[] { Colour (0xffb9a98d), Colour (0xfffff5e0), Colour (0xffc2b296), Colour (0xff8d7e66), Colour (0xffd9cab0), Colour (0xfffffaf0), Colour (0xffbcac90), Colour (0xff94856d), Colour (0xffb9a98d) };
    Random rnd (3); std::vector<float> groove ((size_t) n + 1); for (auto& v : groove) v = 0.965f + 0.07f * rnd.nextFloat(); // fine lathe marks
    Image::BitmapData f (face, Image::BitmapData::writeOnly), e (edge, Image::BitmapData::writeOnly);
    for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x)
    {
        const float dx = (float) x + 0.5f - (float) n * 0.5f, dy = (float) y + 0.5f - (float) n * 0.5f; float a = std::atan2 (dx, -dy) / (2 * pif); if (a < 0) a += 1;
        const float q = std::fmod (a + 1 - 20.0f / 360.0f, 1.0f) * 8; const int k = jmin (7, (int) q); const auto c = metal[k].interpolatedWith (metal[k + 1], q - (float) k); const float m = groove[(size_t) jmin (n, (int) std::sqrt (dx * dx + dy * dy))];
        f.setPixelColour (x, y, Colour::fromFloatRGBA (jmin (1.0f, c.getFloatRed() * m), jmin (1.0f, c.getFloatGreen() * m), jmin (1.0f, c.getFloatBlue() * m), 1));
        const float s = 0.5f + 0.5f * std::tanh (3 * std::sin (2 * pif * a * (float) ridges)); e.setPixelColour (x, y, Colour (0xff4d4436).interpolatedWith (Colour (0xffdccdb1), s));
    }
}
void KnobArt::draw (Graphics& g, Point<float> c, float deg) const
{
    const float R = d * 0.5f, s = d / (float) face.getWidth(); const bool big = d > 80; const float in = big ? 7.0f : 4.0f, top = R - in - (big ? 3.0f : 0.8f);
    { const Point<float> sc (c.x + 2, c.y + R * 0.24f); ColourGradient sh (Colours::black.withAlpha (0.75f), sc.x, sc.y, Colours::transparentBlack, sc.x + R * 1.28f, sc.y, true); sh.addColour (0.72, Colours::black.withAlpha (0.5f)); g.setGradientFill (sh); disc (g, sc, R * 1.28f); }
    auto put = [&] (const Image& im, float r, float turn) { g.setFillType (FillType (im, AffineTransform::translation ((float) -im.getWidth() * 0.5f, (float) -im.getHeight() * 0.5f).scaled (s).rotated (turn * pif / 180).translated (c))); disc (g, c, r); };
    put (edge, R, deg);
    { ColourGradient sh (Colours::white.withAlpha (0.3f), c.x, c.y - R, Colours::black.withAlpha (0.55f), c.x, c.y + R, false); sh.addColour (0.4, Colours::transparentWhite); g.setGradientFill (sh); disc (g, c, R); }
    g.setGradientFill (ColourGradient (Colour (0xfffff6e3), c.x, c.y - R, Colour (0xff6f6351), c.x, c.y + R, false)); disc (g, c, R - in);
    put (face, top, 0);
    { ColourGradient v (Colours::transparentBlack, c.x, c.y, Colours::black.withAlpha (0.22f), c.x + top, c.y, true); v.addColour (0.8, Colours::transparentBlack); g.setGradientFill (v); disc (g, c, top); }
    Path p; p.addRoundedRectangle (big ? -2.0f : -1.5f, -top + (big ? 6.0f : 3.0f), big ? 4.0f : 3.0f, big ? 24.0f : 12.0f, 1.8f); const auto at = AffineTransform::rotation (deg * pif / 180).translated (c);
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (1.4f), at); g.setColour (Colour (0xfff0401c)); g.fillPath (p, at);
}

//============================================================================== knob
Knob::Knob (Panel& p, const String& i, const String& l, Colour c, bool b) : panel (p), id (i), label (l), colour (c), big (b), gain (i[0] == 'g'), param (*p.proc.params.getParameter (i)), attach (param, [this] (float v) { value = v; repaint(); })
{ setTitle (param.getName (40)); setTooltip ("Double-click to type a value. Alt-click to reset."); setWantsKeyboardFocus (true); setMouseCursor (MouseCursor::UpDownResizeCursor); attach.sendInitialUpdate(); }
Range<float> Knob::range() const { if (gain && panel.proc.value ("focus") > 0.5f) return { -6, 6 }; const auto r = param.getNormalisableRange(); return { r.start, r.end }; }
float Knob::position() const { const auto r = range(); return jlimit (0.0f, 1.0f, (value - r.getStart()) / r.getLength()); }
void Knob::paint (Graphics& g)
{
    const float q = position(), deg = -135 + 270 * q, zero = id == "drive" || id == "colour" ? 0.0f : 0.5f; auto& lk = panel.look; const auto txt = pretty (param.getCurrentValueAsText());
    if (big) { const Point<float> c (94, 90); ring (g, c, 76, 31, zero, q, colour, 2.3f); panel.bigArt.draw (g, c, deg);
        const auto num = txt.upToFirstOccurrenceOf (" ", false, false); const auto f1 = lk.text (21, true), f2 = lk.text (14); const float w1 = GlyphArrangement::getStringWidth (f1, num), w2 = GlyphArrangement::getStringWidth (f2, " dB"), x = 94 - (w1 + w2) * 0.5f; engrave (g, num, x, 177, f1, ink, Justification::left, 100); engrave (g, " dB", x + w1, 177, f2, ink, Justification::left, 40); }
    else { const Point<float> c (48, 50); ring (g, c, 33, 13, zero, q, colour, 1.9f); panel.smallArt.draw (g, c, deg);
        const auto v = txt.replace (" oct", ""); const auto f1 = lk.text (14), f2 = lk.text (14, true); const float w1 = GlyphArrangement::getStringWidth (f1, label + " "), w2 = GlyphArrangement::getStringWidth (f2, v), x = 48 - (w1 + w2) * 0.5f; engrave (g, label + " ", x, 103, f1, ink, Justification::left, 80); engrave (g, v, x + w1, 103, f2, ink, Justification::left, 60); }
    focusRing (g, *this);
}
void Knob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (e.mods.isAltDown()) { panel.proc.remember (id); attach.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); return; }
    from = position(); lastY = e.y; dragging = false;
}
void Knob::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isAltDown() || e.mods.isPopupMenu()) return;
    if (! dragging) { if (std::abs (e.getDistanceFromDragStartY()) < 2) return; dragging = true; panel.proc.remember (id); attach.beginGesture(); }
    from = jlimit (0.0f, 1.0f, from + (float) (lastY - e.y) / (e.mods.isShiftDown() ? 1000.0f : 200.0f)); lastY = e.y; attach.setValueAsPartOfGesture (range().getStart() + from * range().getLength());
}
void Knob::mouseUp (const MouseEvent&) { if (dragging) attach.endGesture(); dragging = false; }
void Knob::nudge (float by) { panel.proc.remember (id, true); attach.setValueAsCompleteGesture (range().clipValue (value + by)); }
void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { if (w.deltaY != 0) nudge ((w.deltaY * (w.isReversed ? -1.0f : 1.0f) > 0 ? 1.0f : -1.0f) * range().getLength() / (e.mods.isShiftDown() ? 240.0f : 60.0f)); }
bool Knob::keyPressed (const KeyPress& k)
{
    const float s = range().getLength() / 120; if (k == KeyPress::upKey || k == KeyPress::rightKey) { nudge (s); return true; } if (k == KeyPress::downKey || k == KeyPress::leftKey) { nudge (-s); return true; }
    if (k == KeyPress::returnKey) { mouseDoubleClick (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, this, this, {}, {}, {}, 1, false)); return true; } return false;
}
void Knob::mouseDoubleClick (const MouseEvent&)
{
    entry = std::make_unique<TextEditor>(); entry->setLookAndFeel (&panel.look); addAndMakeVisible (*entry); entry->setFont (panel.look.text (big ? 18.0f : 14.0f, true)); entry->setJustification (Justification::centred);
    entry->setBounds (big ? Rectangle<int> (50, 156, 88, 28) : Rectangle<int> (12, 86, 72, 24)); entry->setText (param.getCurrentValueAsText().upToFirstOccurrenceOf (" ", false, false).trimCharactersAtEnd ("%"), false); entry->selectAll(); entry->grabKeyboardFocus();
    auto finish = [this] (bool keep) { if (entry == nullptr) return; const auto t = entry->getText(); auto gone = std::shared_ptr<TextEditor> (entry.release()); gone->setVisible (false); gone->onFocusLost = nullptr; MessageManager::callAsync ([gone] { gone->setLookAndFeel (nullptr); });
        if (keep && t.containsAnyOf ("0123456789")) { panel.proc.remember (id); attach.setValueAsCompleteGesture (param.convertFrom0to1 (param.getValueForText (t))); } };
    entry->onReturnKey = [finish] { finish (true); }; entry->onFocusLost = [finish] { finish (true); }; entry->onEscapeKey = [finish] { finish (false); };
}
std::unique_ptr<AccessibilityHandler> Knob::createAccessibilityHandler() { return std::make_unique<AccessibilityHandler> (*this, AccessibilityRole::slider, AccessibilityActions(), AccessibilityHandler::Interfaces { std::make_unique<ValueRole> (param, [this] (float v) { panel.proc.remember (id); attach.setValueAsCompleteGesture (v); }) }); }

//============================================================================== selector
Selector::Selector (Panel& p, const String& i, const String& l, StringArray m) : panel (p), id (i), label (l), marks (std::move (m)), param (*p.proc.params.getParameter (i)), attach (param, [this] (float v) { index = roundToInt (v); repaint(); })
{ setTitle (param.getName (40)); setWantsKeyboardFocus (true); setMouseCursor (MouseCursor::PointingHandCursor); attach.sendInitialUpdate(); }
float Selector::angle (int i) const { const int n = marks.size(); return ((float) i - (float) (n - 1) * 0.5f) * (n == 2 ? 72.0f : n == 3 ? 56.0f : 50.0f); }
Point<float> Selector::mark (int i) const { return polar ({ 48, 50 }, 37, angle (i)); }
void Selector::paint (Graphics& g)
{
    panel.smallArt.draw (g, { 48, 50 }, angle (index)); const auto f = panel.look.text (13, true);
    for (int i = 0; i < marks.size(); ++i) { const auto p = mark (i); engrave (g, marks[i], p.x, p.y + 3, f, ink.withAlpha (i == index ? 1.0f : 0.62f), Justification::centred, 40); }
    engrave (g, label, 48, 103, panel.look.text (14)); focusRing (g, *this);
}
void Selector::choose (int i) { if (i == index) return; panel.proc.remember (id); attach.setValueAsCompleteGesture ((float) i); }
void Selector::mouseDown (const MouseEvent& e) { const auto at = e.position; for (int i = 0; i < marks.size(); ++i) if (at.getDistanceFrom (mark (i)) < 15 && at.getDistanceFrom ({ 48, 50 }) > 25) { choose (i); return; } choose (((e.mods.isAnyModifierKeyDown() ? index - 1 : index + 1) + marks.size()) % marks.size()); }
bool Selector::keyPressed (const KeyPress& k) { if (k == KeyPress::upKey || k == KeyPress::rightKey) { choose (jmin (marks.size() - 1, index + 1)); return true; } if (k == KeyPress::downKey || k == KeyPress::leftKey) { choose (jmax (0, index - 1)); return true; } return false; }
std::unique_ptr<AccessibilityHandler> Selector::createAccessibilityHandler() { return std::make_unique<AccessibilityHandler> (*this, AccessibilityRole::slider, AccessibilityActions(), AccessibilityHandler::Interfaces { std::make_unique<ValueRole> (param, [this] (float v) { choose (roundToInt (v)); }) }); }

//============================================================================== buttons
Push::Push (Panel& p, const String& t, Kind k, Colour c) : Button (t), panel (p), kind (k), colour (c) { setWantsKeyboardFocus (true); setMouseCursor (MouseCursor::PointingHandCursor); setTitle (t); }
void Push::paintButton (Graphics& g, bool over, bool)
{
    auto& lk = panel.look; const auto r = getLocalBounds().toFloat(); const auto c = r.getCentre(); const float a = isEnabled() ? 1.0f : 0.4f; const auto t = getButtonText();
    if (over && isEnabled() && kind >= glass) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, kind >= left ? r.getHeight() * 0.5f : 8.0f); }
    if (kind == glass) { g.setColour ((lit ? Colour (0xffff8a66) : glassText).withMultipliedAlpha (a)); write (g, t, c.x, c.y + 5.3f, lk.text (15), Justification::centred, r.getWidth()); }
    else if (kind == name) { g.setColour (Colour (0xfff5f0e8)); write (g, t, c.x, c.y + 7, lk.title (20), Justification::centred, r.getWidth()); }
    else if (kind == left || kind == right) { const float d = kind == left ? 1.0f : -1.0f; Path p; p.startNewSubPath (c.x + 3 * d, c.y - 6); p.lineTo (c.x - 3 * d, c.y); p.lineTo (c.x + 3 * d, c.y + 6); g.setColour (glassText); g.strokePath (p, { 1.4f, PathStrokeType::curved, PathStrokeType::rounded }); }
    else if (kind == lamp) { const auto f = lk.title (18); const float w = GlyphArrangement::getStringWidth (f, t), x = c.x - (w + 19) * 0.5f; lampDot (g, { x + 4.5f, c.y }, colour, lit); engrave (g, t, x + 19, c.y + 6, f, ink, Justification::left, 200); }
    else if (kind == lampRight) { lampDot (g, { 14, c.y }, colour, lit); const auto f = lk.title (17); const float w = GlyphArrangement::getStringWidth (f, t); engrave (g, t, 30, c.y + 6, f, ink, Justification::left, 200); engrave (g, extra, 42 + w, c.y + 5.5f, lk.text (15, true), ink, Justification::left, 140); }
    else if (kind == power)
    {
        const Point<float> k (r.getRight() - 24, c.y); engrave (g, t, k.x - 34, c.y + 6, lk.title (17), ink, Justification::right, 100); KnobArt n; glow (g, { k.x, k.y + 5 }, 27, Colours::black, 0.7f);
        g.setGradientFill (ColourGradient (Colour (0xfffff6e3), k.x, k.y - 20, Colour (0xff6f6351), k.x, k.y + 20, false)); disc (g, k, 20); const auto& im = panel.smallArt.face; const float s = 36.0f / (float) im.getWidth();
        g.setFillType (FillType (im, AffineTransform::translation ((float) -im.getWidth() * 0.5f, (float) -im.getHeight() * 0.5f).scaled (s).translated (k))); disc (g, k, 17); if (lit) glow (g, k, 19, red, 0.8f); g.setColour (lit ? red : Colour (0xff2a1512)); disc (g, k, 8); if (lit) { g.setColour (Colours::white.withAlpha (0.5f)); g.fillEllipse (k.x - 4, k.y - 6, 8, 4.5f); }
    }
    else if (kind == key)
    {
        const auto b = r.reduced (0.5f, 0); g.setGradientFill (lit ? ColourGradient (Colour (0xff232225), 0, b.getY(), Colour (0xff313034), 0, b.getBottom(), false) : ColourGradient (Colour (over ? 0xff525055 : 0xff47454a), 0, b.getY(), Colour (0xff29282b), 0, b.getBottom(), false)); g.fillRoundedRectangle (b, 7);
        g.setColour (lit ? Colours::black.withAlpha (0.4f) : Colours::white.withAlpha (0.26f)); g.drawLine (b.getX() + 7, b.getY() + 0.7f, b.getRight() - 7, b.getY() + 0.7f, 1);
        if (lit) { for (int i = 5; i > 0; --i) { g.setColour (red.withAlpha (0.09f)); g.fillRoundedRectangle (Rectangle<float> (14, 3).withCentre ({ c.x, 7.5f }).expanded ((float) i * 1.7f), 2 + (float) i * 1.7f); } }
        g.setColour (lit ? red : Colour (0xff1a191b)); g.fillRoundedRectangle (Rectangle<float> (14, 3).withCentre ({ c.x, 7.5f }), 1.5f); g.setColour (ink); write (g, t, c.x, 29, lk.text (14, true), Justification::centred, r.getWidth());
    }
    focusRing (g, *this);
}

//============================================================================== graph
Graph::Graph (Panel& p) : panel (p) { setTitle ("Frequency response"); setBufferedToImage (false); }
static float yOf (double dB, float h) { return h * (float) (0.5 - dB / 32); }
Point<float> Graph::node (int b) const { return { jlimit (0.02f, 0.98f, X (ve::bandHz (b, s.choice[(size_t) b]))) * (float) getWidth(), yOf (s.gain[(size_t) b], (float) getHeight()) }; }
int Graph::nodeAt (Point<float> p) const { int best = -1; float d = 22; for (int i = 0; i < 4; ++i) if (const float e = p.getDistanceFrom (node (i)); e < d) { d = e; best = i; } return best; }
void Graph::refresh()
{
    const auto n = panel.proc.settings(); const float w = (float) getWidth(), h = (float) getHeight(); bool dirty = false;
    if (first || n.gain != s.gain || n.width != s.width || n.choice != s.choice || n.on != s.on || n.colour != s.colour || n.preamp != s.preamp || n.lowCut != s.lowCut || n.highCut != s.highCut || n.slope != s.slope)
    {
        first = false; s = n; dirty = true; for (auto& p : petals) p.clear(); total.clear();
        const auto sp = ve::span (ve::spanLo[(size_t) s.choice[2]], ve::spanHi[(size_t) s.choice[2]], s.gain[2], s.width[2]); constexpr int N = 260;
        for (int i = 0; i <= N; ++i)
        {
            const double f = 14 * std::pow (3000.0, (double) i / N); const float x = w * (float) i / N; double t = s.preamp ? ve::db (ve::shelfPower (f / ve::liftHz, ve::liftDb (s.colour * 0.01))) : 0;
            if (s.lowCut) t += ve::db (ve::cutPower (ve::lowCutHz[(size_t) s.lowCut] / f, s.slope + 1)); if (s.highCut) t += ve::db (ve::cutPower (f / ve::highCutHz[(size_t) s.highCut], s.slope + 1));
            for (int b = 0; b < 4; ++b) { const auto k = (size_t) b; const double d = b == 2 ? ve::spanDb (f, sp) : ve::db (ve::bellPower (f / ve::bandHz (b, s.choice[k]), s.gain[k], s.width[k])); if (s.on[k]) t += d; if (i == 0) petals[b].startNewSubPath (0, h * 0.5f); petals[b].lineTo (x, yOf (d, h)); }
            const float y = jlimit (-20.0f, h + 20, yOf (t, h)); if (i == 0) total.startNewSubPath (x, y); else total.lineTo (x, y);
        }
        for (auto& p : petals) { p.lineTo (w, h * 0.5f); p.closeSubPath(); }
    }
    if (picture != panel.proc.pictures)
    {
        picture = panel.proc.pictures; dirty = true; auto draw = [&] (Path& p, const auto& v, bool shut) { p.clear(); if (shut) p.startNewSubPath (0, h + 2); for (int i = 0; i < ve::Analyser::points; ++i) { const float x = w * (float) i / (ve::Analyser::points - 1), y = jmin (h + 2, h * -(v[(size_t) i] + 12) / 78); if (i == 0 && ! shut) p.startNewSubPath (x, y); else p.lineTo (x, y); } if (shut) { p.lineTo (w, h + 2); p.closeSubPath(); } };
        draw (before, panel.proc.analyser.before, true); draw (after, panel.proc.analyser.after, false);
    }
    if (dirty) repaint();
}
void Graph::paint (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(); auto& lk = panel.look; const float dimmed = panel.power.lit ? 1.0f : 0.4f;
    g.setColour (Colours::white.withAlpha (0.055f)); for (double f : { 20., 50., 100., 200., 500., 1000., 2000., 5000., 10000., 20000. }) g.drawVerticalLine (roundToInt (X (f) * w), 0, h); for (int d : { 12, 6, -6, -12 }) g.drawHorizontalLine (roundToInt (yOf (d, h)), 0, w);
    g.setColour (Colours::white.withAlpha (0.2f)); g.drawHorizontalLine (roundToInt (h * 0.5f), 0, w);
    g.setColour (Colours::white.withAlpha (0.055f)); g.fillPath (before); g.setColour (Colours::white.withAlpha (0.26f)); g.strokePath (after, PathStrokeType (1.1f, PathStrokeType::curved));
    for (int b = 0; b < 4; ++b) { const float a = (s.on[(size_t) b] ? 1.0f : 0.15f) * dimmed; const auto r = petals[b].getBounds(); if (r.getHeight() < 0.5f) continue; const bool up = s.gain[(size_t) b] > 0; ColourGradient c (bandColour[b].withAlpha (0.62f * a), 0, up ? r.getY() : r.getBottom(), bandColour[b].withAlpha (0.06f * a), 0, h * 0.5f, false); g.setGradientFill (c); g.fillPath (petals[b]); }
    for (auto [t, a] : { std::pair<float, float> { 22, 0.05f }, { 16, 0.07f }, { 11, 0.1f }, { 7, 0.16f }, { 4.5f, 0.25f } }) { g.setColour (red.withAlpha (a * dimmed)); g.strokePath (total, { t, PathStrokeType::curved, PathStrokeType::rounded }); }
    g.setColour (Colour (0xfffff6ea).withAlpha (dimmed)); g.strokePath (total, { 2.3f, PathStrokeType::curved, PathStrokeType::rounded });
    g.setColour (dim); for (double f : { 20., 50., 100., 200., 500., 1000., 2000., 5000., 10000., 20000. }) write (g, f >= 1000 ? String (roundToInt (f / 1000)) + "k" : String (roundToInt (f)), X (f) * w, h - 8, lk.text (13), Justification::centred, 50);
    for (int d : { 12, 6, -6, -12 }) write (g, pretty ((d > 0 ? "+" : "") + String (d)), 6, yOf (d, h) + 4.5f, lk.text (13), Justification::left, 40);
    for (int b = 0; b < 4; ++b) { const auto p = node (b); const float a = (s.on[(size_t) b] ? 1.0f : 0.4f) * dimmed; glow (g, p, 26, bandColour[b], 0.7f * a); g.setColour (bandColour[b].withAlpha (a)); disc (g, p, 11); g.setColour (Colour (0xfffff6ea).withAlpha (a)); disc (g, p, 7); }
}
void Graph::mouseMove (const MouseEvent& e) { setMouseCursor (nodeAt (e.position) >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor); }
void Graph::mouseDown (const MouseEvent& e) { held = nodeAt (e.position); if (held >= 0) { startGain = s.gain[(size_t) held]; startChoice = s.choice[(size_t) held]; panel.proc.remember ("node"); panel.proc.params.getParameter ("g" + String (held + 1))->beginChangeGesture(); } }
void Graph::mouseDrag (const MouseEvent& e)
{
    if (held < 0) return; const float lim = panel.proc.value ("focus") > 0.5f ? 6.0f : 12.0f; auto* p = panel.proc.params.getParameter ("g" + String (held + 1));
    p->setValueNotifyingHost (p->convertTo0to1 (jlimit (-lim, lim, startGain - (float) e.getDistanceFromDragStartY() / (float) getHeight() * 32 * (e.mods.isShiftDown() ? 0.2f : 1.0f))));
    const int top = held == 1 ? 1 : 2, c = jlimit (0, top, startChoice + roundToInt ((float) e.getDistanceFromDragStartX() / (float) getWidth() * 14 * (held == 2 ? -1.0f : 1.0f))); panel.proc.set ("f" + String (held + 1), (float) c);
}
void Graph::mouseUp (const MouseEvent&) { if (held >= 0) panel.proc.params.getParameter ("g" + String (held + 1))->endChangeGesture(); held = -1; }
void Graph::mouseDoubleClick (const MouseEvent& e) { if (const int b = nodeAt (e.position); b >= 0) { panel.proc.remember ("reset"); panel.proc.set ("g" + String (b + 1), 0); } }

void Needle::refresh (float dB) { const float to = jlimit (-0.03f, 1.04f, (std::pow (10.0f, (dB + 18) / 20) - 0.1f) / 1.313f); pos += (to - pos) * 0.3f; if (std::abs (pos - shown) > 0.001f) { shown = pos; repaint(); } }
void Needle::paint (Graphics& g)
{
    const Point<float> hub (100, 183); auto ang = [] (float p) { return -38 + 76 * p; }; auto vp = [] (float v) { return (std::pow (10.0f, v / 20) - 0.1f) / 1.313f; };
    auto arc = [&] (float a, float b) { Path p; p.addCentredArc (hub.x, hub.y, 115, 115, 0, ang (a) * pif / 180, ang (b) * pif / 180, true); return p; };
    g.setColour (Colour (0xd9f5e9d6)); g.strokePath (arc (0, vp (0)), PathStrokeType (1.3f)); g.setColour (Colour (0xffff4a24)); g.strokePath (arc (vp (0), 1), PathStrokeType (3.4f));
    for (int m : { -20, -10, -5, -3, 0, 3 }) { const float a = ang (vp ((float) m)); g.setColour (m > 0 ? Colour (0xffff7a58) : Colour (0xfff5e9d6)); g.drawLine ({ polar (hub, 115, a), polar (hub, 124, a) }, 1.5f); const auto t = polar (hub, 136, a); write (g, pretty ((m > 0 ? "+" : "") + String (m)), t.x, t.y + 4, panel.look.text (13), Justification::centred, 40); }
    const float a = ang (pos); const Line<float> l (polar (hub, 24, a), polar (hub, 117, a)); g.setColour (Colour (0xffff4a24).withAlpha (0.22f)); g.drawLine (l, 7); g.setColour (Colour (0xffff6a44)); g.drawLine (l, 1.9f);
    Path cap; cap.startNewSubPath (39, 164); cap.cubicTo (60, 142, 140, 142, 161, 164); cap.closeSubPath(); g.setColour (Colour (0xff070708)); g.fillPath (cap);
    g.setColour (Colour (0xffd8d0c2)); write (g, name, 100, 182, panel.look.title (16));
}

//============================================================================== panel
Panel::Panel (VEProcessor& p) : proc (p), graph (*this), needleIn (*this, "Input"), needleOut (*this, "Output"),
    standard (*this, "Standard", Push::glass, red), extended (*this, "Extended", Push::glass, red), prev (*this, "Previous preset", Push::left, red), next (*this, "Next preset", Push::right, red), preset (*this, "Default", Push::name, red),
    undo (*this, "Undo", Push::glass, red), redo (*this, "Redo", Push::glass, red), a (*this, "A", Push::glass, red), b (*this, "B", Push::glass, red), focus (*this, "Focus x2", Push::lampRight, red), match (*this, "Match", Push::lampRight, red), power (*this, "Power", Push::power, red)
{
    setLookAndFeel (&look); for (Component* c : std::initializer_list<Component*> { &graph, &needleIn, &needleOut, &standard, &extended, &prev, &preset, &next, &undo, &redo, &a, &b, &match, &focus, &power }) addAndMakeVisible (c);
    auto lampFor = [&] (const String& id, const String& name, Colour c) { lamps.push_back (std::make_unique<Push> (*this, name, Push::lamp, c)); addAndMakeVisible (*lamps.back()); lamps.back()->setComponentID (id); lamps.back()->setTitle (name + " on or off"); lamps.back()->onClick = [this, id] { flip (id); }; };
    auto knob = [&] (const String& id, const String& l, Colour c, bool big) { knobs.push_back (std::make_unique<Knob> (*this, id, l, c, big)); addAndMakeVisible (*knobs.back()); };
    auto sel = [&] (const String& id, const String& l, StringArray m) { selectors.push_back (std::make_unique<Selector> (*this, id, l, std::move (m))); addAndMakeVisible (*selectors.back()); };
    lampFor ("preamp", "Preamp", red); knob ("input", "Input", warm, true); knob ("drive", "Drive", red, false); knob ("colour", "Colour", red, false);
    const StringArray marks[4] { { "20", "40", "60" }, { "80", "120" }, { "W", "M", "T" }, { "15k", "20k", "50k" } };
    for (int i = 0; i < 4; ++i) { const String n (i + 1); lampFor ("on" + n, bandName[i], bandColour[i]); knob ("g" + n, bandName[i], bandColour[i], true); sel ("f" + n, i == 2 ? "Span" : "Hertz", marks[i]); knob ("w" + n, "Width", bandColour[i], false); }
    knob ("output", "Output", warm, true); sel ("process", "Process", { "St", "M", "S" }); sel ("listen", "Listen", { "St", "M", "S", String::charToString ((juce_wchar) 0x394) });
    auto keyRow = [&] (const String& id, const String& name, StringArray t) { for (int i = 0; i < t.size(); ++i) { keys.push_back (std::make_unique<Push> (*this, t[i], Push::key, red)); auto& k = *keys.back(); addAndMakeVisible (k); k.setComponentID (id); k.setTitle (name + " " + t[i]); k.getProperties().set ("i", i); k.onClick = [this, id, i] { choose (id, i); }; } };
    keyRow ("lowcut", "Low cut", { "Off", "25", "33", "40" }); keyRow ("highcut", "High cut", { "Off", "24k", "20k", "17k" }); keyRow ("slope", "Slope", { "6 dB", "12 dB" }); keyRow ("os", "Oversampling", { "Off", "2x", "4x" });
    auto view = [this] (bool e) { if (proc.extended == e) return; proc.extended = e; arrange(); if (onViewChange) onViewChange(); refresh(); };
    standard.onClick = [view] { view (false); }; extended.onClick = [view] { view (true); };
    prev.onClick = [this] { const int i = proc.presetIndex(), n = (int) ve::presets.size(); proc.loadPreset (i < 0 ? n - 1 : (i + n - 1) % n); refresh(); }; next.onClick = [this] { proc.loadPreset ((proc.presetIndex() + 1) % (int) ve::presets.size()); refresh(); }; preset.onClick = [this] { presetMenu(); };
    undo.onClick = [this] { proc.undo(); refresh(); }; redo.onClick = [this] { proc.redo(); refresh(); }; a.onClick = [this] { proc.compare (0); refresh(); }; b.onClick = [this] { proc.compare (1); refresh(); };
    focus.onClick = [this] { flip ("focus"); for (auto& k : knobs) k->repaint(); }; power.onClick = [this] { flip ("bypass"); }; match.onClick = [this] { proc.toggleMatch(); refresh(); }; match.setTooltip ("Listens to your track for a few seconds, then sets the four bands");
    arrange(); refresh();
}
Panel::~Panel() { setLookAndFeel (nullptr); }
void Panel::flip (const String& id) { proc.remember (id); proc.set (id, proc.value (id) > 0.5f ? 0.0f : 1.0f); refresh(); }
void Panel::choose (const String& id, int v) { proc.remember (id); proc.set (id, (float) v); refresh(); }
void Panel::arrange()
{
    const int H = fullHeight(); setSize (W, H); backdrop = {};
    standard.setBounds (56, 42, 84, 40); extended.setBounds (144, 42, 86, 40); prev.setBounds (461, 40, 44, 44); preset.setBounds (505, 40, 270, 44); next.setBounds (775, 40, 44, 44); undo.setBounds (1002, 42, 58, 40); redo.setBounds (1064, 42, 58, 40); a.setBounds (1140, 42, 40, 40); b.setBounds (1184, 42, 40, 40);
    graph.setVisible (proc.extended); needleIn.setVisible (proc.extended); needleOut.setVisible (proc.extended); graph.setBounds (250, 92, 780, 270); needleIn.setBounds (50, 118, 200, 190); needleOut.setBounds (1030, 118, 200, 190);
    match.setBounds (760, H - 476, 190, 48); focus.setBounds (952, H - 476, 166, 48); power.setBounds (1120, H - 476, 112, 48);
    const int top = H - 420; auto left = [] (int s) { return 36 + roundToInt ((float) s * 201.33f); };
    for (int i = 0; i < 5; ++i) lamps[(size_t) i]->setBounds (left (i) + 10, top, 181, 36);
    int bigs = 0; for (auto& k : knobs) if (k->big) k->setBounds (left (bigs++) + 7, top + 36, 188, 184);
    auto mini = [&] (Component& c, int strip, int slot) { c.setBounds (left (strip) + 8 + slot * 95, top + 220, 96, 110); };
    for (auto& k : knobs) if (! k->big) { if (k->id == "drive") mini (*k, 0, 0); else if (k->id == "colour") mini (*k, 0, 1); else mini (*k, k->id.getLastCharacters (1).getIntValue(), 1); }
    for (auto& s : selectors) { if (s->id == "process") mini (*s, 5, 0); else if (s->id == "listen") mini (*s, 5, 1); else mini (*s, s->id.getLastCharacters (1).getIntValue(), 0); }
    const std::map<String, std::pair<int, int>> rows { { "lowcut", { 124, 47 } }, { "highcut", { 470, 47 } }, { "slope", { 793, 50 } }, { "os", { 1088, 47 } } };
    for (auto& k : keys) { const auto [x, w] = rows.at (k->getComponentID()); k->setBounds (x + 2 + w * (int) k->getProperties()["i"], H - 69, w, 42); }
    repaint();
}
void Panel::refresh()
{
    auto set = [] (Push& p, bool on) { if (p.lit != on) { p.lit = on; p.setToggleState (on, dontSendNotification); p.repaint(); } }; auto word = [] (Push& p, const String& t) { if (p.extra != t) { p.extra = t; p.repaint(); } };
    if (preset.getButtonText() != proc.presetName) preset.setButtonText (proc.presetName); undo.setEnabled (proc.canUndo()); redo.setEnabled (proc.canRedo()); set (standard, ! proc.extended); set (extended, proc.extended); set (a, proc.slot() == 0); set (b, proc.slot() == 1);
    for (auto& l : lamps) set (*l, proc.value (l->getComponentID()) > 0.5f); for (auto& k : keys) set (*k, roundToInt (proc.value (k->getComponentID())) == (int) k->getProperties()["i"]);
    const bool f = proc.value ("focus") > 0.5f; if (f != focus.lit) for (auto& k : knobs) k->repaint(); set (focus, f); word (focus, String::charToString ((juce_wchar) 0xb1) + (f ? "6 dB" : "12 dB"));
    const bool on = proc.value ("bypass") < 0.5f; if (on != power.lit) { graph.repaint(); for (auto& k : knobs) k->setAlpha (on ? 1.0f : 0.45f); for (auto& s : selectors) s->setAlpha (on ? 1.0f : 0.45f); for (auto& l : lamps) l->setAlpha (on ? 1.0f : 0.45f); } set (power, on);
    using M = VEProcessor::Match; set (match, proc.match == M::listening || proc.match == M::done); word (match, proc.match == M::listening ? (proc.analyser.progress() > 0 ? String (roundToInt (proc.analyser.progress() * 100)) + "%" : String ("Press play")) : proc.match == M::done ? "Done" : proc.match == M::quiet ? "No sound" : "");
    if (proc.extended) { graph.refresh(); needleIn.refresh (proc.meters.inputDb.load()); needleOut.refresh (proc.meters.outputDb.load()); }
}
void Panel::presetMenu()
{
    PopupMenu m; m.setLookAndFeel (&look); String group;
    for (int i = 0; i < (int) ve::presets.size(); ++i) { const auto& p = ve::presets[(size_t) i]; if (group != p.group) { if (group.isNotEmpty()) m.addColumnBreak(); group = p.group; m.addSectionHeader (group); } m.addItem (i + 1, p.name, true, i == proc.presetIndex()); }
    m.addColumnBreak(); m.addSectionHeader ("Yours"); auto files = VEProcessor::presetFolder().findChildFiles (File::findFiles, false, "*.vermillion"); files.sort();
    for (int i = 0; i < jmin (40, files.size()); ++i) m.addItem (1000 + i, files[i].getFileNameWithoutExtension(), true, files[i].getFileNameWithoutExtension() == proc.presetName); if (! files.isEmpty()) m.addSeparator(); m.addItem (900, "Save preset..."); m.addItem (901, "Open preset file...");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset).withStandardItemHeight (30), [safe = SafePointer<Panel> (this), files] (int r)
    {
        if (safe == nullptr || r == 0) return; auto& pr = safe->proc; const auto dir = VEProcessor::presetFolder();
        if (r >= 1000) pr.openPreset (files[r - 1000]); else if (r < 900) pr.loadPreset (r - 1);
        else { dir.createDirectory(); const bool save = r == 900; safe->chooser = std::make_unique<FileChooser> (save ? "Save preset" : "Open preset", save ? dir.getChildFile ("My preset.vermillion") : dir, "*.vermillion");
            safe->chooser->launchAsync (save ? FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                [safe, save] (const FileChooser& c) { const auto f = c.getResult(); if (safe == nullptr || f == File()) return; if (save) safe->proc.savePreset (f.withFileExtension ("vermillion")); else safe->proc.openPreset (f); safe->refresh(); }); }
        safe->refresh();
    });
}
void Panel::paint (Graphics& g)
{
    const float px = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int H = fullHeight();
    if (std::abs (px - artScale) > 0.001f) { artScale = px; bigArt.make (116, 72, px); smallArt.make (48, 36, px); }
    if (backdrop.isNull() || std::abs (px - backdropScale) > 0.001f || backdropHeight != H)
    {
        backdropScale = px; backdropHeight = H; backdrop = Image (Image::RGB, roundToInt (W * px), roundToInt ((float) H * px), true); Graphics b2 (backdrop); b2.addTransform (AffineTransform::scale (px)); const Rectangle<float> all (0, 0, W, (float) H);
        ColourGradient face (Colour (0xff3a393d), 660, 0, Colour (0xff161518), 580, (float) H, false); face.addColour (0.42, Colour (0xff242327)); b2.setGradientFill (face); b2.fillRect (all);
        Image grain (Image::ARGB, 640, H / 2, true); Random rnd (9); { Image::BitmapData d (grain, Image::BitmapData::writeOnly); for (int y = 0; y < d.height; ++y) for (int x = 0; x < 640; ++x) { const float n = rnd.nextFloat() - 0.5f; d.setPixelColour (x, y, (n > 0 ? Colours::white : Colours::black).withAlpha (std::abs (n) * 0.085f)); } } b2.drawImage (grain, all);
        b2.setColour (Colour (0x80fff6e4)); b2.fillRect (0.0f, 0.0f, (float) W, 1.6f); b2.setColour (Colours::white.withAlpha (0.1f)); b2.fillRect (0.0f, 0.0f, 2.0f, (float) H); b2.setColour (Colours::black.withAlpha (0.4f)); b2.fillRect ((float) W - 2, 0.0f, 2.0f, (float) H); b2.setColour (Colour (0xff060607)); b2.fillRect (0.0f, (float) H - 4, (float) W, 4.0f);
        const Rectangle<float> glass (36, 32, 1208, proc.extended ? 356.0f : 60.0f); b2.setColour (Colour (0x38fff0d7)); b2.fillRoundedRectangle (glass.expanded (5), 21); b2.setColour (Colour (0xff29282b)); b2.fillRoundedRectangle (glass.expanded (4), 20); b2.setColour (Colours::black); b2.fillRoundedRectangle (glass.expanded (1), 17);
        ColourGradient gl (Colour (0xff1c1b1e), 500, 32, Colour (0xff0c0b0d), 640, glass.getBottom(), false); gl.addColour (0.38, Colour (0xff08080a)); b2.setGradientFill (gl); b2.fillRoundedRectangle (glass, 16);
        { Graphics::ScopedSaveState s (b2); Path clip; clip.addRoundedRectangle (glass, 16); b2.reduceClipRegion (clip); Path sheen; sheen.startNewSubPath (36, 32); sheen.lineTo (proc.extended ? 470.0f : 420.0f, 32); sheen.lineTo (proc.extended ? 326.0f : 396.0f, glass.getBottom()); sheen.lineTo (36, glass.getBottom()); sheen.closeSubPath(); b2.setGradientFill (ColourGradient (Colours::white.withAlpha (0.065f), 36, 32, Colours::white.withAlpha (0.022f), 420, 200, false)); b2.fillPath (sheen); b2.setColour (Colours::white.withAlpha (0.28f)); b2.fillRect (36, 32, 1208, 1); }
        b2.setColour (Colour (0xff3a383b)); b2.fillRect (1131, 53, 1, 18);
        engrave (b2, "Vermillion EQ", 48, (float) H - 441, look.title (30), ink, Justification::left, 400); engrave (b2, "Output", 36 + 5.5f * 201.33f, (float) H - 396, look.title (18));
        for (float x : { 36 + 201.33f, 36 + 5 * 201.33f }) { b2.setColour (Colours::black.withAlpha (0.6f)); b2.fillRect (x, (float) H - 420, 1.0f, 330.0f); b2.setColour (Colours::white.withAlpha (0.1f)); b2.fillRect (x + 1, (float) H - 420, 1.0f, 330.0f); }
        for (auto [n, x, kx, kw] : { std::tuple<const char*, float, float, float> { "Low cut", 48, 124, 192 }, { "High cut", 388, 470, 192 }, { "Slope", 738, 793, 104 }, { "Oversampling", 972, 1088, 145 } }) { engrave (b2, n, x, (float) H - 42, look.title (16), ink, Justification::left, 200); const Rectangle<float> r (kx, (float) H - 71, kw, 46); b2.setColour (Colours::white.withAlpha (0.18f)); b2.fillRoundedRectangle (r.translated (0, 1), 9); b2.setColour (Colour (0xff0d0c0e)); b2.fillRoundedRectangle (r, 9); }
    }
    g.drawImage (backdrop, getLocalBounds().toFloat());
}

VEEditor::VEEditor (VEProcessor& p) : AudioProcessorEditor (p), panel (p), proc (p)
{ tips.setLookAndFeel (&panel.look); addAndMakeVisible (panel); setResizable (true, true); panel.onViewChange = [this] { applyView(); }; applyView(); startTimerHz (30); }
void VEEditor::applyView()
{
    const double h = panel.fullHeight(); const int w = proc.windowWidth; getConstrainer()->setFixedAspectRatio (0); setResizeLimits (768, roundToInt (768 * h / W), 1920, roundToInt (1920 * h / W)); getConstrainer()->setFixedAspectRatio (W / h); setSize (w, roundToInt (w * h / W)); resized();
}
void VEEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) W)); proc.windowWidth = getWidth(); }
