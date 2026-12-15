// Renders the editor (dark and light) to PNG files, e.g. for the README.
// Usage: VoxWaveMasterSnapshot <output directory>

#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto directory = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    directory.createDirectory();

    juce::SharedResourcePointer<UserSettings> settings;
    const auto wasLight = settings->file.getBoolValue ("lightMode", false);

    for (const auto light : { false, true })
    {
        settings->file.setValue ("lightMode", light);

        VoxWaveMasterProcessor processor;
        processor.presets.loadFactory (5); // Trap: shows non-zero sliders
        processor.prepareToPlay (48000.0, 512);

        MasterView view (processor);
        view.setBounds (0, 0, MasterView::designWidth, MasterView::designHeight);

        const auto image = view.createComponentSnapshot (view.getLocalBounds(), true, 2.0f);
        const auto file = directory.getChildFile (light ? "screenshot-light.png" : "screenshot.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
        std::printf ("%s\n", file.getFullPathName().toRawUTF8());
    }

    settings->file.setValue ("lightMode", wasLight);
    settings->file.saveIfNeeded();
    return 0;
}
