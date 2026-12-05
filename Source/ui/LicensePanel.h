#pragma once
// Activation window and the small TRIAL line on the faceplate.
#include <juce_gui_basics/juce_gui_basics.h>
#include "../licensing/MoonLicense.h"

namespace vt4ui
{
// "TRIAL · 12 DAYS LEFT · ACTIVATE" under the MODEL buttons (hidden once licensed)
class LicenseLine : public juce::Component
{
public:
    std::function<void()> onClick;
    void setStatus (const moonlic::Status& s) { st = s; setVisible (s.kind != moonlic::Kind::licensed); repaint(); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    moonlic::Status st;
    bool hover = false;
};

class LicensePanel : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit LicensePanel (moonlic::Manager&);
    std::function<void (const moonlic::Status&)> onStatus;   // after a successful activation
    void show (const moonlic::Status&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragging = false; repaint(); }

private:
    void tryInstall (const juce::String& text);
    juce::Rectangle<int> card() const;

    moonlic::Manager& mgr;
    moonlic::Status st;
    juce::String message;
    bool messageOk = false, dragging = false;
    juce::TextButton copyButton { "COPY CODE" }, loadButton { "LOAD LICENSE FILE" }, pasteButton { "PASTE LICENSE" }, closeButton { "CLOSE" };
    std::unique_ptr<juce::FileChooser> chooser;
};
}
