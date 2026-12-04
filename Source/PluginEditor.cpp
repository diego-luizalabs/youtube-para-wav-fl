#include "PluginEditor.h"

namespace
{
    const juce::Colour bg        { 0xff1e2127 };
    const juce::Colour panel     { 0xff2a2e36 };
    const juce::Colour accent    { 0xffff8a3d };   // laranja do FL
    const juce::Colour textMain  { 0xffe8e8e8 };
    const juce::Colour textMuted { 0xff9aa0a8 };
}

//==============================================================================
void DragZone::setFile (const juce::File& f)
{
    if (f != file)
    {
        file = f;
        repaint();
    }
}

void DragZone::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool ready = file.existsAsFile();

    g.setColour (ready ? accent.withAlpha (0.12f) : panel);
    g.fillRoundedRectangle (r, 8.0f);

    juce::Path border;
    border.addRoundedRectangle (r, 8.0f);
    const float dashes[] = { 6.0f, 4.0f };
    juce::Path dashed;
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (ready ? accent : textMuted.withAlpha (0.5f));
    g.fillPath (dashed);

    auto text = getLocalBounds().reduced (12, 8);
    if (ready)
    {
        g.setColour (textMain);
        g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        g.drawFittedText ("Arraste daqui para o FL Studio", text.removeFromTop (text.getHeight() / 2),
                          juce::Justification::centredBottom, 1);
        g.setColour (textMuted);
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawFittedText (file.getFileName(), text, juce::Justification::centredTop, 2);
    }
    else
    {
        g.setColour (textMuted);
        g.setFont (juce::Font (juce::FontOptions (14.0f)));
        g.drawFittedText ("O WAV aparece aqui depois de converter", text, juce::Justification::centred, 2);
    }
}

void DragZone::mouseDrag (const juce::MouseEvent&)
{
    if (dragging || ! file.existsAsFile())
        return;

    dragging = true;
    juce::Component::SafePointer<DragZone> safe (this);
    juce::DragAndDropContainer::performExternalDragDropOfFiles (
        juce::StringArray (file.getFullPathName()), false, this,
        [safe] { if (safe != nullptr) safe->dragging = false; });
}

//==============================================================================
YouTubeParaWavEditor::YouTubeParaWavEditor (YouTubeParaWavProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    title.setText ("YouTube para WAV", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (18.0f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, textMain);
    addAndMakeVisible (title);

    urlBox.setTextToShowWhenEmpty ("Cole o link do YouTube aqui", textMuted);
    urlBox.setColour (juce::TextEditor::backgroundColourId, panel);
    urlBox.setColour (juce::TextEditor::textColourId, textMain);
    urlBox.setColour (juce::TextEditor::outlineColourId, textMuted.withAlpha (0.3f));
    urlBox.setColour (juce::TextEditor::focusedOutlineColourId, accent);
    urlBox.setInputRestrictions (500);
    urlBox.setText (proc.getSnapshot().lastUrl, false);
    urlBox.onReturnKey = [this] { convert(); };
    addAndMakeVisible (urlBox);

    // Alguns hosts seguram o Cmd+V; o botão lê a área de transferência direto.
    pasteButton.onClick = [this]
    {
        urlBox.setText (juce::SystemClipboard::getTextFromClipboard().trim().substring (0, 500), false);
    };
    addAndMakeVisible (pasteButton);

    convertButton.setColour (juce::TextButton::buttonColourId, accent);
    convertButton.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    convertButton.onClick = [this] { convert(); };
    addAndMakeVisible (convertButton);

    statusLabel.setColour (juce::Label::textColourId, textMuted);
    statusLabel.setFont (juce::Font (juce::FontOptions (13.0f)));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    addAndMakeVisible (dragZone);

    folderButton.onClick = []
    {
        auto dir = YouTubeParaWavProcessor::getOutputFolder();
        dir.createDirectory();
        dir.revealToUser();
    };
    addAndMakeVisible (folderButton);

    setSize (540, 300);
    refresh();
    startTimerHz (10);
}

void YouTubeParaWavEditor::convert()
{
    localError = proc.startDownload (urlBox.getText());
    refresh();
}

void YouTubeParaWavEditor::timerCallback()
{
    refresh();
}

void YouTubeParaWavEditor::refresh()
{
    const auto s = proc.getSnapshot();

    if (s.busy)
        localError.clear();

    statusLabel.setText (localError.isNotEmpty() ? localError : s.status, juce::dontSendNotification);
    convertButton.setEnabled (! s.busy);
    convertButton.setButtonText (s.busy ? "Convertendo..." : "Converter");
    dragZone.setFile (s.lastFile);
}

void YouTubeParaWavEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
}

void YouTubeParaWavEditor::resized()
{
    auto r = getLocalBounds().reduced (16);

    title.setBounds (r.removeFromTop (28));
    r.removeFromTop (8);

    auto row = r.removeFromTop (32);
    convertButton.setBounds (row.removeFromRight (110));
    row.removeFromRight (6);
    pasteButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (6);
    urlBox.setBounds (row);

    r.removeFromTop (6);
    statusLabel.setBounds (r.removeFromTop (24));
    r.removeFromTop (6);

    auto bottom = r.removeFromBottom (28);
    folderButton.setBounds (bottom.removeFromRight (110));
    r.removeFromBottom (8);

    dragZone.setBounds (r);
}
