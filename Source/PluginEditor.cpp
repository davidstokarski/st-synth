#include "PluginEditor.h"

using namespace stsynth;

namespace
{
    const juce::Identifier kView ("view");
    constexpr int kPageTop = 44, kPageHeight = 616;
    constexpr int kBelowDisplays = 221, kAboveRack = 547;           // between them a popover on Home cuts through nothing
    juce::Rectangle<int> homeOf (int source) { return source == 3 ? juce::Rectangle<int> { 12, 176, 120, 160 } : juce::Rectangle<int> { 138 + 378 * source, 50, 374, 286 }; }
}

/** What wants to be drawn again while a frame is worked out becomes one area. The system draws all that lies between two changed places in any
    case, and it does every step of the drawing once for each of them: with the forty places of a frame that takes five times as long. */
class StSynthEditor::GatheredChanges : public juce::CachedComponentImage
{
public:
    explicit GatheredChanges (StSynthEditor& e) : editor (e) {}
    void paint (juce::Graphics& g) override { editor.paintEntireComponent (g, false); }
    bool invalidateAll() override { return invalidate (editor.getLocalBounds()); }
    bool invalidate (const juce::Rectangle<int>& area) override
    {
        if (! editor.changes.gathering) return true;
        editor.changes.area = editor.changes.area.getUnion (area);
        return false;
    }
    void releaseResources() override {}
private:
    StSynthEditor& editor;
};

StSynthEditor::StSynthEditor (StSynthProcessor& p)
    : EditorBase (p, designWidth, designHeight), proc (p), mods (std::make_unique<ModBinder> (p, getContent())),
      tabs (*this), scope (*this), wheels (*this), strip (*this), keyboard (*this), footer (*this)
{
    header.setProductName ("Synth");
    header.setLogoColour (style::white());
    header.setMultiViewCallback ([this] { openMultiView(); });
    stsynth::keepPicture (header);

    auto& content = getContent();
    for (juce::Component* c : std::initializer_list<juce::Component*> { &wheels, &strip, &keyboard, &footer, &tabs, &scope }) content.addAndMakeVisible (*c);
    content.addMouseListener (this, true);                  // a click beside a popover closes it
    const int saved = (int) proc.uiState.getProperty (kView, 0);
    shown = (ViewKind) juce::jlimit (0, 2, saved);
    showView (shown);
   #if ! JUCE_LINUX                                         // there the places of a frame are drawn in one go as they are
    setCachedComponentImage (new GatheredChanges (*this));
   #endif
    clock = std::make_unique<st::FrameClock> (content, [this] (double dt) { tick (dt); }, 60.0);
    relayout();
}
StSynthEditor::~StSynthEditor()
{
    clock.reset();
    setCachedComponentImage (nullptr);                      // it looks at what goes next
    getContent().removeMouseListener (this);
    multiView.reset();
    popover.reset();
    leaving.clear();
    for (auto& v : views) v.reset();
}

void StSynthEditor::layout (juce::Rectangle<int>)
{
    // The shell centres its buttons and the preset in the header. Wider than the window, it leaves the tabs their room; the buttons
    // then go where the design has them.
    header.setBounds (0, 0, designWidth + 80, headerHeight);
    for (auto* c : header.getChildren())
        if (auto* b = dynamic_cast<juce::TooltipClient*> (c))
            for (auto [tip, x] : { std::pair { "Undo", 452 }, { "Redo", 482 }, { "Switch", 521 }, { "Copy", 559 }, { "Previous", 612 }, { "Next", 896 }, { "Save", 941 }, { "Multiview", 1216 }, { "Settings", 1250 } })
                if (b->getTooltip().startsWith (tip)) c->setCentrePosition (x, 22);
    tabs.setBounds (158, 0, 260, 44);
    scope.setBounds (978, 8, 212, 28);
    for (auto& v : views) if (v != nullptr) v->setBounds (0, kPageTop, designWidth, kPageHeight);
    wheels.setBounds (14, 668, 44, 74);
    strip.setBounds (66, 666, 140, 78);
    keyboard.setBounds (214, 667, 1054, 77);
    footer.setBounds (0, 752, designWidth, 48);
    if (multiView != nullptr) multiView->setBounds (getContent().getLocalBounds());
}
void StSynthEditor::paintBackground (juce::Graphics& g, juce::Rectangle<int> area)
{
    ground.draw (g, getContent(), area, 0, [&] (juce::Graphics& p)
    {
        style::window (p, area.toFloat());
        const auto preset = header.getPresetArea().toFloat().withSizeKeepingCentre (316.0f, 28.0f);
        p.setColour (juce::Colour (0xff0f0e11));
        p.fillRoundedRectangle (preset, 8.0f);
        p.setColour (juce::Colours::white.withAlpha (0.07f));
        p.drawRoundedRectangle (preset.reduced (0.5f), 7.5f, 1.0f);
    });
}
void StSynthEditor::paintOverlay (juce::Graphics& g, juce::Rectangle<int>)
{
    if (pointedAt < 0) return;
    const float a = (float) juce::jlimit (0.0, 1.0, pointedFor / 0.5);
    g.setColour (style::source (pointedAt).withAlpha (0.8f * a));
    g.drawRoundedRectangle (homeOf (pointedAt).toFloat().reduced (0.5f), 9.0f, 1.6f);
}

