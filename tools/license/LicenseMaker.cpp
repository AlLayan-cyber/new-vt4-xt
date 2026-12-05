// MOON AUDIO ENGINEERING — License Maker (owner's tool).
// Fill in the buyer and the computer code they sent, press CREATE: a signed
// <Product>_<name>.moonlicense file is written next to the key or wherever you
// choose. Needs the private key file MoonAudio_License_PRIVATE.key (asked for
// once, the path is remembered; the key itself is never copied anywhere).
#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Source/licensing/MoonLicense.h"

namespace
{
const juce::StringArray kProducts { "VT4|Halden VT-4" };   // add future plug-ins here: "ID|Name"

class MakerComponent : public juce::Component
{
public:
    MakerComponent()
    {
        juce::PropertiesFile::Options o; o.applicationName = "MoonLicenseMaker"; o.filenameSuffix = ".settings";
        o.folderName = moonlic::vendorName(); o.osxLibrarySubFolder = "Application Support";
        settings = std::make_unique<juce::PropertiesFile> (o);

        for (auto* l : { &lProduct, &lName, &lEmail, &lCode, &lKey }) { addAndMakeVisible (*l); l->setJustificationType (juce::Justification::centredRight); }
        lProduct.setText ("Plug-in", {}); lName.setText ("Buyer name", {}); lEmail.setText ("E-mail", {});
        lCode.setText ("Computer code", {}); lKey.setText ("Private key", {});
        for (int i = 0; i < kProducts.size(); ++i) product.addItem (kProducts[i].fromFirstOccurrenceOf ("|", false, false) + "  (" + kProducts[i].upToFirstOccurrenceOf ("|", false, false) + ")", i + 1);
        product.setSelectedId (1);
        for (auto* c : { (juce::Component*) &product, (juce::Component*) &name, (juce::Component*) &email, (juce::Component*) &code,
                         (juce::Component*) &keyPath, (juce::Component*) &chooseKey, (juce::Component*) &create, (juce::Component*) &result })
            addAndMakeVisible (*c);
        code.setTextToShowWhenEmpty ("XXXX-XXXX-XXXX-XXXX", juce::Colours::grey);
        keyPath.setReadOnly (true);
        keyPath.setText (settings->getValue ("key"));
        chooseKey.setButtonText ("Choose...");
        chooseKey.onClick = [this] { pickKey(); };
        create.setButtonText ("CREATE LICENSE");
        create.onClick = [this] { make(); };
        result.setMultiLine (true); result.setReadOnly (true);
        result.setText ("1. Choose your private key file once.\n2. Enter the buyer and the computer code they sent you.\n3. CREATE LICENSE and send the file to the buyer.\n");
        setSize (620, 420);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        auto row = [&] (juce::Label& l, juce::Component& c, juce::Component* extra = nullptr)
        {
            auto line = r.removeFromTop (30); r.removeFromTop (8);
            l.setBounds (line.removeFromLeft (120)); line.removeFromLeft (8);
            if (extra != nullptr) { extra->setBounds (line.removeFromRight (100)); line.removeFromRight (8); }
            c.setBounds (line);
        };
        row (lProduct, product); row (lName, name); row (lEmail, email); row (lCode, code); row (lKey, keyPath, &chooseKey);
        create.setBounds (r.removeFromTop (36).withSizeKeepingCentre (220, 36));
        r.removeFromTop (10);
        result.setBounds (r);
    }

private:
    void pickKey()
    {
        chooser = std::make_unique<juce::FileChooser> ("Private key", juce::File(), "*.key");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) { keyPath.setText (f.getFullPathName()); settings->setValue ("key", f.getFullPathName()); settings->saveIfNeeded(); }
        });
    }

    void make()
    {
        const juce::File keyFile (keyPath.getText());
        if (! keyFile.existsAsFile()) { result.setText ("Choose the private key file first."); return; }
        moonlic::License l;
        l.product = kProducts[product.getSelectedId() - 1].upToFirstOccurrenceOf ("|", false, false);
        l.name = name.getText().trim().replaceCharacters ("\r\n=", "   ");
        l.email = email.getText().trim().replaceCharacters ("\r\n=", "   ");
        l.machine = moonlic::normaliseCode (code.getText());
        l.issued = juce::Time::getCurrentTime().formatted ("%Y-%m-%d");
        if (l.name.isEmpty()) { result.setText ("Enter the buyer's name."); return; }
        if (l.machine.length() != 19) { result.setText ("The computer code must have 16 characters (XXXX-XXXX-XXXX-XXXX)."); return; }
        l.sig = moonlic::sign (l, keyFile.loadFileAsString());
        if (l.sig.isEmpty() || ! moonlic::signatureValid (l))
        { result.setText ("This key file does not match the plug-ins (wrong or damaged key)."); return; }
        const auto safe = juce::File::createLegalFileName (l.name).replaceCharacter (' ', '_');
        const auto suggested = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (l.product + "_" + safe + ".moonlicense");
        const auto text = l.toText();
        chooser = std::make_unique<juce::FileChooser> ("Save license", suggested, "*.moonlicense");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, text, l] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            if (! f.hasFileExtension ("moonlicense")) f = f.withFileExtension ("moonlicense");
            if (f.replaceWithText (text))
                result.setText ("License created:\n" + f.getFullPathName() + "\n\nFor " + l.name + "  (" + l.machine + ")\n\nSend this file to the buyer. In the plug-in: ACTIVATE > LOAD LICENSE FILE (or drag the file onto the window).");
            else result.setText ("Could not write " + f.getFullPathName());
        });
    }

    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label lProduct, lName, lEmail, lCode, lKey;
    juce::ComboBox product;
    juce::TextEditor name, email, code, keyPath, result;
    juce::TextButton chooseKey, create;
};

class App : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Moon License Maker"; }
    const juce::String getApplicationVersion() override { return "1.0"; }
    void initialise (const juce::String&) override
    {
        window = std::make_unique<Win> ("Moon License Maker", juce::Colour (0xff1c1d20), juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton);
        window->setUsingNativeTitleBar (true);
        window->setContentOwned (new MakerComponent(), true);
        window->centreWithSize (window->getWidth(), window->getHeight());
        window->setVisible (true);
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }
private:
    struct Win : juce::DocumentWindow { using DocumentWindow::DocumentWindow; void closeButtonPressed() override { juce::JUCEApplication::quit(); } };
    std::unique_ptr<juce::DocumentWindow> window;
};
}
START_JUCE_APPLICATION (App)
