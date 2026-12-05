#include "LicensePanel.h"
#include "LookAndFeel.h"

namespace vt4ui
{
static juce::String dot() { return juce::String::fromUTF8 ("  \xc2\xb7  "); }

void LicenseLine::paint (juce::Graphics& g)
{
    juce::String t;
    if (st.kind == moonlic::Kind::expired) t = "TRIAL ENDED" + dot() + "ACTIVATE";
    else t = "TRIAL" + dot() + juce::String (st.daysLeft) + (st.daysLeft == 1 ? " DAY LEFT" : " DAYS LEFT") + dot() + "ACTIVATE";
    const auto c = st.kind == moonlic::Kind::expired ? col::red.brighter (0.2f) : (hover ? col::amberText : col::brassDim);
    g.setColour (c);
    g.setFont (Fonts::label (8.4f, 0.22f));
    g.drawText (t, getLocalBounds().toFloat(), juce::Justification::centredLeft, false);
}

LicensePanel::LicensePanel (moonlic::Manager& m) : mgr (m)
{
    for (auto* b : { &copyButton, &loadButton, &pasteButton, &closeButton }) addAndMakeVisible (*b);
    copyButton.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (moonlic::machineCode());
        message = "Computer code copied."; messageOk = true; repaint();
    };
    pasteButton.onClick = [this] { tryInstall (juce::SystemClipboard::getTextFromClipboard()); };
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("License file", juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), "*.moonlicense;*.txt");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) tryInstall (f.loadFileAsString());
        });
    };
    closeButton.onClick = [this] { setVisible (false); };
    setVisible (false);
}

void LicensePanel::show (const moonlic::Status& s)
{
    st = s; message.clear(); dragging = false;
    setVisible (true); toFront (true); repaint();
}

void LicensePanel::tryInstall (const juce::String& text)
{
    dragging = false;
    const auto why = mgr.install (text);
    if (why.isEmpty())
    {
        st = mgr.refresh();
        message = "Activated. Thank you!"; messageOk = true;
        if (onStatus) onStatus (st);
    }
    else { message = why; messageOk = false; }
    repaint();
}

void LicensePanel::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty()) tryInstall (juce::File (files[0]).loadFileAsString());
}

juce::Rectangle<int> LicensePanel::card() const { return getLocalBounds().withSizeKeepingCentre (600, 360); }

void LicensePanel::mouseUp (const juce::MouseEvent& e)
{
    if (! card().contains (e.getPosition())) setVisible (false);
}

void LicensePanel::resized()
{
    auto c = card();
    auto row = c.withTrimmedTop (220).removeFromTop (30).reduced (36, 0);
    copyButton.setBounds (juce::Rectangle<int> (c.getRight() - 36 - 120, c.getY() + 124, 120, 30));
    const int w = (row.getWidth() - 2 * 12) / 3;
    loadButton.setBounds (row.removeFromLeft (w)); row.removeFromLeft (12);
    pasteButton.setBounds (row.removeFromLeft (w)); row.removeFromLeft (12);
    closeButton.setBounds (row);
}

void LicensePanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = card().toFloat();
    g.setColour (juce::Colour (0xff202226));
    g.fillRoundedRectangle (c, 6.0f);
    g.setColour (dragging ? col::amber : col::brassDim.withAlpha (0.6f));
    g.drawRoundedRectangle (c.reduced (0.5f), 6.0f, dragging ? 2.0f : 1.0f);

    auto r = c.reduced (36.0f, 26.0f);
    g.setColour (col::brass);
    g.setFont (Fonts::strong (15.0f, 0.18f));
    g.drawText ("ACTIVATE " + mgr.info().name.toUpperCase(), r.removeFromTop (24.0f), juce::Justification::centredLeft);
    r.removeFromTop (6.0f);
    juce::String state;
    switch (st.kind)
    {
        case moonlic::Kind::licensed: state = "Licensed to " + st.licensee + "."; break;
        case moonlic::Kind::trial:    state = "Trial: " + juce::String (st.daysLeft) + (st.daysLeft == 1 ? " day" : " days") + " of full use left."; break;
        case moonlic::Kind::expired:  state = "The trial has ended. Until activation the plug-in passes audio unprocessed."; break;
    }
    g.setColour (st.kind == moonlic::Kind::expired ? col::red.brighter (0.3f) : col::cream.withAlpha (0.9f));
    g.setFont (Fonts::label (11.0f, 0.04f));
    g.drawFittedText (state, r.removeFromTop (34.0f).toNearestInt(), juce::Justification::topLeft, 2);

    r.removeFromTop (12.0f);
    g.setColour (col::brassDim);
    g.setFont (Fonts::label (9.0f, 0.24f));
    g.drawText ("YOUR COMPUTER CODE", r.removeFromTop (16.0f), juce::Justification::centredLeft);
    auto codeBox = r.removeFromTop (40.0f).withTrimmedRight (140.0f);
    g.setColour (col::glass);
    g.fillRoundedRectangle (codeBox, 3.0f);
    g.setColour (col::amber);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 22.0f, juce::Font::bold)));
    g.drawText (moonlic::machineCode(), codeBox, juce::Justification::centred);

    r.removeFromTop (10.0f);
    g.setColour (col::cream.withAlpha (0.75f));
    g.setFont (Fonts::label (10.0f, 0.03f));
    g.drawFittedText ("Send this code with your order. You will receive a license file for this computer: "
                      "load it here, paste its text, or drag the file onto this window.",
                      r.removeFromTop (34.0f).toNearestInt(), juce::Justification::topLeft, 2);

    auto bottom = c.reduced (36.0f, 22.0f).removeFromBottom (44.0f);
    if (message.isNotEmpty())
    {
        g.setColour (messageOk ? col::green : col::red.brighter (0.3f));
        g.setFont (Fonts::label (10.5f, 0.04f));
        g.drawFittedText (message, bottom.removeFromTop (22.0f).toNearestInt(), juce::Justification::centredLeft, 1);
    }
    g.setColour (col::brassDim.withAlpha (0.7f));
    g.setFont (Fonts::label (8.0f, 0.24f));
    g.drawText ("MOON AUDIO ENGINEERING", bottom.removeFromBottom (14.0f), juce::Justification::centredRight);
}
}