View& StSynthEditor::view (ViewKind k)
{
    auto& v = views[(size_t) k];
    if (v == nullptr)
    {
        v = k == ViewKind::home ? makeHomeView (*this) : k == ViewKind::chord ? makeChordView (*this) : makeBlendView (*this);
        v->setBounds (0, kPageTop, designWidth, kPageHeight);
        getContent().addChildComponent (*v, 0);
        mods->refresh();
    }
    return *v;
}
void StSynthEditor::showView (ViewKind k)
{
    closePopover();
    shown = k;
    proc.uiState.setProperty (kView, (int) k, nullptr);
    auto& now = view (k);
    now.setVisible (true);
    for (auto& v : views) if (v != nullptr && v.get() != &now) v->setVisible (false);
    tabs.setShown (k);
}
void StSynthEditor::showSource (int s)
{
    showView (ViewKind::home);
    pointedAt = s;
    pointedFor = 1.4;
    getContent().repaint (homeOf (s).expanded (2));
}
int StSynthEditor::getShown (const juce::String& what, int fallback) const { return (int) proc.uiState.getProperty (juce::Identifier ("shown_" + what), fallback); }
void StSynthEditor::setShown (const juce::String& what, int i) { proc.uiState.setProperty (juce::Identifier ("shown_" + what), i, nullptr); }

void StSynthEditor::tick (double dt)
{
    // What moves by itself is drawn sixty times a second at most, all of it in the same frame. While a hand is at work the window keeps
    // the pace of the screen. The clock gives sixty by itself, in whole frames of the screen (at 144 Hz some come after 14 ms, others after
    // 21): the limit is only for those the hand has brought in between.
    if (const auto at = getMouseXYRelative(); isMouseOverOrDragging (true) && (at != pointer || isMouseButtonDownAnywhere())) { pointer = at; handAtWork = 0.5; }
    handAtWork -= dt;
    if ((sinceFrame += dt) < 0.008 && handAtWork <= 0.0) return;
    changes = { true, {} };
    frame (std::exchange (sinceFrame, 0.0));
    changes.gathering = false;
    if (! changes.area.isEmpty()) repaint (changes.area);
}
void StSynthEditor::frame (double dt)
{
    watchHost (dt);
    if ((sinceBinding += dt) > 0.3) { sinceBinding = 0.0; mods->refresh(); }
    view (shown).tick (dt);
    if (auto* t = dynamic_cast<Ticking*> (popover.get())) t->tick (dt);
    scope.tick (dt);
    wheels.tick();
    strip.tick();
    keyboard.tick (dt);
    footer.tick (dt);
    if (pointedAt >= 0)
    {
        getContent().repaint (homeOf (pointedAt).expanded (2));
        if ((pointedFor -= dt) <= 0.0) pointedAt = -1;
    }
}

/** What sounded last would stand in every picture for as long as the host does not call. */
void StSynthEditor::watchHost (double dt)
{
    if (const auto b = proc.engine.feedback.blocks.load (std::memory_order_relaxed); b != blockSeen) { blockSeen = b; sinceBlock = 0.0; }
    else if (sinceBlock <= kResting && (sinceBlock += dt) > kResting) proc.engine.showSilence();
}

//==============================================================================
void StSynthEditor::openPopover (const juce::String& key, std::unique_ptr<st::Popover> p, juce::Rectangle<int> area)
{
    if (isPopoverOpen (key)) { closePopover(); return; }
    if (key == closedByPress) return;                       // a second press on what opened it: the press itself has closed it
    closePopover();
    popover = std::move (p);
    popoverKey = key;
    popover->onClose = [safe = juce::Component::SafePointer<StSynthEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePopover(); });
    };
    area.setPosition (juce::jlimit (8, designWidth - 8 - area.getWidth(), area.getX()), juce::jlimit (50, designHeight - 56 - area.getHeight(), area.getY()));
    keepFrame (*popover);
    getContent().addAndMakeVisible (*popover);
    popover->setBounds (area.expanded (st::Popover::margin));
    popover->toFront (true);
    mods->refresh();
}
void StSynthEditor::closePopover()
{
    if (popover == nullptr) return;
    popover->setVisible (false);
    // It may be the one whose button asked for this, so it goes a little later, but never after the window.
    leaving.push_back (std::move (popover));
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<StSynthEditor> (this)] { if (safe != nullptr) safe->leaving.clear(); });
    popoverKey = {};
}
void StSynthEditor::mouseDown (const juce::MouseEvent& e)
{
    if (popover == nullptr || e.eventComponent == popover.get() || popover->isParentOf (e.eventComponent)) return;
    const auto at = e.getEventRelativeTo (popover.get()).getPosition();
    if (popover->getPanelBounds().contains (at)) return;
    // what opens and closes popovers itself gets the click first; keys and wheels are for trying things out
    if (e.eventComponent == &keyboard || e.eventComponent == &wheels || dynamic_cast<Socket*> (e.eventComponent) != nullptr) return;
    closedByPress = popoverKey;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<StSynthEditor> (this), old = popover.get()] { if (safe != nullptr && safe->popover.get() == old) safe->closePopover(); });
}
void StSynthEditor::mouseUp (const juce::MouseEvent&) { closedByPress = {}; }              // (comes after the one of what was pressed)

