#pragma once

#include "PluginProcessor.h"

// Área de onde se arrasta o WAV pronto para o FL Studio.
class DragZone : public juce::Component
{
public:
    void setFile (const juce::File& f);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    juce::File file;
    bool dragging = false;
};

class YouTubeParaWavEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit YouTubeParaWavEditor (YouTubeParaWavProcessor&);
    ~YouTubeParaWavEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void convert();
    void refresh();

    YouTubeParaWavProcessor& proc;

    juce::Label title;
    juce::TextEditor urlBox;
    juce::TextButton pasteButton { "Colar" };
    juce::TextButton convertButton { "Converter" };
    juce::Label statusLabel;
    DragZone dragZone;
    juce::TextButton folderButton { "Abrir pasta" };

    juce::String localError;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (YouTubeParaWavEditor)
};
