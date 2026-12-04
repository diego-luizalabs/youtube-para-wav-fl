#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

class DownloadThread;

// Efeito que deixa o áudio passar sem mexer. O trabalho de verdade é a janela:
// colar um link do YouTube, gerar o WAV e arrastar para o projeto.
class YouTubeParaWavProcessor : public juce::AudioProcessor
{
public:
    YouTubeParaWavProcessor();
    ~YouTubeParaWavProcessor() override;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- usado pela janela (thread da interface) ----
    struct Snapshot
    {
        bool busy = false;
        juce::String status;
        juce::File lastFile;
        juce::String lastUrl;
    };

    Snapshot getSnapshot() const;
    juce::String startDownload (const juce::String& url); // devolve erro, ou vazio se começou
    static juce::File getOutputFolder();
    static bool isYouTubeUrl (const juce::String& url);

    // ---- usado pela thread de download ----
    void setStatus (const juce::String& text);
    void finish (bool ok, const juce::File& file, const juce::String& message);

private:
    mutable juce::CriticalSection lock;
    bool busy = false;
    juce::String status { "Cole um link do YouTube e clique em Converter." };
    juce::File lastFile;
    juce::String lastUrl;

    std::unique_ptr<DownloadThread> thread;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (YouTubeParaWavProcessor)
};