void StSynthEditor::showClip()    { juce::Point<int> s; auto p = makeClipEditor (*this, s); openPopover ("clip", std::move (p), { 66, 656 - s.y, s.x, s.y }); }
void StSynthEditor::showMatrix()  { juce::Point<int> s; auto p = makeMatrix (*this, s); openPopover ("matrix", std::move (p), { (designWidth - s.x) / 2, kAboveRack - s.y, s.x, s.y }); }
void StSynthEditor::showContentEditor (int source)
{
    juce::Point<int> s;
    auto p = makeContentEditor (*this, source, s);
    const auto home = shown == ViewKind::home ? homeOf (source) : juce::Rectangle<int> { 948 - s.x - 14, 50 + source * 152, 10, 150 };
    openPopover ("content" + juce::String (source), std::move (p), { home.getX() + (shown == ViewKind::home ? 8 : 0), shown == ViewKind::home ? kBelowDisplays : home.getY(), s.x, s.y });
}
void StSynthEditor::showEffect (Fx f, juce::Component& near)
{
    juce::Point<int> s;
    auto p = makeEffectEditor (*this, f, s);
    const auto at = getContent().getLocalArea (&near, near.getLocalBounds());
    openPopover ("fx" + juce::String ((int) f), std::move (p), { at.getCentreX() - s.x / 2, juce::jmin (at.getY() - 8, kAboveRack) - s.y, s.x, s.y });
}
void StSynthEditor::openMultiView()
{
    if (multiView != nullptr) { multiView.reset(); return; }
    st::MultiView::Options o;
    o.leftmostKind = "ST Synth";
    multiView = std::make_unique<st::MultiView> (proc, o);
    multiView->onClose = [safe = juce::Component::SafePointer<StSynthEditor> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->multiView.reset(); }); };
    getContent().addAndMakeVisible (*multiView);
    multiView->setBounds (getContent().getLocalBounds());
    multiView->toFront (true);
}

//==============================================================================
void StSynthEditor::browse (int source, SourceType type)
{
    const auto now = Library::referenceOf (proc.patch.getContent (source), type);
    const auto folder = juce::File::isAbsolutePath (now) ? juce::File (now) : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Load a sound into source " + letter (source), folder, Library::wildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<StSynthEditor> (this), source, type] (const juce::FileChooser& c)
    {
        if (safe != nullptr && c.getResult().existsAsFile()) safe->proc.library.choose (source, type, c.getResult().getFullPathName());
    });
}
void StSynthEditor::showContentMenu (int source, SourceType type, juce::Component& target)
{
    juce::Component::SafePointer<StSynthEditor> safe (this);
    const auto now = Library::referenceOf (proc.patch.getContent (source), type);
    const auto names = type == SourceType::wavetable ? factory::tableNames() : type == SourceType::spectral ? factory::spectrumNames() : factory::sampleNames();
    juce::PopupMenu m;
    m.addItem ("Load file...", [safe, source, type] { if (safe != nullptr) safe->browse (source, type); });
    if (type == SourceType::wavetable || type == SourceType::spectral) m.addItem ("Draw...", [safe, source] { if (safe != nullptr && ! safe->isPopoverOpen ("content" + juce::String (source))) safe->showContentEditor (source); });
    if (juce::File::isAbsolutePath (now)) m.addItem (st::platform::kShowInFileBrowser, [now] { juce::File (now).revealToUser(); });
    m.addSeparator();
    for (const auto& n : names)
        m.addItem (n, true, now == "factory:" + n, [safe, source, type, n] { if (safe != nullptr) safe->proc.library.choose (source, type, "factory:" + n); });
    st::showMenu (m, &target);
}

//==============================================================================
void StSynthEditor::dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) { mods->setDragSource (-1); }
bool StSynthEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && popover != nullptr) { closePopover(); return true; }
    // Linux names a letter pressed without Shift by its small one, and the shell looks for the capitals of Undo and Redo
    if (const int code = k.getKeyCode(); code >= 'a' && code <= 'z') return EditorBase::keyPressed ({ code - 'a' + 'A', k.getModifiers(), k.getTextCharacter() });
    return EditorBase::keyPressed (k);
}
bool StSynthEditor::keyStateChanged (bool)
{
    // hosts send notes from the computer keyboard themselves; only the app of its own needs this
    return juce::JUCEApplicationBase::isStandaloneApp() && keyboard.playFromKeys();
}
